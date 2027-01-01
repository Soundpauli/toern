#pragma once

#include <string.h>
#include "toern_grid_defaults.h"

namespace toern_grid {

// The card schema contains only ASCII setting identifiers. Parse it once at
// boot, with bounded storage and without allocating or doing I/O in dispatch.
// These routines and their visitors only run while reading /controls.json at boot.
#if TOERN_EXT_TOUCH && defined(__IMXRT1062__)
#define TOERN_GRID_BOOT_CODE __attribute__((section(".flashmem.grid_config"), noinline))
#else
#define TOERN_GRID_BOOT_CODE
#endif
class ConfigReader {
public:
  using ReadByte = int (*)(void *);
  ConfigReader(ReadByte read, void *source) : read(read), source(source) {}

  TOERN_GRID_BOOT_CODE bool parse(Config &out) {
    if (!object([&](const char *key) TOERN_GRID_BOOT_CODE {
      if (!strcmp(key, "format") && flag(rootFields, 1)) return literalString("toern-grid-controls");
      if (!strcmp(key, "format_version") && flag(rootFields, 2)) {
        if (take('6')) formatVersion = 6;
        else if (take('5')) formatVersion = 5;
        else if (take('4')) formatVersion = 4;
        else return false;
        return true;
      }
      if (!strcmp(key, "turns") && flag(rootFields, 4)) return turns(out);
      if (!strcmp(key, "snapshots") && flag(rootFields, 8)) return snapshots(out);
      if (!strcmp(key, "fn") && flag(rootFields, 16)) return array([&] { return binding(out, -1); });
      if (!strcmp(key, "release_snapshots") && flag(rootFields, 32)) return releases(out);
      return false;
    })) return false;
    if ((rootFields & 31) != 31 || peek() != -1
        || legacyTurnModes != (formatVersion == 4 ? 3 : 0)) return false;
    if (formatVersion < 6) {
      addLegacyBinding(out, {Action::CopyOrPastePage, 1, 3, false, 16});
      addLegacyBinding(out, {Action::OpenNoteShift, 9, 2, false, 16});
      addLegacyBinding(out, {Action::CancelCopy, 27});
      addLegacyBinding(out, {Action::CancelCopy, 81 + 3 * 64});
    }
    return true;
  }

private:
  ReadByte read;
  void *source;
  int next = -2;
  unsigned bytes = 0;
  uint8_t rootFields = 0;
  uint8_t formatVersion = 0;
  uint8_t legacyTurnModes = 0;

  static void addLegacyBinding(Config &out, const Binding &binding) {
    for (unsigned i = 0; i < out.snapshotCount; ++i) {
      const auto &prior = out.snapshots[i];
      if (prior.selector == binding.selector && (prior.modes & binding.modes)
          && (!prior.row || !binding.row || prior.row == binding.row)) return;
    }
    if (out.snapshotCount < maxBindings) out.snapshots[out.snapshotCount++] = binding;
  }

  int peek() {
    if (next != -2) return next;
    do {
      next = read(source);
      if (next >= 0 && ++bytes > maxFileBytes) return next = -3;
    } while (next == ' ' || next == '\t' || next == '\n' || next == '\r');
    return next;
  }

  bool take(int expected) {
    if (peek() != expected) return false;
    next = -2;
    return true;
  }

  bool string(char (&out)[32]) {
    if (!take('"')) return false;
    for (unsigned i = 0; i < sizeof(out); ++i) {
      const int ch = read(source);
      if (++bytes > maxFileBytes) return false;
      if (ch == '"') { out[i] = 0; return true; }
      if (ch < 32 || ch >= 127 || ch == '\\') return false;
      out[i] = char(ch);
    }
    return false;
  }

  bool literalString(const char *expected) {
    char value[32];
    return string(value) && !strcmp(value, expected);
  }

  bool boolean(bool &value) {
    value = take('t');
    if (!value && !take('f')) return false;
    for (const char *rest = value ? "rue" : "alse"; *rest; ++rest) {
      if (++bytes > maxFileBytes || read(source) != *rest) return false;
    }
    return true;
  }

  bool rowNumber(uint8_t &value) {
    const int first = peek();
    if (first < '1' || first > '9') return false;
    take(first);
    value = first - '0';
    const int second = read(source);
    if (second >= 0 && ++bytes > maxFileBytes) return false;
    if (second >= '0' && second <= '9') {
      value = value * 10 + second - '0';
    } else {
      next = second;
      if (next == ' ' || next == '\t' || next == '\n' || next == '\r') next = -2;
    }
    return value <= 16;
  }

  static bool flag(uint8_t &flags, uint8_t bit) {
    if (flags & bit) return false;
    flags |= bit;
    return true;
  }

  template<typename Item> bool object(Item item) {
    if (!take('{')) return false;
    if (take('}')) return true;
    do {
      char key[32];
      if (!string(key) || !take(':') || !item(key)) return false;
    } while (take(','));
    return take('}');
  }

  template<typename Item> bool array(Item item) {
    if (!take('[')) return false;
    if (take(']')) return true;
    do {
      if (!item()) return false;
    } while (take(','));
    return take(']');
  }

  static int modeIndex(const char *key) {
    return !strcmp(key, "DRAW") ? 0 : !strcmp(key, "SINGLE") ? 1 : -1;
  }

  static int legacyLayoutIndex(const char *key) {
    return !strcmp(key, "PAGE") ? 0 : !strcmp(key, "VOLUME") ? 1 : !strcmp(key, "V+PAGE") ? 2 : -1;
  }

  static int encoderIndex(const char *key) {
    return strlen(key) == 2 && key[0] == 'E' && key[1] >= '1' && key[1] <= '4' ? key[1] - '1' : -1;
  }

  bool turnRole(TurnBindings &slots, bool single, bool &fastFilterSeen, const char *role) {
    char value[32];
    if (!string(value)) return false;
    const int encoder = encoderIndex(value);
    if (!strcmp(role, "fast_filter")) {
      if (fastFilterSeen) return false;
      fastFilterSeen = true;
      if (!strcmp(value, "OFF")) {
        slots.fastFilter = -1;
        return true;
      }
      if (encoder < 0) return false;
      // The former E3 fast-filter binding now uses E4, leaving E3 to subpattern pages.
      slots.fastFilter = encoder == 2 ? 3 : encoder;
      return true;
    }
    // E1 and E4 retain their cursor turns. Volume and gain operate on different rows.
    if (encoder != 1 && encoder != 2) return false;
    int8_t *slot = nullptr;
    if (!strcmp(role, "page")) slot = &slots.page;
    if (!strcmp(role, "voice_volume")) slot = &slots.volume;
    if (!single && !strcmp(role, "mic_gain")) slot = &slots.micGain;
    if (!single && !strcmp(role, "line_gain")) slot = &slots.lineGain;
    if (!slot || *slot >= 0) return false;
    *slot = encoder;
    return true;
  }

  static bool validTurns(const TurnBindings &slots) {
    return slots.page < 0 || slots.page != slots.volume;
  }

  TOERN_GRID_BOOT_CODE bool turns(Config &out) {
    uint8_t modes = 0;
    return object([&](const char *key) TOERN_GRID_BOOT_CODE {
      const int mode = modeIndex(key);
      if (mode < 0 || !flag(modes, 1u << mode)) return false;
      auto &slots = out.turns[mode];
      slots = {-1, -1, -1, -1, defaults.turns[mode].fastFilter};
      uint8_t legacyLayouts = 0;
      bool flat = false;
      bool fastFilterSeen = false;
      if (!object([&](const char *role) TOERN_GRID_BOOT_CODE {
        const int layout = legacyLayoutIndex(role);
        if (layout < 0) {
          flat = true;
          return !legacyLayouts && turnRole(slots, mode == 1, fastFilterSeen, role);
        }
        // Version 4 encoded three layouts. Only V+PAGE is used now.
        if (flat || !flag(legacyLayouts, 1u << layout)) return false;
        TurnBindings legacy{-1, -1, -1, -1, defaults.turns[mode].fastFilter};
        bool legacyFastFilterSeen = false;
        if (!object([&](const char *legacyRole) {
          return turnRole(legacy, mode == 1, legacyFastFilterSeen, legacyRole);
        }) || !validTurns(legacy)) return false;
        if (layout == 2) slots = legacy;
        return true;
      })) return false;
      if (legacyLayouts) {
        if (legacyLayouts != 7) return false;
        legacyTurnModes |= 1u << mode;
      }
      return validTurns(slots);
    }) && modes == 3;
  }

  bool snapshots(Config &out) {
    bool seen[81]{};
    unsigned count = 0;
    return object([&](const char *key) {
      if (strlen(key) != 4) return false;
      uint8_t digits[4];
      for (int i = 0; i < 4; ++i) digits[i] = key[i] - '0';
      const int index = snapshotIndex(digits);
      if (index < 0 || index >= 81 || seen[index]) return false;
      seen[index] = true;
      ++count;
      return array([&] { return index != 0 && binding(out, index); });
    }) && count == 81;
  }

  bool releases(Config &out) {
    bool seen[256]{};
    return object([&](const char *key) {
      if (strlen(key) != 4) return false;
      uint8_t digits[4];
      for (int i = 0; i < 4; ++i) digits[i] = key[i] - '0';
      const int index = snapshotIndex(digits);
      if (index < 81 || seen[index - 81]) return false;
      seen[index - 81] = true;
      return array([&] { return binding(out, index); });
    });
  }

  TOERN_GRID_BOOT_CODE bool binding(Config &out, int selector) {
    Binding entry;
    uint8_t fields = 0;
    int encoder = -1;
    int digit = -1;
    bool retiredAction = false;
    if (!object([&](const char *key) TOERN_GRID_BOOT_CODE {
      char value[32];
      if (!strcmp(key, "from_idle") && selector >= 0 && flag(fields, 1)) {
        return boolean(entry.fromIdle);
      }
      if (!strcmp(key, "row") && flag(fields, 32)) return rowNumber(entry.row);
      if (!strcmp(key, "cancel_copy") && flag(fields, 64)) return boolean(entry.cancelCopy);
      if (!string(value)) return false;
      if (!strcmp(key, "action") && flag(fields, 2)) {
        if (!strcmp(value, "open_filter")) entry.action = Action::OpenFilter;
        if (!strcmp(value, "start_transport")) entry.action = Action::StartTransport;
        if (!strcmp(value, "pause_transport")) entry.action = Action::PauseTransport;
        // Older cards can carry the removed BPM shortcut. Keep their other rules.
        if (!strcmp(value, "open_bpm")) {
          retiredAction = true;
          return true;
        }
        if (!strcmp(value, "generate_edit_page")) entry.action = Action::Generate;
        if (!strcmp(value, "undo_page_generation")) entry.action = Action::UndoGeneration;
        if (!strcmp(value, "copy_page")) entry.action = Action::CopyPage;
        if (!strcmp(value, "paste_page")) entry.action = Action::PastePage;
        if (!strcmp(value, "copy_or_paste_page")) entry.action = Action::CopyOrPastePage;
        if (!strcmp(value, "cancel_copy")) entry.action = Action::CancelCopy;
        if (!strcmp(value, "open_note_shift")) entry.action = Action::OpenNoteShift;
        if (!strcmp(value, "clear_page")) entry.action = Action::ClearPage;
        if (!strcmp(value, "set_note")) entry.action = Action::SetNote;
        if (!strcmp(value, "delete_note")) entry.action = Action::DeleteNote;
        if (!strcmp(value, "record_live_note")) entry.action = Action::RecordLiveNote;
        if (!strcmp(value, "cycle_input_monitoring")) entry.action = Action::CycleInputMonitoring;
        if (!strcmp(value, "toggle_full_mute") && selector < 0) entry.action = Action::ToggleFullMute;
        return entry.action != Action::None;
      }
      if (!strcmp(key, "mode") && flag(fields, 4)) {
        const int mode = modeIndex(value);
        if (mode < 0) return false;
        entry.modes = 1u << mode;
        return true;
      }
      if (selector >= 0) return false;
      if (!strcmp(key, "control") && flag(fields, 8)) return (encoder = encoderIndex(value)) >= 0;
      if (!strcmp(key, "digit") && flag(fields, 16) && strlen(value) == 1) {
        digit = value[0] - '0';
        return digit == 3 || digit == 4 || digit == 8;
      }
      return false;
    }) || (!(fields & 2)) || ((fields & 64) && entry.action != Action::ClearPage)) return false;

    const bool fn = selector < 0;
    if (fn && (encoder < 0 || digit < 0)) return false;
    if (retiredAction) return true;
    entry.selector = fn ? encoder * 10 + digit : selector;
    auto &count = fn ? out.fnCount : out.snapshotCount;
    auto *entries = fn ? out.fn : out.snapshots;
    if (count >= maxBindings) return false;
    for (unsigned i = 0; i < count; ++i) {
      const auto &prior = entries[i];
      if (prior.selector != entry.selector || !(prior.modes & entry.modes)) continue;
      if (prior.row && entry.row && prior.row != entry.row) continue;
      const bool transportPair = (prior.action == Action::StartTransport && entry.action == Action::PauseTransport)
          || (prior.action == Action::PauseTransport && entry.action == Action::StartTransport);
      if (!transportPair) return false;
    }
    entries[count++] = entry;
    return true;
  }
};

} // namespace toern_grid

#undef TOERN_GRID_BOOT_CODE
