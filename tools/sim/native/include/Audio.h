#pragma once
#include <cstdint>
constexpr int AUDIO_BLOCK_SAMPLES = 128;
struct audio_block_t { int16_t data[AUDIO_BLOCK_SAMPLES]; };
class AudioStream {
    audio_block_t scratch{};
public:
    audio_block_t input{}, outputs[6]{};
    bool hasInput = false;
    AudioStream(int, audio_block_t **) {}
    virtual void update() = 0;
    audio_block_t *receiveReadOnly() { return hasInput ? &input : nullptr; }
    audio_block_t *allocate() { return &scratch; }
    void release(audio_block_t *) {}
    void transmit(audio_block_t *block, unsigned channel) { outputs[channel] = *block; }
};
