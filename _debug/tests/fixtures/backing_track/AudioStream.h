#pragma once
#include "Arduino.h"
#include <vector>
#define AUDIO_BLOCK_SAMPLES 128
#define AUDIO_SAMPLE_RATE_EXACT 44100.0
struct audio_block_t { int16_t data[128] = {}; };
class AudioStream {
public:
 AudioStream(int,void*) {}
 virtual void update() = 0;
 inline static std::vector<int16_t> output[2];
 audio_block_t *allocate() { return new audio_block_t; }
 void release(audio_block_t *b) { delete b; }
 void transmit(audio_block_t *b,int channel) { output[channel].insert(output[channel].end(),b->data,b->data+128); }
};
