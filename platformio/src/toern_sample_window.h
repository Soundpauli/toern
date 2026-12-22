#pragma once
#include <stdint.h>

namespace toern_sample {
struct Window { uint32_t first, end; };

// Half-open PCM frame window. 0/100 (and legacy end=0) includes EVERY frame,
// including odd frame counts and quiet tails. Never hide an end trim in here.
inline Window window(uint32_t frames, unsigned startPercent, unsigned endPercent) {
  if (!frames) return {0, 0};
  if (startPercent > 99) startPercent = 99;
  if (!endPercent || endPercent > 100) endPercent = 100;
  if (endPercent <= startPercent) endPercent = startPercent + 1;
  const uint32_t first = (uint64_t(frames)*startPercent)/100;
  uint32_t end = (uint64_t(frames)*endPercent)/100;
  if (end <= first) end = first + 1;
  return {first, end};
}

// Coordinates are in playback order. Mirror the original boundaries after
// reversing so an odd-length selection keeps exactly the same samples.
inline Window selection(uint32_t frames, unsigned start, unsigned end,
                        bool reversed, uint32_t capacity) {
  if (start > 99) start = 99;
  if (!end || end > 100) end = 100;
  if (end <= start) end = start + 1;
  Window w;
  if (reversed) {
    const auto forward = window(frames, 100 - end, 100 - start);
    w = {frames - forward.end, frames - forward.first};
  } else w = window(frames, start, end);
  if (w.end - w.first > capacity) w.end = w.first + capacity;
  return w;
}

inline uint32_t columnEnd(uint32_t frames, unsigned x, unsigned width) {
  const uint32_t first = uint64_t(frames) * x / width;
  const uint32_t end = uint64_t(frames) * (x + 1) / width;
  return end == first && first < frames ? first + 1 : end;
}

// Every frame belongs to a column, including transients between column centers.
inline void columnPeaks(const int16_t *pcm, uint32_t frames, float *out, unsigned width) {
  for (unsigned x = 0; x < width; ++x) {
    uint32_t first = uint64_t(frames) * x / width;
    const uint32_t end = columnEnd(frames, x, width);
    int peak = 0;
    for (uint32_t i = first; i < end; ++i) {
      int v = pcm[i];
      if (v < 0) v = -v;
      if (v > peak) peak = v;
    }
    out[x] = peak / 32768.0f;
  }
}
}
