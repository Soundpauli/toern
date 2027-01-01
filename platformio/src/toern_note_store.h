#pragma once
#include <stdint.h>
#include <string.h>

// Fixed pattern store: only notes that are set. Several voices may share a
// step and row; the same voice keeps at most one note on that cell.
static constexpr uint16_t NOTE_STORE_CAP = 512;
static constexpr uint8_t NOTE_STORE_PITCH_NONE = 0xFF;

struct StoredNote {
  uint16_t step;
  uint8_t row;
  uint8_t channel;
  uint8_t velocity;
  uint8_t probability;
  uint8_t condition;
  uint8_t midiPitch;
} __attribute__((packed));
static_assert(sizeof(StoredNote) == 8, "stored note must stay packed");

struct NoteBank {
  uint16_t count;
  StoredNote notes[NOTE_STORE_CAP];
};

inline Note noteFromStored(const StoredNote &src) {
  Note out{};
  out.channel = src.channel;
  out.velocity = src.velocity;
  out.probability = src.probability;
  out.condition = src.condition;
  out.midiPitch = src.midiPitch;
  return out;
}

inline StoredNote storedFromNote(uint16_t step, uint8_t row, const Note &src) {
  StoredNote out{};
  out.step = step;
  out.row = row;
  out.channel = src.channel;
  out.velocity = src.velocity;
  out.probability = src.probability;
  out.condition = src.condition;
  out.midiPitch = src.midiPitch;
  return out;
}

inline bool storedBefore(const StoredNote &a, const StoredNote &b) {
  if (a.step != b.step) return a.step < b.step;
  if (a.row != b.row) return a.row < b.row;
  return a.channel < b.channel;
}

inline void noteBankClear(NoteBank &bank) { bank.count = 0; }

// DMAMEM and EXTMEM banks keep stale bytes across reset. A count past the
// store is leftover RAM, not a real pattern.
inline uint16_t noteBankLen(const NoteBank &bank) {
  return bank.count <= NOTE_STORE_CAP ? bank.count : 0;
}

inline void noteBankCopy(NoteBank &dst, const NoteBank &src) {
  const uint16_t n = noteBankLen(src);
  dst.count = n;
  if (n) memcpy(dst.notes, src.notes, sizeof(StoredNote) * n);
}

inline bool noteBankEqual(const NoteBank &a, const NoteBank &b) {
  const uint16_t n = noteBankLen(a);
  return n == noteBankLen(b) && (n == 0 || memcmp(a.notes, b.notes, sizeof(StoredNote) * n) == 0);
}

inline int noteBankLowerBound(const NoteBank &bank, uint16_t step) {
  int lo = 0, hi = noteBankLen(bank);
  while (lo < hi) {
    const int mid = (lo + hi) / 2;
    if (bank.notes[mid].step < step) lo = mid + 1;
    else hi = mid;
  }
  return lo;
}

inline int noteBankFindVoice(const NoteBank &bank, uint16_t step, uint8_t row, uint8_t channel) {
  for (int i = noteBankLowerBound(bank, step); i < (int)noteBankLen(bank) && bank.notes[i].step == step; ++i) {
    if (bank.notes[i].row == row && bank.notes[i].channel == channel) return i;
  }
  return -1;
}

inline int noteBankFindDisplay(const NoteBank &bank, uint16_t step, uint8_t row, uint8_t focus) {
  int first = -1;
  for (int i = noteBankLowerBound(bank, step); i < (int)noteBankLen(bank) && bank.notes[i].step == step; ++i) {
    if (bank.notes[i].row != row || bank.notes[i].channel == 0) continue;
    if (focus && bank.notes[i].channel == focus) return i;
    if (first < 0) first = i;
  }
  return first;
}

inline Note noteBankCell(const NoteBank &bank, uint16_t step, uint8_t row, uint8_t focus) {
  const int at = noteBankFindDisplay(bank, step, row, focus);
  if (at < 0) {
    Note empty{};
    empty.velocity = 100;
    empty.probability = 100;
    empty.condition = 1;
    empty.midiPitch = NOTE_STORE_PITCH_NONE;
    return empty;
  }
  return noteFromStored(bank.notes[at]);
}

inline bool noteBankEraseAt(NoteBank &bank, int at) {
  if (at < 0 || at >= (int)noteBankLen(bank)) return false;
  if (at + 1 < (int)noteBankLen(bank)) memmove(&bank.notes[at], &bank.notes[at + 1], sizeof(StoredNote) * (noteBankLen(bank) - at - 1));
  bank.count = (uint16_t)(noteBankLen(bank) - 1);
  return true;
}

inline bool noteBankEraseVoice(NoteBank &bank, uint16_t step, uint8_t row, uint8_t channel) {
  return noteBankEraseAt(bank, noteBankFindVoice(bank, step, row, channel));
}

inline int noteBankEraseCell(NoteBank &bank, uint16_t step, uint8_t row) {
  int removed = 0;
  for (int i = (int)noteBankLen(bank) - 1; i >= 0; --i) {
    if (bank.notes[i].step == step && bank.notes[i].row == row) {
      noteBankEraseAt(bank, i);
      ++removed;
    }
  }
  return removed;
}

inline int noteBankEraseChannel(NoteBank &bank, uint8_t channel) {
  int removed = 0;
  for (int i = (int)noteBankLen(bank) - 1; i >= 0; --i) {
    if (bank.notes[i].channel == channel) {
      noteBankEraseAt(bank, i);
      ++removed;
    }
  }
  return removed;
}

inline bool noteBankVoice(const NoteBank &bank, uint16_t step, uint8_t row, uint8_t channel, Note &out) {
  const int at = noteBankFindVoice(bank, step, row, channel);
  if (at < 0) return false;
  out = noteFromStored(bank.notes[at]);
  return true;
}

inline bool noteBankHasVoice(const NoteBank &bank, uint16_t step, uint8_t row, uint8_t channel) {
  return noteBankFindVoice(bank, step, row, channel) >= 0;
}

inline bool noteBankCellOccupied(const NoteBank &bank, uint16_t step, uint8_t row) {
  return noteBankFindDisplay(bank, step, row, 0) >= 0;
}

// Insert or replace the same voice on this cell. Returns false when the bank is full.
inline bool noteBankPut(NoteBank &bank, uint16_t step, uint8_t row, const Note &value) {
  if (!value.channel || step == 0 || row == 0) return false;
  const int existing = noteBankFindVoice(bank, step, row, value.channel);
  if (existing >= 0) {
    bank.notes[existing] = storedFromNote(step, row, value);
    return true;
  }
  if (noteBankLen(bank) >= NOTE_STORE_CAP) return false;
  const StoredNote item = storedFromNote(step, row, value);
  int at = noteBankLen(bank);
  while (at > 0 && storedBefore(item, bank.notes[at - 1])) --at;
  if (at < (int)noteBankLen(bank)) memmove(&bank.notes[at + 1], &bank.notes[at], sizeof(StoredNote) * (noteBankLen(bank) - at));
  bank.notes[at] = item;
  bank.count = (uint16_t)(noteBankLen(bank) + 1);
  return true;
}

inline bool noteBankWriteVoice(NoteBank &bank, uint16_t step, uint8_t row, const Note &value) {
  if (!value.channel) return false;
  return noteBankPut(bank, step, row, value);
}

inline bool noteBankFull(const NoteBank &bank) { return noteBankLen(bank) >= NOTE_STORE_CAP; }

inline uint16_t noteBankCount(const NoteBank &bank) { return noteBankLen(bank); }

// Merge two sorted streams into scratch. A zero voice replaces the full
// page. SINGLE filters the source voice and remaps it to the target voice.
inline bool noteBankStagePage(NoteBank &out, const NoteBank &old, unsigned first, unsigned width,
                              const StoredNote *source, unsigned count, unsigned sourceFirst,
                              uint8_t fromVoice, uint8_t toVoice) {
  noteBankClear(out);
  unsigned i = 0, j = 0;
  const unsigned n = noteBankLen(old);
  while (i < n || j < count) {
    if (i < n) {
      const auto &v = old.notes[i];
      if (v.step >= first && v.step < first + width && (!toVoice || v.channel == toVoice)) {
        ++i;
        continue;
      }
    }
    StoredNote incoming{};
    if (j < count) {
      incoming = source[j];
      if (incoming.step < sourceFirst || incoming.step >= sourceFirst + width ||
          (fromVoice && incoming.channel != fromVoice)) {
        ++j;
        continue;
      }
      incoming.step = first + incoming.step - sourceFirst;
      if (toVoice) incoming.channel = toVoice;
    }
    if (out.count == NOTE_STORE_CAP) return false;
    if (j < count && (i == n || storedBefore(incoming, old.notes[i]))) {
      out.notes[out.count++] = incoming;
      ++j;
    } else {
      out.notes[out.count++] = old.notes[i++];
    }
  }
  return true;
}

// Primary note of a cell is the lowest channel, so the legacy file prefix is stable.
inline bool noteBankPrimary(const NoteBank &bank, uint16_t step, uint8_t row, Note &out) {
  int best = -1;
  for (int i = noteBankLowerBound(bank, step); i < (int)noteBankLen(bank) && bank.notes[i].step == step; ++i) {
    if (bank.notes[i].row != row || bank.notes[i].channel == 0) continue;
    if (best < 0 || bank.notes[i].channel < bank.notes[best].channel) best = i;
  }
  if (best < 0) return false;
  out = noteFromStored(bank.notes[best]);
  return true;
}

inline bool noteBankIsPrimary(const NoteBank &bank, unsigned index) {
  return index == 0 || bank.notes[index - 1].step != bank.notes[index].step
                    || bank.notes[index - 1].row != bank.notes[index].row;
}

inline uint16_t noteBankExtraCount(const NoteBank &bank) {
  uint16_t extras = 0;
  for (unsigned i = 1; i < noteBankLen(bank); ++i) if (!noteBankIsPrimary(bank, i)) ++extras;
  return extras;
}

// Convert an occupied dense cell. Rejects a file that would exceed the store.
inline bool noteBankLoadCell(NoteBank &bank, uint16_t step, uint8_t row, const Note &value) {
  if (!value.channel) return true;
  return noteBankPut(bank, step, row, value);
}

extern uint8_t noteDisplayFocus;

struct NoteCell {
  NoteBank *bank = nullptr;
  Note (*dense)[17] = nullptr;
  uint16_t step = 0;
  uint8_t row = 0;

  Note read() const {
    if (dense) return dense[step][row];
    if (!bank) {
      Note empty{};
      empty.velocity = 100;
      empty.probability = 100;
      empty.condition = 1;
      empty.midiPitch = NOTE_STORE_PITCH_NONE;
      return empty;
    }
    return noteBankCell(*bank, step, row, noteDisplayFocus);
  }

  void write(const Note &value) const {
    if (dense) {
      dense[step][row] = value;
      return;
    }
    if (!bank) return;
    const Note current = noteBankCell(*bank, step, row, noteDisplayFocus);
    if (!value.channel) {
      if (current.channel) noteBankEraseVoice(*bank, step, row, current.channel);
      return;
    }
    if (current.channel && current.channel != value.channel) noteBankEraseVoice(*bank, step, row, current.channel);
    noteBankPut(*bank, step, row, value);
  }

  struct Field {
    const NoteCell *cell;
    uint8_t Note::*member;
    operator uint8_t() const { return cell->read().*member; }
    Field &operator=(uint8_t value) {
      Note next = cell->read();
      next.*member = value;
      cell->write(next);
      return *this;
    }
    Field &operator=(int value) { return *this = (uint8_t)value; }
    Field &operator=(unsigned value) { return *this = (uint8_t)value; }
    Field &operator=(unsigned long value) { return *this = (uint8_t)value; }
    Field &operator=(long value) { return *this = (uint8_t)value; }
    Field &operator=(double value) { return *this = (uint8_t)value; }
  };

  Field channel{this, &Note::channel};
  Field velocity{this, &Note::velocity};
  Field probability{this, &Note::probability};
  Field condition{this, &Note::condition};
  Field midiPitch{this, &Note::midiPitch};

  NoteCell() = default;
  NoteCell(NoteBank *bank_, Note (*dense_)[17], uint16_t step_, uint8_t row_)
      : bank(bank_), dense(dense_), step(step_), row(row_) {}
  NoteCell(const NoteCell &other)
      : bank(other.bank), dense(other.dense), step(other.step), row(other.row) {}
  NoteCell &operator=(const NoteCell &other) {
    write(other.read());
    return *this;
  }
  NoteCell &operator=(const Note &value) {
    write(value);
    return *this;
  }
  operator Note() const { return read(); }
};

struct NoteColumn {
  NoteBank *bank = nullptr;
  Note (*dense)[17] = nullptr;
  uint16_t step = 0;
  NoteCell operator[](int row) const { return NoteCell(bank, dense, step, (uint8_t)row); }
};

struct NoteGridView {
  NoteBank *bank = nullptr;
  Note (*dense)[17] = nullptr;

  NoteGridView() = default;
  NoteGridView(NoteBank *bank_) : bank(bank_) {}
  NoteGridView(Note (*dense_)[17]) : dense(dense_) {}

  NoteColumn operator[](int step) const { return NoteColumn{bank, dense, (uint16_t)step}; }

  NoteGridView &operator=(NoteBank *bank_) {
    bank = bank_;
    dense = nullptr;
    return *this;
  }
  NoteGridView &operator=(Note (*dense_)[17]) {
    dense = dense_;
    bank = nullptr;
    return *this;
  }
  NoteGridView &operator=(const NoteGridView &other) {
    bank = other.bank;
    dense = other.dense;
    return *this;
  }

  bool operator==(const NoteGridView &other) const { return bank == other.bank && dense == other.dense; }
  bool operator!=(const NoteGridView &other) const { return !(*this == other); }
  bool operator==(NoteBank *bank_) const { return dense == nullptr && bank == bank_; }
  bool operator!=(NoteBank *bank_) const { return !(*this == bank_); }
  bool operator==(Note (*dense_)[17]) const { return dense == dense_ && bank == nullptr; }
  bool operator!=(Note (*dense_)[17]) const { return !(*this == dense_); }
  explicit operator bool() const { return bank || dense; }
};

inline bool operator==(NoteBank *bank, const NoteGridView &view) { return view == bank; }
inline bool operator!=(NoteBank *bank, const NoteGridView &view) { return view != bank; }
inline bool operator==(Note (*dense)[17], const NoteGridView &view) { return view == dense; }
inline bool operator!=(Note (*dense)[17], const NoteGridView &view) { return view != dense; }
