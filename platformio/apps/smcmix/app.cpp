#include "toern_app_api.h"
#if TOERN_APP_SMCMIX
#include "toern_app_controller.h"
#include "toern_usb_midi_host.h"
#if TOERN_USB_HOST
#include "smcmix_midi.h"
#include <USBHost_t36.h>
#endif

namespace {
bool enabled = false;  // Related M-VAVE controllers reuse the mixer's USB ID.
bool entryHeld = true;
bool connected = false;
Mode mixerMode = {"SMCMIX", {0,0,0,0}, {0,0,0,0}, {0,0,0,0},
                  {0x00FF00,0x000000,0x000000,0x0000FF}};

#if TOERN_USB_HOST
constexpr uint16_t sincoVendor = 0x4353;
constexpr uint16_t mixerProduct = 0x4B4D;
uint8_t soloMask = 0;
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
  static constexpr uint8_t notes[] = {
    smcmix::muteFirst, smcmix::muteFirst + 1, smcmix::muteFirst + 2, smcmix::muteFirst + 3,
    smcmix::muteFirst + 4, smcmix::muteFirst + 5, smcmix::muteFirst + 6, smcmix::muteFirst + 7,
    smcmix::soloFirst, smcmix::soloFirst + 1, smcmix::soloFirst + 2, smcmix::soloFirst + 3,
    smcmix::soloFirst + 4, smcmix::soloFirst + 5, smcmix::soloFirst + 6, smcmix::soloFirst + 7,
    smcmix::play, smcmix::pause, smcmix::record, smcmix::rewind
  };
  const uint32_t changed = refreshLights ? UINT32_MAX : lights ^ sentLights;
  for (unsigned index = 0; index < sizeof(notes); ++index) {
    const uint32_t bit = 1u << index;
    if (changed & bit) port.sendNoteOn(notes[index], lights & bit ? 127 : 0,
                                      smcmix::buttonChannel, smcmix::cable);
  }
  sentLights = lights;
  refreshLights = false;
}

FLASHMEM void resetMixer() {
  if (MIDIDeviceBase *port = mixerPort()) sendLights(*port, 0);
  connected = false;
  refreshLights = true;
  soloMask = fnSources = 0;
  appMixerSetSoloMask(0);
  appMixerSetFnHeld(false);
  appMixerSetRecordHeld(false);
}

// Return after a held edge so the normal panel loop sees it before another edge.
FLASHMEM bool handleEvent(const smcmix::Event &event) {
  using smcmix::Action;
  switch (event.action) {
    case Action::None:
      return false;
    case Action::Volume:
      appMixerSetVolume(event.voice, event.value);
      break;
    case Action::FastFilter:
      appMixerTurnFastFilter(event.voice, event.value);
      break;
    case Action::Mute:
      appMixerToggleMute(event.voice);
      break;
    case Action::Solo:
      soloMask ^= 1u << (event.voice - 1);
      appMixerSetSoloMask(soloMask);
      break;
    case Action::Play:
      if (!appIsPlaying()) appPlay();
      break;
    case Action::Pause:
      if (appIsPlaying() && !toernAppPausesSequencer()) appPause();
      break;
    case Action::RecHold:
      appMixerSetRecordHeld(event.value);
      break;
    case Action::FnHold: {
      const uint8_t bit = event.voice == smcmix::shift ? 1 : 2;
      if (event.value) fnSources |= bit;
      else fnSources &= ~bit;
      appMixerSetFnHeld(fnSources != 0);
      break;
    }
  }
  appNoteActivity();
  return event.action == Action::RecHold || event.action == Action::FnHold;
}

FLASHMEM void service() {
  if (!enabled || !appUsbMidiHostService()) return;
  MIDIDeviceBase *port = mixerPort();
  if (!port) {
    if (connected) resetMixer();
    return;
  }
  if (!connected) {
    // Drop input queued before enabling the app. A SysEx fragment can make read() return false.
    for (unsigned budget = 0; budget < 512; ++budget) port->read();
    connected = true;
  }
  for (unsigned budget = 0; budget < 16 && port->read(); ++budget) {
    if (handleEvent(smcmix::decode(port->getCable(), port->getType(), port->getChannel(),
                                  port->getData1(), port->getData2()))) break;
  }
  if (!refreshLights && lightTimer < 40) return;
  lightTimer = 0;
  uint32_t lights = uint32_t(soloMask) << 8;
  for (unsigned ch = 1; ch <= 8; ++ch) {
    if (appControllerGetMuted(ch)) lights |= 1u << (ch - 1);
  }
  lights |= 1u << (appIsPlaying() ? 16 : 17);
  if (appMixerRecHeld() || appMixerRecording()) lights |= 1u << 18;
  if (fnSources) lights |= 1u << 19;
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
                       connected ? "ON" : "WAIT";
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
