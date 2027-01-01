#pragma once
#include <stdint.h>
#include <math.h>

// Speaker phantom bass for the CES-402414-28-L200. That driver is specified
// from about 1 kHz, so low fundamentals are replaced by harmonics in the band
// the cone can play. The dry signal stays in the mix.
class PhantomBassKernel {
public:
  void setEnabled(bool on) {
    if (enabled_ == on) return;
    enabled_ = on;
    reset();
  }
  bool enabled() const { return enabled_; }

  void reset() {
    bass_.clear();
    harmonicHp_.clear();
    harmonicLp_.clear();
  }

  void process(const int16_t *in, int16_t *out, unsigned n) {
    if (!enabled_) {
      if (out != in) {
        for (unsigned i = 0; i < n; ++i) out[i] = in[i];
      }
      return;
    }
    for (unsigned i = 0; i < n; ++i) {
      const float dry = (float)in[i] * (1.0f / 32768.0f);
      const float bass = bass_.process(dry);
      // Even and odd harmonics. A 60 Hz tone is otherwise far below the
      // speaker passband, so the shaper is driven hard enough that the
      // upper partials reach roughly 700 Hz to 2.8 kHz.
      const float driven = bass * 6.0f;
      const float clipped = driven / (1.0f + fabsf(driven));
      const float shaped = clipped * clipped * 2.4f + clipped * clipped * clipped * 1.8f;
      float harm = harmonicLp_.process(harmonicHp_.process(shaped));
      float mixed = dry + harm * 0.85f;
      if (mixed > 0.98f) mixed = 0.98f;
      if (mixed < -0.98f) mixed = -0.98f;
      int32_t sample = (int32_t)lrintf(mixed * 32767.0f);
      if (sample > 32767) sample = 32767;
      if (sample < -32768) sample = -32768;
      out[i] = (int16_t)sample;
    }
  }

  PhantomBassKernel() {
    bass_.lowpass(160.0f, 0.707f);
    harmonicHp_.highpass(700.0f, 0.707f);
    harmonicLp_.lowpass(2800.0f, 0.707f);
  }

private:
  struct Biquad {
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    float z1 = 0, z2 = 0;
    void clear() { z1 = 0; z2 = 0; }
    float process(float x) {
      const float y = b0 * x + z1;
      z1 = b1 * x - a1 * y + z2;
      z2 = b2 * x - a2 * y;
      return y;
    }
    void set(float nb0, float nb1, float nb2, float na0, float na1, float na2) {
      b0 = nb0 / na0;
      b1 = nb1 / na0;
      b2 = nb2 / na0;
      a1 = na1 / na0;
      a2 = na2 / na0;
      clear();
    }
    void lowpass(float hz, float q) {
      const float w = 2.0f * 3.14159265f * hz / 44100.0f;
      const float c = cosf(w);
      const float alpha = sinf(w) / (2.0f * q);
      set((1.0f - c) * 0.5f, 1.0f - c, (1.0f - c) * 0.5f, 1.0f + alpha, -2.0f * c, 1.0f - alpha);
    }
    void highpass(float hz, float q) {
      const float w = 2.0f * 3.14159265f * hz / 44100.0f;
      const float c = cosf(w);
      const float alpha = sinf(w) / (2.0f * q);
      set((1.0f + c) * 0.5f, -(1.0f + c), (1.0f + c) * 0.5f, 1.0f + alpha, -2.0f * c, 1.0f - alpha);
    }
  };

  bool enabled_ = false;
  Biquad bass_, harmonicHp_, harmonicLp_;
};

#if defined(AudioStream_h) || defined(_AUDIOSTREAM_H_)
class AudioEffectPhantomBass : public AudioStream {
public:
  AudioEffectPhantomBass() : AudioStream(1, inputQueue_) { inputQueue_[0] = nullptr; }
  void setEnabled(bool on) { kernel_.setEnabled(on); }
  bool enabled() const { return kernel_.enabled(); }
  void update() override {
    audio_block_t *in = receiveReadOnly(0);
    if (!in) return;
    if (!kernel_.enabled()) {
      transmit(in);
      release(in);
      return;
    }
    audio_block_t *out = allocate();
    if (!out) {
      transmit(in);
      release(in);
      return;
    }
    kernel_.process(in->data, out->data, AUDIO_BLOCK_SAMPLES);
    transmit(out);
    release(out);
    release(in);
  }

private:
  audio_block_t *inputQueue_[1];
  PhantomBassKernel kernel_;
};
#endif
