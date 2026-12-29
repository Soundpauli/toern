#pragma once
#include "smcmix_midi.h"
#include "toern_app_api.h"
#include "toern_app_controller.h"
#include "toern_control_input.h"

namespace smcmix {
// Let the panel process each screen change, turn or held edge before reading another event.
FLASHMEM static bool handleEvent(uint8_t &fnSources, const smcmix::Event &event) {
  using smcmix::Action;
  bool waitForPanel = false;
  switch (event.action) {
    default: // Additional MIDIMAP-only commands are handled before this dispatcher.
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

}
