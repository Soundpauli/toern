#include "toern_app_api.h"
#if TOERN_APP_MIDIMAP
#include "panel.h"
#include "mapping.h"
#include "toern_usb_midi_host.h"
#include <USBHost_t36.h>
#include <SD.h>

namespace {
bool enabled, connected, entryHeld;
uint8_t fnSources, drainPasses, buttonsHeld, touchesHeld;
midimap::Map active;
bool builtIn;
#include "smc_preset.h"
DMAMEM char transfer[8192];
unsigned used;
constexpr char path[] = "/midimap.csv";
constexpr char backup[] = "/midimap.bak";
constexpr char temp[] = "/midimap.tmp";
Mode mixerMode = {"MIDIMAP", {0,0,0,0}, {0,0,0,0}, {0,0,0,0},
                  {0x00FF00,0x000000,0x000000,0x0000FF}};

FLASHMEM bool parse(midimap::Map &result, unsigned size) {
  result.count = 0;
  char line[80];
  unsigned start = 0;
  for (unsigned i = 0; i <= size; ++i) {
    if (i < size && !transfer[i]) return false;
    if (i < size && transfer[i] != '\n') continue;
    unsigned len = i - start;
    if (len && transfer[i-1] == '\r') --len;
    if (len >= sizeof(line)) return false;
    memcpy(line, transfer + start, len);
    line[len] = 0;
    if (!start ? strcmp(line, midimap::header) != 0 : len && !result.add(line)) return false;
    start = i + 1;
  }
  return result.count > 0;
}

FLASHMEM bool load(const char *name, midimap::Map &result) {
  File f = SD.open(name, FILE_READ);
  if (!f || !f.size() || f.size() > sizeof(transfer)) return false;
  unsigned size = f.size();
  return f.read(transfer, size) == size && parse(result, size);
}

FLASHMEM uint32_t checksum(unsigned size) {
  uint32_t crc = ~0u;
  for (unsigned i = 0; i < size; ++i) {
    crc ^= uint8_t(transfer[i]);
    for (int bit = 0; bit < 8; ++bit) crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320u : 0);
  }
  return ~crc;
}

FLASHMEM bool install(unsigned size) {
  midimap::Map next;
  if (!parse(next, size)) return false;
  if (SD.exists(temp) && !SD.remove(temp)) return false;
  File f = SD.open(temp, FILE_WRITE);
  if (!f || f.write(transfer, size) != size) return false;
  f.close();
  f = SD.open(temp, FILE_READ);
  if (!f || f.size() != size) return false;
  char block[256];
  for (unsigned i = 0; i < size; i += sizeof(block)) {
    unsigned len = min(unsigned(sizeof(block)), size-i);
    if (f.read(block,len) != len || memcmp(block,transfer+i,len)) return false;
  }
  f.close();
  bool hadFile = SD.exists(path);
  if (hadFile) {
    if (SD.exists(backup) && !SD.remove(backup)) return false;
    if (!SD.rename(path,backup)) return false;
  }
  if (!SD.rename(temp,path)) {
    if (hadFile) SD.rename(backup,path);
    return false;
  }
  builtIn = false;
  active = next;
  return true;
}

FLASHMEM void resetMixer() {
  connected = false;
  drainPasses = fnSources = 0;
  active.reset();
  buttonsHeld = touchesHeld = 0;
  appMapPanelInput(0,0);
  appMixerSetFnHeld(false);
  appMixerSetRecordHeld(false);
  appMixerClearEncoderTurns();
}

FLASHMEM bool light(const midimap::Binding &b) {
  using namespace midimap;
  switch (b.action) {
    case MapMute: return appControllerGetMuted(b.target);
    case MapSingle: return appMixerSingleVoice() == b.target;
    case MapFilter: return appMixerFilterVoice() == b.target;
    case MapMuteAll: return appControllerMuteAllActive();
    case MapPlayPause:
    case MapPlay: return appIsPlaying();
    case MapPause: return !appIsPlaying();
    case MapRecord: return appMixerRecHeld() || appMixerRecording();
    case MapFn: return fnSources;
    case MapMenu: return appMixerMenuOpen();
    default: return false;
  }
}

FLASHMEM bool dispatch(const smcmix::Event &event) {
  using smcmix::Action;
  switch (event.action) {
    case Action::EncoderPress:
    case Action::Touch: {
      uint8_t &held = event.action == Action::Touch ? touchesHeld : buttonsHeld;
      uint8_t bit = 1u << (event.voice - 1);
      if (event.value) held |= bit;
      else held &= ~bit;
      appMapPanelInput(buttonsHeld, touchesHeld);
      break;
    }
    case Action::EncoderTurn:
      appMixerQueueEncoderTurn(event.voice - 1, event.value);
      break;
    case Action::PlayPause:
      appControllerTogglePlayPause();
      break;
    case Action::MuteAll:
      appControllerToggleMuteAll();
      break;
    case Action::Page:
    case Action::PageStep:
    case Action::ToggleNote: {
      if (!appControllerInDrawMode() || appControllerGetChildLock() || appMixerRecording() ||
          toernAppPausesSequencer()) return false;
      if (event.action == Action::ToggleNote) {
        appControllerToggleNoteAt(appControllerCursorStep(),appControllerCursorRow());
        break;
      }
      int current = appControllerEditPage(), pages = appControllerPageCount();
      int page = event.action == Action::Page ? 1 + (event.value * pages) / 128 :
                 constrain(current + event.value, 1, pages);
      if (page == current) return false;
      appControllerSetEditPage(page);
      break;
    }
    default:
      return smcmix::handleEvent(fnSources,event);
  }
  appNoteActivity();
  return true;
}

static bool isSmc(MIDIDeviceBase *port) {
  return port && port->idVendor() == 0x4353 && port->idProduct() == 0x4B4D;
}

FLASHMEM void service() {
  if (!enabled || !appUsbMidiHostService()) return;
  auto *port = appUsbRawMidiPort();
  if (builtIn && port && !isSmc(port)) port = nullptr;
  if (!port) {
    if (connected || drainPasses) resetMixer();
    return;
  }
  if (!connected) {
    bool received = false;
    for (unsigned i = 0; i < 16; ++i) received |= port->read();
    if (received && ++drainPasses < 25) return;
    connected = true;
    drainPasses = 0;
    return;
  }
  for (unsigned budget = 0; budget < 16 && port->read(); ++budget) {
    if (port->getCable() != 0) continue;
    auto event = active.decode(port->getType(),port->getChannel(),port->getData1(),port->getData2());
    if (dispatch(event)) break;
  }
  static elapsedMillis frame;
  static unsigned cursor;
  if (frame < 40) return;
  frame = 0;
  unsigned budget = 8;
  for (unsigned i = 0; i < active.count && budget && port->outputSpace(); ++i) {
    if (cursor >= active.count) cursor = 0;
    auto &b = active.rows[cursor++];
    if (!b.led) continue;
    int state = light(b);
    if (b.light == state) continue;
    if (b.kind == midimap::Note) port->sendNoteOn(b.number,state*127,b.channel);
    else port->sendControlChange(b.number,state*127,b.channel);
    b.light = state;
    --budget;
  }
}
FLASHMEM void enter() { entryHeld = true; }

FLASHMEM void draw() {
  static elapsedMillis frame;
  if (frame < 33) return;
  frame = 0;
  appClearLeds();
  appDrawText("MIDIMAP", 2, 10, UI_GREEN);
  const char *status = !appUsbMidiHostAvailable() ? "NO USB" : !active.count ? "NO MAP" : !enabled ? "OFF" :
                       connected ? "ON" : builtIn && appUsbRawMidiPort() && !isSmc(appUsbRawMidiPort())
                       ? "NO MAP" : appUsbMidiHostStatus();
  appDrawText(status, 2, 3, connected ? UI_GREEN : UI_RED);
  appDrawIndicator('L', enabled ? 'G' : 'R', 1);
  appDrawIndicator('L', 'X', 4);
  appShowLeds();
}

FLASHMEM void buttons(const uint8_t states[4]) {
  if (entryHeld) {
    for (unsigned index = 0; index < 4; ++index) {
      if (appButtonHeld(index) || states[index]) return;
    }
    entryHeld = false;
    return;
  }
  if (states[0] == 1 && !appButtonWas(0, 1) && appUsbMidiHostAvailable()) {
    if (!active.count) return;
    if (enabled && connected && builtIn) {
      auto *port = appUsbRawMidiPort();
      if (isSmc(port) && port->outputSpace() >= active.count) {
        for (unsigned i = 0; i < active.count; ++i) {
          const auto &b = active.rows[i];
          if (b.led) port->sendNoteOn(b.number,0,b.channel);
        }
      }
    }
    enabled = !enabled;
    appUsbMapReserve(enabled);
    if (!enabled) resetMixer();
  } else if (states[3] == 1 || states[3] == 2) {
    appExitToApps();
  }
}
}

ToernApp midimapApp = [] {
  ToernApp app = {
    "MMAP", "MIDIMAP", CRGB(0, 220, 120), &mixerMode,
    APP_FLAG_SHOW_IN_APPS_MENU | APP_FLAG_OWN_TOUCH_PADS,
    nullptr, nullptr, enter, nullptr, nullptr, draw, buttons, nullptr, nullptr, nullptr, nullptr
  };
  app.onInputLoop = service;
  return app;
}();
TOERN_REGISTER_APP(midimapApp);

FLASHMEM void midiMapLoad() {
  used = 0;
  builtIn = false;
  if (load(path, active) || load(backup, active)) return;
  active.count = 0;
  // Never substitute a different layout for a damaged user map.
  if (SD.exists(path) || SD.exists(backup)) return;
  static_assert(sizeof(smcPreset) <= sizeof(transfer), "SMC preset too large");
  memcpy(transfer, smcPreset, sizeof(smcPreset)-1);
  builtIn = parse(active, sizeof(smcPreset)-1);
  if (!builtIn) active.count = 0;
}

// One acknowledged line per loop. No SD access until the complete map arrives.
FLASHMEM void midiMapCommand(const char *cmd) {
  extern bool midiMapWritable();
  const char *reply = "ERR MAP protocol";
  if (enabled || appIsPlaying() || appMixerRecording() || appMixerRecHeld() || !midiMapWritable()) {
    used = 0;
    reply = "ERR MAP busy";
  } else if (!strcmp(cmd,"BEGIN")) {
    used = sizeof(midimap::header);
    memcpy(transfer,midimap::header,used-1);
    transfer[used-1] = '\n';
    reply = "OK MAP BEGIN";
  } else if (used && !strncmp(cmd,"ROW ",4) && used + strlen(cmd+4) < sizeof(transfer)) {
    size_t len = strlen(cmd+4);
    memcpy(transfer+used,cmd+4,len);
    used += len;
    transfer[used++] = '\n';
    reply = "OK MAP ROW";
  } else if (used && !strncmp(cmd,"SAVE ",5) && strlen(cmd+5) == 8) {
    char *end;
    uint32_t expected = strtoul(cmd+5,&end,16);
    unsigned size = used;
    used = 0;
    reply = *end || expected != checksum(size) ? "ERR MAP checksum" :
            install(size) ? "OK MAP SAVE" : "ERR MAP file";
  } else used = 0;
  Serial.println(reply);
}
#endif
