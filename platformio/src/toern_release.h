#pragma once
#include <stdint.h>

// The old PCM can be replaced immediately. Only the last output value is
// retained, with a one-block ramp to zero in the audio callback.
inline void renderReleaseBlock(int16_t *out, int16_t from) {
  for (int i = 0; i < AUDIO_BLOCK_SAMPLES; ++i)
    out[i] = int32_t(from) * (AUDIO_BLOCK_SAMPLES - 1 - i) / AUDIO_BLOCK_SAMPLES;
}
