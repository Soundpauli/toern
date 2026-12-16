// Device in platformio/toern.ino uses packed 3-byte Sample records and
// four-byte alignment for float and unsigned int on the Teensy.
import { emptyFilt, SOUND_CH } from "./const.js";
export const DEVICE_BYTES = 4292;
const paths = 12 + 9 * 3;
const params = (paths + 9 * 128 + 3) & ~3;
const filters = params + 16 * 15 * 4;
const synth = filters + 16 * 15 * 4;
const mutes = synth + 16 * 11 * 4;
const volumes = mutes + 16 * 4;
const globalMutes = volumes + 16 * 4;
const pageMutes = globalMutes + 16;
const song = pageMutes + 16 * 16 + 9;
const paramKeys = ["dlay", "att", null, "dec", "sus", "rel"];
const filterKeys = [null, "h", "l", "r", "b", "detune", "oct", "res"];
const synthKeys = ["inst", "cut", "res", "flt", "cent", "semi", null, "lfoR", "lfoD", "span", "arp"];

export function readSettings(bytes) {
  const view = new DataView(bytes.buffer, bytes.byteOffset, DEVICE_BYTES);
  const uint = offset => view.getUint32(offset, true);
  const float = offset => view.getFloat32(offset, true);
  const filt = Array.from({length:16}, (_,ch) => emptyFilt(ch));
  const chVol = [], mute = [], samplePaths = [];
  for (const ch of SOUND_CH) {
    const f = filt[ch];
    const read = (keys, offset) => keys.forEach((key,i) => { if (key) f[key] = float(offset + i*4); });
    read(paramKeys, params + ch*60);
    read(filterKeys, filters + ch*60);
    if (ch > 8) {
      read(synthKeys, synth + ch*44);
      f.wave = float(filters + (ch+1)*60);
    } else {
      const gain = float(params + ch*60 + 56) - 1048576;
      const trig = float(params + ch*60 + 52) - 2097152;
      f.voiceGain = Number.isInteger(gain) && gain >= 0 && gain <= 32 ? gain : 16;
      f.trig = trig === 0 ? 0 : 1;
      const field = bytes.subarray(paths + ch*128, paths + (ch+1)*128);
      const end = field.indexOf(0);
      samplePaths[ch] = new TextDecoder().decode(end < 0 ? field : field.subarray(0,end));
    }
    chVol[ch] = Math.min(16,uint(volumes + ch*4));
    mute[ch] = !!bytes[globalMutes+ch];
  }
  return { filt, chVol, mute, samplePaths, patternFile:uint(4), packSlot:uint(8),
    song:Array.from(bytes.subarray(song,song+64)) };
}

export function writeSettings(state = {}) {
  const bytes = new Uint8Array(DEVICE_BYTES);
  const view = new DataView(bytes.buffer);
  const uint = (offset,v) => view.setUint32(offset,v,true);
  const float = (offset,v) => view.setFloat32(offset,v,true);
  float(0,state.bpm ?? 100);
  uint(4,state.patternFile ?? 1);
  uint(8,state.packSlot ?? 1);
  for (const ch of SOUND_CH) {
    const f = state.filt?.[ch] ?? emptyFilt(ch);
    const write = (keys,offset) => keys.forEach((key,i) => { if (key) float(offset+i*4,f[key]); });
    write(paramKeys,params+ch*60);
    write(filterKeys,filters+ch*60);
    if (ch > 8) {
      write(synthKeys,synth+ch*44);
      float(filters+(ch+1)*60,f.wave);
    } else {
      float(params+ch*60+56,1048576+f.voiceGain);
      float(params+ch*60+52,2097152+f.trig);
      bytes.set(new TextEncoder().encode(state.samplePaths?.[ch] || "").subarray(0,127),paths+ch*128);
    }
    uint(volumes+ch*4,state.chVol?.[ch] ?? 16);
    bytes[globalMutes+ch] = Number(!!state.mute?.[ch]);
    uint(mutes+ch*4,bytes[globalMutes+ch]);
  }
  bytes.set((state.song || []).slice(0,64),song);
  return bytes;
}
