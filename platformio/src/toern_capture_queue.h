#pragma once
#include <stdint.h>
#include <string.h>

// Standard recording uses the Teensy queue unchanged. During ON1 the audio
// callback owns a preallocated mono slot. No backlog to drain on the loop edge.
class ToernCaptureQueue final : public AudioRecordQueue {
public:
  // Call with the audio update interrupt masked.
  void captureInto(int16_t *slot, size_t frames) {
    used = 0;
    capacity = frames;
    destination = slot;
  }
  size_t captured() const { return used; }
  size_t finishCapture() {
    destination = nullptr;
    return used;
  }
  void update() override {
    auto *dst = destination;
    if (!dst) { AudioRecordQueue::update(); return; }
    audio_block_t *block = receiveReadOnly();
    if (!block) return;
    const size_t offset = used;
    const size_t room = capacity - offset;
    const size_t n = room < AUDIO_BLOCK_SAMPLES ? room : AUDIO_BLOCK_SAMPLES;
    if (n) {
      memcpy(dst + offset, block->data, n * sizeof(int16_t));
      used = offset + n;
    }
    release(block);
  }
private:
  int16_t *volatile destination = nullptr;
  volatile size_t used = 0;
  size_t capacity = 0;
};
