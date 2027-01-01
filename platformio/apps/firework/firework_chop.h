// Split a take into one-shots. Each slice starts at the sound and keeps the
// decay until that sound has gone quiet, so playback does not wait or cut off.
#ifndef FIREWORK_CHOP_H
#define FIREWORK_CHOP_H

#include <stdint.h>

struct FireworkSlice {
  uint32_t start;
  uint32_t frames;
};

static int32_t fireworkAbsSample(int16_t sample) {
  const int32_t value = sample;
  return value < 0 ? -value : value;
}

static int32_t fireworkWindowPeak(const int16_t *pcm, uint32_t frames, uint32_t at, uint32_t window) {
  int32_t peak = 0;
  const uint32_t end = at + window < frames ? at + window : frames;
  for (uint32_t i = at; i < end; ++i) {
    const int32_t level = fireworkAbsSample(pcm[i]);
    if (level > peak) peak = level;
  }
  return peak;
}

static int fireworkChopSilence(const int16_t *pcm, uint32_t frames, FireworkSlice *out, int maxOut) {
  if (!pcm || !out || maxOut < 1 || frames < 128) return 0;

  int32_t peak = 1;
  for (uint32_t i = 0; i < frames; ++i) {
    const int32_t level = fireworkAbsSample(pcm[i]);
    if (level > peak) peak = level;
  }
  if (peak < 500) return 0;

  int32_t onset = peak / 14;
  if (onset < 500) onset = 500;
  const int32_t noiseGate = onset / 2;

  const uint32_t window = 128;
  const uint32_t minFrames = 882;     // 20 ms
  const uint32_t minSilence = 5292;   // 120 ms of quiet ends the slice
  const uint32_t preroll = 88;        // 2 ms, keeps the attack
  const uint32_t release = 2646;      // 60 ms after the decay falls quiet

  int32_t noise = 0;
  int count = 0;
  uint32_t at = 0;
  while (at + window <= frames && count < maxOut) {
    while (at + window <= frames) {
      const int32_t level = fireworkWindowPeak(pcm, frames, at, window);
      if (level >= onset) break;
      if (level < noiseGate && level > noise) noise = level;
      at += window;
    }
    if (at + window > frames) break;

    const uint32_t onsetAt = at;
    int32_t slicePeak = fireworkWindowPeak(pcm, frames, at, window);
    uint32_t lastSound = at;
    uint32_t silence = 0;
    at += window;
    while (at < frames) {
      const int32_t level = fireworkWindowPeak(pcm, frames, at, window);
      if (level > slicePeak) slicePeak = level;
      int32_t hold = slicePeak / 40;
      const int32_t noiseHold = noise + noise / 2;
      if (hold < noiseHold) hold = noiseHold;
      if (hold < 160) hold = 160;
      if (level >= hold) {
        lastSound = at;
        silence = 0;
      } else {
        silence += window;
        if (silence >= minSilence) break;
      }
      at += window;
    }

    uint32_t start = onsetAt > preroll ? onsetAt - preroll : 0;
    uint32_t end = lastSound + window + release;
    if (silence >= minSilence && end > at) end = at;
    if (end > frames) end = frames;
    if (end > start && end - start >= minFrames) {
      out[count].start = start;
      out[count].frames = end - start;
      ++count;
    }
    if (silence < minSilence) break;
  }
  return count;
}

#endif
