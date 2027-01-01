/** Fixed 512-note pattern store. Several voices may share a step and row. */

export const NOTE_STORE_CAP = 512;
export const NOTE_STORE_PITCH_NONE = 255;

const FIELDS = ["channel", "velocity", "probability", "condition", "midiPitch"];

export function emptyNoteValue() {
  return { channel: 0, velocity: 100, probability: 100, condition: 1, midiPitch: NOTE_STORE_PITCH_NONE };
}

export function createNoteBank() {
  return { count: 0, notes: [] };
}

function storedBefore(a, b) {
  if (a.step !== b.step) return a.step < b.step;
  if (a.row !== b.row) return a.row < b.row;
  return a.channel < b.channel;
}

export function noteBankClear(bank) {
  bank.count = 0;
  bank.notes.length = 0;
}

export function noteBankCopy(dst, src) {
  dst.count = src.count;
  dst.notes = src.notes.slice(0, src.count).map((note) => ({ ...note }));
}

export function noteBankLowerBound(bank, step) {
  let lo = 0;
  let hi = bank.count;
  while (lo < hi) {
    const mid = (lo + hi) >> 1;
    if (bank.notes[mid].step < step) lo = mid + 1;
    else hi = mid;
  }
  return lo;
}

export function noteBankFindVoice(bank, step, row, channel) {
  for (let i = noteBankLowerBound(bank, step); i < bank.count && bank.notes[i].step === step; i++) {
    if (bank.notes[i].row === row && bank.notes[i].channel === channel) return i;
  }
  return -1;
}

export function noteBankFindDisplay(bank, step, row, focus) {
  let first = -1;
  for (let i = noteBankLowerBound(bank, step); i < bank.count && bank.notes[i].step === step; i++) {
    const note = bank.notes[i];
    if (note.row !== row || !note.channel) continue;
    if (focus && note.channel === focus) return i;
    if (first < 0) first = i;
  }
  return first;
}

export function noteBankCell(bank, step, row, focus) {
  const at = noteBankFindDisplay(bank, step, row, focus);
  return at < 0 ? emptyNoteValue() : noteFromStored(bank.notes[at]);
}

function noteFromStored(src) {
  return {
    channel: src.channel,
    velocity: src.velocity,
    probability: src.probability,
    condition: src.condition,
    midiPitch: src.midiPitch,
  };
}

function storedFromNote(step, row, src) {
  return {
    step,
    row,
    channel: src.channel,
    velocity: src.velocity,
    probability: src.probability,
    condition: src.condition,
    midiPitch: src.midiPitch,
  };
}

export function noteBankEraseAt(bank, at) {
  if (at < 0 || at >= bank.count) return false;
  bank.notes.splice(at, 1);
  bank.count = bank.notes.length;
  return true;
}

export function noteBankEraseVoice(bank, step, row, channel) {
  return noteBankEraseAt(bank, noteBankFindVoice(bank, step, row, channel));
}

export function noteBankEraseCell(bank, step, row) {
  let removed = 0;
  for (let i = bank.count - 1; i >= 0; i--) {
    if (bank.notes[i].step === step && bank.notes[i].row === row) {
      noteBankEraseAt(bank, i);
      removed++;
    }
  }
  return removed;
}

export function noteBankEraseChannel(bank, channel) {
  let removed = 0;
  for (let i = bank.count - 1; i >= 0; i--) {
    if (bank.notes[i].channel === channel) {
      noteBankEraseAt(bank, i);
      removed++;
    }
  }
  return removed;
}

export function noteBankVoice(bank, step, row, channel) {
  const at = noteBankFindVoice(bank, step, row, channel);
  return at < 0 ? null : noteFromStored(bank.notes[at]);
}

export function noteBankHasVoice(bank, step, row, channel) {
  return noteBankFindVoice(bank, step, row, channel) >= 0;
}

export function noteBankCellOccupied(bank, step, row) {
  return noteBankFindDisplay(bank, step, row, 0) >= 0;
}

export function noteBankPut(bank, step, row, value) {
  if (!value?.channel || step < 1 || row < 1) return false;
  const existing = noteBankFindVoice(bank, step, row, value.channel);
  if (existing >= 0) {
    bank.notes[existing] = storedFromNote(step, row, value);
    return true;
  }
  if (bank.count >= NOTE_STORE_CAP) return false;
  const item = storedFromNote(step, row, value);
  let at = bank.count;
  while (at > 0 && storedBefore(item, bank.notes[at - 1])) at--;
  bank.notes.splice(at, 0, item);
  bank.count = bank.notes.length;
  return true;
}

export function noteBankFull(bank) {
  return bank.count >= NOTE_STORE_CAP;
}

export function noteBankPrimary(bank, step, row) {
  let best = -1;
  for (let i = noteBankLowerBound(bank, step); i < bank.count && bank.notes[i].step === step; i++) {
    const note = bank.notes[i];
    if (note.row !== row || !note.channel) continue;
    if (best < 0 || note.channel < bank.notes[best].channel) best = i;
  }
  return best < 0 ? null : noteFromStored(bank.notes[best]);
}

export function noteBankIsPrimary(bank, item) {
  const primary = noteBankPrimary(bank, item.step, item.row);
  return !!primary && primary.channel === item.channel;
}

export function noteBankExtraCount(bank) {
  let extras = 0;
  for (let i = 0; i < bank.count; i++) if (!noteBankIsPrimary(bank, bank.notes[i])) extras++;
  return extras;
}

export function noteBankExtras(bank) {
  return bank.notes.filter((item) => !noteBankIsPrimary(bank, item)).map((item) => ({ ...item }));
}

export function noteBankStepNotes(bank, step) {
  const out = [];
  for (let i = noteBankLowerBound(bank, step); i < bank.count && bank.notes[i].step === step; i++) {
    out.push({ ...bank.notes[i] });
  }
  return out;
}

export function noteBankRowVoices(bank, step, row) {
  return noteBankStepNotes(bank, step).filter((item) => item.row === row && item.channel);
}

function writeDisplay(bank, step, row, focus, value) {
  const current = noteBankCell(bank, step, row, focus);
  if (!value.channel) {
    if (current.channel) noteBankEraseVoice(bank, step, row, current.channel);
    return;
  }
  if (current.channel && current.channel !== value.channel) noteBankEraseVoice(bank, step, row, current.channel);
  noteBankPut(bank, step, row, value);
}

function makeCell(bank, step, row, getFocus) {
  const cell = {};
  for (const key of FIELDS) {
    Object.defineProperty(cell, key, {
      enumerable: true,
      get() { return noteBankCell(bank, step, row, getFocus())[key]; },
      set(value) {
        const next = noteBankCell(bank, step, row, getFocus());
        next[key] = value;
        writeDisplay(bank, step, row, getFocus(), next);
      },
    });
  }
  return cell;
}

export function createNoteGrid(bank, getFocus, steps = 256, rows = 16) {
  const grid = [];
  grid.bank = bank;
  for (let x = 0; x <= steps; x++) {
    const col = [];
    for (let y = 0; y <= rows; y++) col[y] = makeCell(bank, x, y, getFocus);
    grid[x] = col;
  }
  grid.hasVoice = (step, row, channel) => noteBankHasVoice(bank, step, row, channel);
  grid.occupied = (step, row) => noteBankCellOccupied(bank, step, row);
  grid.voices = (step, row) => noteBankRowVoices(bank, step, row);
  grid.stepNotes = (step) => noteBankStepNotes(bank, step);
  grid.put = (step, row, value) => noteBankPut(bank, step, row, value);
  grid.eraseCell = (step, row) => noteBankEraseCell(bank, step, row);
  grid.eraseVoice = (step, row, channel) => noteBankEraseVoice(bank, step, row, channel);
  grid.eraseChannel = (channel) => noteBankEraseChannel(bank, channel);
  grid.clear = () => noteBankClear(bank);
  grid.full = () => noteBankFull(bank);
  grid.extras = () => noteBankExtras(bank);
  grid.primary = (step, row) => noteBankPrimary(bank, step, row);
  grid.allNotes = () => bank.notes.slice(0, bank.count).map((item) => ({ ...item }));
  return grid;
}

export function loadBankFromCells(bank, cells, extras = [], steps = 256, rows = 16) {
  noteBankClear(bank);
  let occupied = 0;
  for (const cell of cells || []) if (cell && cell.channel) occupied++;
  if (occupied + (extras?.length || 0) > NOTE_STORE_CAP) return false;
  let i = 0;
  for (let x = 1; x <= steps; x++) {
    for (let y = 1; y <= rows; y++) {
      const cell = cells?.[i++];
      if (cell?.channel && !noteBankPut(bank, x, y, cell)) {
        noteBankClear(bank);
        return false;
      }
    }
  }
  for (const extra of extras || []) {
    const value = {
      channel: extra.channel,
      velocity: extra.velocity,
      probability: extra.probability ?? 100,
      condition: extra.condition ?? 1,
      midiPitch: extra.midiPitch <= 127 ? extra.midiPitch : NOTE_STORE_PITCH_NONE,
    };
    if (!noteBankPut(bank, extra.step, extra.row, value)) {
      noteBankClear(bank);
      return false;
    }
  }
  return true;
}

export function primaryCellsFromBank(bank, steps = 256, rows = 16) {
  const cells = [];
  for (let x = 1; x <= steps; x++) {
    for (let y = 1; y <= rows; y++) {
      const note = noteBankPrimary(bank, x, y);
      cells.push(note || { channel: 0, velocity: 0, probability: 100, condition: 1, midiPitch: NOTE_STORE_PITCH_NONE });
    }
  }
  return cells;
}
