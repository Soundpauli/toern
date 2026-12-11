#pragma once
#include "src/play_sd_wav_preview.h"

// Transport bookkeeping around the existing AudioPlaySdWav-derived engine.
// Audio decoding/SD reads remain in that engine's audio interrupt.
class AudioPlayBackingTrack : public AudioPlaySdWavPreview {
public:
  bool open(const char *path);
  void stop();
  void pause(bool value);
  bool paused() const { return paused_; }
  bool loaded() const { return loaded_; }
  bool ended() { return loaded_ && finished(); }
  uint32_t positionMillis() { return loaded_ ? transportPositionMillis() : 0; }
  uint32_t lengthMillis() { return loaded_ ? transportLengthMillis() : 0; }
  void service();
  const char *error() const { return error_; }
private:
  bool loaded_ = false, paused_ = true;
  const char *error_ = nullptr;
};
