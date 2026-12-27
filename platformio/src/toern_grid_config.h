#pragma once

#include <stdint.h>
#include "toern_grid_bindings.h"

namespace toern_grid {

enum class Action : uint8_t {
  None, OpenFilter, StartTransport, PauseTransport, Generate, UndoGeneration, ClearPage,
  ToggleFullMute, CycleInputMonitoring, SetNote, DeleteNote, RecordLiveNote,
  CopyPage, PastePage, CopyOrPastePage, CancelCopy, OpenNoteShift
};

constexpr unsigned gridModes = 2;
constexpr unsigned maxBindings = 32;
constexpr unsigned maxFileBytes = 8192;

struct Binding {
  Action action = Action::None;
  // Press snapshots use base 3. Long releases use base 4 with an offset of 81.
  // FN selectors encode encoder * 10 + digit in a separate table.
  uint16_t selector = 0;
  uint8_t modes = 3;
  bool fromIdle = false;
  uint8_t row = 0;
  bool cancelCopy = false;
};

struct Config {
  TurnBindings turns[gridModes];
  Binding snapshots[maxBindings];
  Binding fn[maxBindings];
  uint8_t snapshotCount = 0;
  uint8_t fnCount = 0;
};

constexpr int snapshotIndex(const uint8_t states[4]) {
  int press = 0;
  int release = 0;
  bool released = false;
  for (int i = 0; i < 4; ++i) {
    const unsigned digit = states[i];
    if (digit > 2 && digit != 9) return -1;
    released |= digit == 9;
    press = press * 3 + digit;
    release = release * 4 + (digit == 9 ? 3 : digit);
  }
  return released ? 81 + release : press;
}

inline bool matches(const Binding &binding, int selector, bool single, bool idle, unsigned row) {
  return binding.selector == selector && (binding.modes & (single ? 2 : 1))
      && (!binding.fromIdle || idle) && (!binding.row || binding.row == row);
}

inline bool isNoteAction(Action action) {
  return action == Action::SetNote || action == Action::DeleteNote || action == Action::RecordLiveNote;
}

inline bool inScope(const Binding &binding, bool single, unsigned row) {
  return (binding.modes & (single ? 2 : 1)) && (!binding.row || binding.row == row);
}

inline bool defersNotePress(const Config &config, bool single, unsigned row, int encoder) {
  constexpr int snapshotPlaces[] = {27, 9, 3, 1};
  const int releasePlace = 1 << (2 * (3 - encoder));
  for (unsigned i = 0; i < config.snapshotCount; ++i) {
    const auto &binding = config.snapshots[i];
    if (!inScope(binding, single, row)) continue;
    if (!isNoteAction(binding.action) && binding.action != Action::CopyPage
        && binding.action != Action::PastePage && binding.action != Action::CopyOrPastePage
        && binding.action != Action::OpenNoteShift) continue;
    const auto code = binding.selector;
    const int digit = code < 81 ? code / snapshotPlaces[encoder] % 3 : (code - 81) / releasePlace % 4;
    if (digit != 0) return true;
  }
  return false;
}

inline bool hasCancelCopyRelease(const Config &config, bool single, unsigned row, int encoder) {
  constexpr int snapshotPlaces[] = {27, 9, 3, 1};
  const int longRelease = 81 + 3 * (1 << (2 * (3 - encoder)));
  for (unsigned i = 0; i < config.snapshotCount; ++i) {
    const auto &binding = config.snapshots[i];
    if (binding.action == Action::CancelCopy && inScope(binding, single, row)
        && (binding.selector == snapshotPlaces[encoder] || binding.selector == longRelease)) return true;
  }
  return false;
}

inline ButtonBindings feedbackButtons(const Config &config, bool single, unsigned row, bool fn = false) {
  ButtonBindings buttons;
  const auto show = [&](const Binding &binding, int encoder) {
    int8_t *target = nullptr;
    switch (binding.action) {
      case Action::StartTransport:
      case Action::PauseTransport: target = &buttons.transport; break;
      case Action::Generate: target = &buttons.fnGenerate; break;
      case Action::UndoGeneration: target = &buttons.fnUndo; break;
      case Action::ToggleFullMute: target = &buttons.fnFullMute; break;
      case Action::CancelCopy: target = &buttons.cancelCopy; break;
      case Action::CopyOrPastePage: target = &buttons.copyOrPaste; break;
      case Action::CopyPage: target = &buttons.copyPage; break;
      case Action::PastePage: target = &buttons.pastePage; break;
      case Action::ClearPage: if (row == 16) target = &buttons.clearPage; break;
      case Action::OpenNoteShift: if (single) target = &buttons.noteShift; break;
      case Action::SetNote: target = &buttons.setNote; break;
      case Action::DeleteNote: target = &buttons.deleteNote; break;
      case Action::RecordLiveNote: target = &buttons.recordLiveNote; break;
      default: break;
    }
    if (target && *target < 0) *target = encoder;
  };
  if (fn) {
    for (unsigned i = 0; i < config.fnCount; ++i) {
      const auto &binding = config.fn[i];
      if (inScope(binding, single, row)) show(binding, binding.selector / 10);
    }
  } else {
    for (unsigned i = 0; i < config.snapshotCount; ++i) {
      const auto &binding = config.snapshots[i];
      if (!inScope(binding, single, row)) continue;
      for (int encoder = 3, place = 1, releasePlace = 1; encoder >= 0; --encoder, place *= 3, releasePlace *= 4) {
        if (binding.selector == place || binding.selector == 2 * place || binding.selector == 81 + 3 * releasePlace) {
          show(binding, encoder);
          break;
        }
      }
    }
  }
  return buttons;
}

const Config &activeConfig();
bool loadConfigFromCard();

} // namespace toern_grid
