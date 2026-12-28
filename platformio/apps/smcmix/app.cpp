#include "toern_app_api.h"
#if TOERN_APP_SMCMIX
#include "toern_app_controller.h"
#include "toern_control_input.h"
#include "toern_usb_midi_host.h"
#if TOERN_USB_HOST
#include "smcmix_midi.h"
#include <USBHost_t36.h>
#endif

namespace {
bool enabled = false;  // Related M-VAVE controllers reuse the mixer's USB ID.
bool entryHeld = true;
bool connected = false;
uint8_t drainPasses = 0;
Mode mixerMode = {"SMCMIX", {0,0,0,0}, {0,0,0,0}, {0,0,0,0},
                  {0x00FF00,0x000000,0x000000,0x0000FF}};

#if TOERN_USB_HOST
constexpr uint16_t sincoVendor = 0x4353;
constexpr uint16_t mixerProduct = 0x4B4D;
uint8_t fnSources = 0;
uint32_t sentLights = 0;
bool refreshLights = true;
elapsedMillis lightTimer;

FLASHMEM MIDIDeviceBase *mixerPort() {
  MIDIDeviceBase *port = appUsbMidiHostPort();
  return port && port->idVendor() == sincoVendor && port->idProduct() == mixerProduct
             ? port : nullptr;
}

FLASHMEM void sendLights(MIDIDeviceBase &port, uint32_t lights) {
  if (port.outputSpace() < 38) return; // Retry the entire LED delta next pass.
  static constexpr uint8_t transport[] = {
    smcmix::play, smcmix::pause, smcmix::record, smcmix::rewind, smcmix::bankRight
  };
  const uint32_t changed = refreshLights ? UINT32_MAX : lights ^ sentLights;
  auto send = [&](unsigned bit, uint8_t note) {
    const uint32_t mask = 1u << bit;
    if (changed & mask) port.sendNoteOn(note, lights & mask ? 127 : 0,
                                       smcmix::buttonChannel, smcmix::cable);
  };
  for (uint8_t strip = 0; strip < 8; ++strip) {
    send(strip, smcmix::muteFirst + strip);
    send(strip + 8, smcmix::singleFirst + strip);
    send(strip + 16, smcmix::filterFirst + strip);
    if (refreshLights) port.sendNoteOn(smcmix::squareFirst + strip, 0,
                                       smcmix::buttonChannel, smcmix::cable);
  }
  for (unsigned index = 0; index < sizeof(transport); ++index) send(index + 24, transport[index]);
  if (refreshLights) port.sendNoteOn(smcmix::fastForward, 0, smcmix::buttonChannel, smcmix::cable);
  sentLights = lights;
  refreshLights = false;
}

FLASHMEM void resetMixer() {
  if (MIDIDeviceBase *port = mixerPort()) sendLights(*port, 0);
  connected = false;
  drainPasses = 0;
  refreshLights = true;
  fnSources = 0;
  appMixerSetFnHeld(false);
  appMixerSetRecordHeld(false);
  appMixerClearEncoderTurns();
}

// Let the panel process each screen change, turn or held edge before reading another event.
FLASHMEM bool handleEvent(const smcmix::Event &event) {
  using smcmix::Action;
  bool waitForPanel = false;
  switch (event.action) {
    case Action::None:
      return false;
    case Action::Volume:
      appMixerSetVolume(event.voice, event.value);
      break;
    case Action::Turn:
      waitForPanel = appMixerTurnEncoder(event.voice, event.value);
      break;
    case Action::Filter:
      appMixerOpenVoiceFilter(event.voice);
      waitForPanel = true;
      break;
    case Action::CursorX:
      waitForPanel = appMixerMoveCursor(event.value, 0);
      break;
    case Action::CursorY:
      waitForPanel = appMixerMoveCursor(0, event.value);
      break;
    case Action::Menu:
      if (appMixerMenuOpen()) appMixerConfirmMenu();
      else appMixerOpenMenu();
      waitForPanel = true;
      break;
    case Action::Back:
      appMixerBackToDraw();
      waitForPanel = true;
      break;
    case Action::Mute:
      appMixerToggleMute(event.voice);
      break;
    case Action::Single:
      appMixerToggleSingleVoice(event.voice);
      waitForPanel = true;
      break;
    case Action::Play:
      if (!appIsPlaying()) appPlay();
      break;
    case Action::Pause:
      if (appIsPlaying() && !toernAppPausesSequencer()) appPause();
      break;
    case Action::RecHold:
      appMixerSetRecordHeld(event.value);
      waitForPanel = true;
      break;
    case Action::FnHold: {
      const uint8_t bit = event.voice == smcmix::shift ? 1 : 2;
      if (event.value) fnSources |= bit;
      else fnSources &= ~bit;
      appMixerSetFnHeld(fnSources != 0);
      waitForPanel = true;
      break;
    }
  }
  appNoteActivity();
  return waitForPanel;
}

FLASHMEM void service() {
  if (!enabled || !appUsbMidiHostService()) return;
  MIDIDeviceBase *port = mixerPort();
  if (!port) {
    if (connected || drainPasses) resetMixer();
    return;
  }
  if (!connected) {
    // Drop input queued before enabling the app. A SysEx fragment can make read() return false.
    // The host ring holds 400 packets. Spend at most one normal input
    // budget per pass, and never wait indefinitely for an active mixer.
    bool received = false;
    for (unsigned i = 0; i < 16; ++i) received |= port->read();
    if (received && ++drainPasses < 25) return;
    connected = true;
    drainPasses = 0;
    return;
  }
  for (unsigned budget = 0; budget < 16 && port->read(); ++budget) {
    if (handleEvent(smcmix::decode(port->getCable(), port->getType(), port->getChannel(),
                                  port->getData1(), port->getData2()))) break;
  }
  if (!refreshLights && lightTimer < 40) return;
  lightTimer = 0;
  uint32_t lights = 0;
  const unsigned singleVoice = appMixerSingleVoice();
  if (singleVoice) lights |= 1u << (8 + singleVoice - 1);
  for (unsigned ch = 1; ch <= 8; ++ch) {
    if (appControllerGetMuted(ch)) lights |= 1u << (ch - 1);
  }
  const unsigned filterVoice = appMixerFilterVoice();
  if (filterVoice >= 1 && filterVoice <= 8) lights |= 1u << (16 + filterVoice - 1);
  lights |= 1u << (appIsPlaying() ? 24 : 25);
  if (appMixerRecHeld() || appMixerRecording()) lights |= 1u << 26;
  if (fnSources) lights |= 1u << 27;
  if (appMixerMenuOpen()) lights |= 1u << 28;
  sendLights(*port, lights);
}
#else
void service() {}
void resetMixer() {}
#endif

FLASHMEM void enter() { entryHeld = true; }

FLASHMEM void draw() {
  static elapsedMillis frame;
  if (frame < 33) return;
  frame = 0;
  appClearLeds();
  appDrawText("SMCMIX", 2, 10, UI_GREEN);
  const char *status = !appUsbMidiHostAvailable() ? "NO USB" : !enabled ? "OFF" :
                       connected ? "ON" : appUsbMidiHostStatus();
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
    enabled = !enabled;
    if (!enabled) resetMixer();
  } else if (states[3] == 1 || states[3] == 2) {
    appExitToApps();
  }
}
}

ToernApp smcmixApp = [] {
  ToernApp app = {
    "SMCM", "SMCMIX", CRGB(0, 220, 120), &mixerMode,
    APP_FLAG_SHOW_IN_APPS_MENU | APP_FLAG_OWN_TOUCH_PADS,
    nullptr, nullptr, enter, nullptr, nullptr, draw, buttons, nullptr, nullptr, nullptr, nullptr
  };
  app.onInputLoop = service;
  return app;
}();
TOERN_REGISTER_APP(smcmixApp);
#endif
