import { DEVICE_BYTES, writeSettings } from "./deviceSettings.js";
import { NOTE_STORE_CAP } from "./noteStore.js";
/** Encode / decode TŒRN pattern files (N.txt / autosaved.txt) for SD transfer. */

export const BANK_COUNT = 8;
const STEPS = 256;
const ROWS = 16;
const NOTE_BYTES = 4;
const MARKER = [0xff, 0xfe];
const PITCH_HEADER = [0x54, 0x50, 0x49, 0x54, 1, 0x10, 0x00, 0]; // TPIT v1, 4096 entries
const IDENTITY_HEADER = [84, 83, 85, 66, 1]; // TSUB v1
const EXTRA_HEADER = [0x54, 0x4e, 0x4f, 0x54, 1]; // TNOT v1
const MIDI_NONE = 255;

function extraBytes(extras) {
  if (!extras?.length) return new Uint8Array(0);
  if (extras.length > NOTE_STORE_CAP) throw new Error("Pattern exceeds the 512-note store");
  const out = new Uint8Array(8 + extras.length * 8);
  out.set(EXTRA_HEADER, 0);
  out[6] = extras.length & 0xff;
  out[7] = extras.length >> 8;
  extras.forEach((note, i) => {
    const at = 8 + i * 8;
    out[at] = note.step & 0xff;
    out[at + 1] = note.step >> 8;
    out[at + 2] = note.row;
    out[at + 3] = note.channel;
    out[at + 4] = Math.max(0, Math.min(127, note.velocity | 0));
    out[at + 5] = Math.max(0, Math.min(100, note.probability != null ? note.probability : 100));
    out[at + 6] = note.condition != null ? note.condition : 1;
    out[at + 7] = note.midiPitch <= 127 ? note.midiPitch : MIDI_NONE;
  });
  return out;
}

function readExtras(bytes, at) {
  if (bytes.length === at) return [];
  if (bytes.length < at + 8 || !EXTRA_HEADER.every((v, i) => bytes[at + i] === v))
    throw new Error("Expected a current firmware pattern image");
  const count = bytes[at + 6] | (bytes[at + 7] << 8);
  if (count > NOTE_STORE_CAP || bytes.length !== at + 8 + count * 8)
    throw new Error("Expected a current firmware pattern image");
  const extras = [];
  for (let i = 0; i < count; i++) {
    const rec = at + 8 + i * 8;
    const step = bytes[rec] | (bytes[rec + 1] << 8);
    const row = bytes[rec + 2];
    const channel = bytes[rec + 3];
    if (!channel || step < 1 || step > STEPS || row < 1 || row > ROWS)
      throw new Error("Expected a current firmware pattern image");
    extras.push({
      step, row, channel,
      velocity: bytes[rec + 4],
      probability: bytes[rec + 5],
      condition: bytes[rec + 6],
      midiPitch: bytes[rec + 7] <= 127 ? bytes[rec + 7] : MIDI_NONE,
    });
  }
  return extras;
}

/**
 * @param {Array<{channel:number,velocity:number,probability:number,condition:number,midiPitch:number}>} cells
 *   Flat list in firmware order: for x=1..256, for y=1..16
 * @param {{ bpm?: number, smpTail?: Uint8Array }} [opts]
 */
function encodeImage(cells, tail, identity, extras) {
  const notes = new Uint8Array(STEPS * ROWS * NOTE_BYTES);
  const pitches = new Uint8Array(STEPS * ROWS);
  pitches.fill(MIDI_NONE);
  let occupied = 0;

  for (let i = 0; i < STEPS * ROWS; i++) {
    const n = cells[i];
    const o = i * NOTE_BYTES;
    if (n && n.channel) {
      occupied++;
      notes[o] = n.channel & 0xff;
      notes[o + 1] = Math.max(0, Math.min(127, n.velocity | 0));
      notes[o + 2] = Math.max(0, Math.min(100, n.probability != null ? n.probability : 100));
      notes[o + 3] = n.condition != null ? n.condition : 1;
      pitches[i] = n.midiPitch <= 127 ? n.midiPitch : MIDI_NONE;
    } else {
      notes[o] = 0;
      notes[o + 1] = 0;
      notes[o + 2] = 100;
      notes[o + 3] = 1;
    }
  }
  if (occupied + (extras?.length || 0) > NOTE_STORE_CAP)
    throw new Error("Pattern exceeds the 512-note store");

  const parts = [notes, new Uint8Array(MARKER), tail, new Uint8Array(PITCH_HEADER), pitches];
  if (identity) parts.push(identity);
  const extra = extraBytes(extras);
  if (extra.length) parts.push(extra);

  let total = 0;
  for (const p of parts) total += p.length;
  const out = new Uint8Array(total);
  let off = 0;
  for (const p of parts) {
    out.set(p, off);
    off += p.length;
  }
  return out;
}

export function encodePatternFile(cells, opts = {}) {
  const tail = opts.smpTail ?? writeSettings(opts);
  if (tail.length !== DEVICE_BYTES) throw new Error("Invalid Device settings size");
  return encodeImage(cells, tail, new Uint8Array([84,83,85,66,1,opts.bank ?? 0,0,opts.deletedBanks ?? 0]), opts.extras);
}

/** Current-pattern RAM image: notes + marker + 4-byte BPM + pitch extension. No file, no SMP blob. */
export function encodePatternRam(cells, bpm, extras) {
  const stub = new Uint8Array(4);
  const value = Number.isFinite(bpm) ? bpm : 100;
  new DataView(stub.buffer).setFloat32(0, value, true);
  return encodeImage(cells, stub, null, extras);
}

/**
 * @param {Uint8Array} bytes
 * @returns {{ cells: Array, extras: Array, bpm: number|null, smpTail: Uint8Array|null }}
 */
function decodeImage(bytes, tailSize, identitySize) {
  const count = STEPS * ROWS;
  const marker = count * NOTE_BYTES;
  const header = marker + MARKER.length + tailSize;
  const pitches = header + PITCH_HEADER.length;
  const end = pitches + count;
  const legacy = end + identitySize;
  if (bytes.length < legacy || !MARKER.every((v,i) => bytes[marker+i] === v)
      || !PITCH_HEADER.every((v,i) => bytes[header+i] === v))
    throw new Error("Expected a current firmware pattern image");
  if (identitySize && (![84,83,85,66,1].every((v,i) => bytes[end+i] === v) || bytes[end+5] >= BANK_COUNT))
    throw new Error("Invalid pattern bank identity");
  const extras = readExtras(bytes, legacy);
  const smpTail = bytes.slice(marker+2, header);
  const bpm = new DataView(smpTail.buffer,smpTail.byteOffset).getFloat32(0,true);
  const cells = Array.from({length:count}, (_,i) => ({
    channel:bytes[i*4], velocity:bytes[i*4+1], probability:bytes[i*4+2],
    condition:bytes[i*4+3], midiPitch:bytes[pitches+i] <= 127 ? bytes[pitches+i] : MIDI_NONE,
  }));
  let occupied = 0;
  for (const cell of cells) if (cell.channel) occupied++;
  if (occupied + extras.length > NOTE_STORE_CAP)
    throw new Error("Pattern exceeds the 512-note store");
  return { cells, extras, bpm:Number.isFinite(bpm) && bpm >= 40 && bpm <= 300 ? bpm : 100,
    smpTail, bank:identitySize ? bytes[end+5] : 0 };
}
export function decodePatternFile(bytes) { return decodeImage(bytes, DEVICE_BYTES, 8); }
export function decodePatternRam(bytes) { return decodeImage(bytes, 4, 0); }

/** Build flat cell list from a note[x][y] grid (1-based, x≤256, y≤16). */
export function cellsFromNoteGrid(getNote) {
  const cells = [];
  for (let x = 1; x <= STEPS; x++) {
    for (let y = 1; y <= ROWS; y++) {
      const n = getNote(x, y);
      if (n && n.channel) {
        cells.push({
          channel: n.channel,
          velocity: n.velocity,
          probability: n.probability,
          condition: n.condition,
          midiPitch: n.midiPitch <= 127 ? n.midiPitch : MIDI_NONE,
        });
      } else {
        cells.push({ channel: 0, velocity: 0, probability: 100, condition: 1, midiPitch: MIDI_NONE });
      }
    }
  }
  return cells;
}

export function extrasFromNoteGrid(grid) {
  return grid?.extras ? grid.extras() : [];
}
