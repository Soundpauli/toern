import { DELAY_DIVISIONS, VOICE_DELAY_SAMPLES } from "./buildData.js";

// Teensy 4 AudioStream units, independent of the browser output sample rate.
const delayCapacityMs = (VOICE_DELAY_SAMPLES - 128) * 1000 / 44100;

export function voiceDelay(slider, bpm) {
  const wholeNoteMs = 240000 / (Number.isFinite(bpm) && bpm > 0 ? bpm : 100);
  let index = Math.ceil(Math.max(0, Math.min(32, slider)) / 2);
  for (;;) {
    const [numerator, denominator, label] = DELAY_DIVISIONS[index];
    const ms = wholeNoteMs * numerator / denominator;
    if (ms <= delayCapacityMs || index === 0) return { seconds: ms / 1000, label };
    index--;
  }
}

export function attackSeconds(slider, sampleDuration) {
  const n = (32 - slider) / 32;
  return sampleDuration == null ? 2 * n : sampleDuration * (32 ** n - 1) / 31;
}

export function volumeGain(level) {
  if (level <= 0) return 0;
  const reg = Math.max(0, 128 - Math.floor(Math.min(100, level) * 1.29 + 0.499));
  return 0.4 * 10 ** (-reg / 40);
}
