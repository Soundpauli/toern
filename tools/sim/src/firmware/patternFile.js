import { DEVICE_BYTES, writeSettings } from "./deviceSettings.js";
/** Encode / decode TŒRN pattern files (N.txt / autosaved.txt) for SD transfer. */

export const BANK_COUNT = 8;
const STEPS = 256;
const ROWS = 16;
const NOTE_BYTES = 4;
const MARKER = [0xff, 0xfe];
const PITCH_HEADER = [0x54, 0x50, 0x49, 0x54, 1, 0x10, 0x00, 0]; // TPIT v1, 4096 entries
const MIDI_NONE = 255;

/**
 * @param {Array<{channel:number,velocity:number,probability:number,condition:number,midiPitch:number}>} cells
 *   Flat list in firmware order: for x=1..256, for y=1..16
 * @param {{ bpm?: number, smpTail?: Uint8Array }} [opts]
 */
function encodeImage(cells, tail, identity) {
  const notes = new Uint8Array(STEPS * ROWS * NOTE_BYTES);
  const pitches = new Uint8Array(STEPS * ROWS);
  pitches.fill(MIDI_NONE);

  for (let i = 0; i < STEPS * ROWS; i++) {
    const n = cells[i];
    const o = i * NOTE_BYTES;
    if (n && n.channel) {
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

  const parts = [notes, new Uint8Array(MARKER), tail, new Uint8Array(PITCH_HEADER), pitches];
  if (identity) parts.push(identity);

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
  return encodeImage(cells, tail, new Uint8Array([84,83,85,66,1,opts.bank ?? 0,0,opts.deletedBanks ?? 0]));
}

/** Current-pattern RAM image: notes + marker + 4-byte BPM + pitch extension. No file, no SMP blob. */
export function encodePatternRam(cells, bpm) {
  const stub = new Uint8Array(4);
  const value = Number.isFinite(bpm) ? bpm : 100;
  new DataView(stub.buffer).setFloat32(0, value, true);
  return encodeImage(cells, stub);
}

/**
 * @param {Uint8Array} bytes
 * @returns {{ cells: Array, bpm: number|null, smpTail: Uint8Array|null }}
 */
function decodeImage(bytes, tailSize, identitySize) {
  const count = STEPS * ROWS;
  const marker = count * NOTE_BYTES;
  const header = marker + MARKER.length + tailSize;
  const pitches = header + PITCH_HEADER.length;
  const end = pitches + count;
  if (bytes.length !== end + identitySize || !MARKER.every((v,i) => bytes[marker+i] === v)
      || !PITCH_HEADER.every((v,i) => bytes[header+i] === v))
    throw new Error("Expected a current firmware pattern image");
  if (identitySize && (![84,83,85,66,1].every((v,i) => bytes[end+i] === v) || bytes[end+5] >= BANK_COUNT))
    throw new Error("Invalid pattern bank identity");
  const smpTail = bytes.slice(marker+2, header);
  const bpm = new DataView(smpTail.buffer,smpTail.byteOffset).getFloat32(0,true);
  const cells = Array.from({length:count}, (_,i) => ({
    channel:bytes[i*4], velocity:bytes[i*4+1], probability:bytes[i*4+2],
    condition:bytes[i*4+3], midiPitch:bytes[pitches+i] <= 127 ? bytes[pitches+i] : MIDI_NONE,
  }));
  return { cells, bpm:Number.isFinite(bpm) && bpm >= 40 && bpm <= 300 ? bpm : 100,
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
