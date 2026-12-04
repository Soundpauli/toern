#include "play_backing_track.h"

FLASHMEM bool AudioPlayBackingTrack::open(const char *path) {
  stop();
  loaded_ = play(path, true);
  paused_ = !loaded_;
  if (!loaded_) error_ = "SD?";
  return loaded_;
}
FLASHMEM void AudioPlayBackingTrack::stop() {
  AudioPlaySdWavPreview::stop();
  loaded_ = false; paused_ = true; error_ = nullptr;
}
FLASHMEM void AudioPlayBackingTrack::pause(bool value) {
  paused_ = value;
  service();
}
FLASHMEM void AudioPlayBackingTrack::service() {
  if (!loaded_) return;
  if (isStopped() && !finished()) { loaded_ = false; paused_ = true; error_ = "WAV?"; return; }
  // Header parsing is asynchronous. Apply a requested pause once it completes.
  if (transportLengthMillis() && !isStopped() && isPaused() != paused_) togglePlayPause();
}
