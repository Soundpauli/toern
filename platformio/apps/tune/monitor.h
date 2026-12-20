#pragma once
#include <AudioStream.h>
#include "engine.h"

namespace toern_tune {

enum class InputSource : uint8_t { Mic, Line };

struct Status {
    int detected, target;
};

class Monitor : public AudioStream {
    audio_block_t *inputs_[1]{};
    Engine &engine_;
    volatile bool active_ = false;
    volatile int guideNote_ = -1;
    volatile int octaves_ = 0;
    volatile unsigned speed_ = 100, amount_ = 100;

    int targetNote() const { return octaveTarget(guideNote_, octaves_); }

public:
    explicit Monitor(Engine &engine) : AudioStream(1, inputs_), engine_(engine) {}
    bool active() const { return active_; }
    void setActive(bool active) {
        engine_.reset();
        active_ = active;
    }
    void setGuideNote(int note) { guideNote_ = note; }
    void configure(int octaves, unsigned speed, unsigned amount) {
        octaves_ = octaves;
        speed_ = speed;
        amount_ = amount;
    }
    Status status() const { return {engine_.detectedNote(), targetNote()}; }

    void update() override {
        audio_block_t *block = active_ ? receiveWritable() : receiveReadOnly();
        if (!block) return;
        if (active_) engine_.process(block->data, AUDIO_BLOCK_SAMPLES, AUDIO_SAMPLE_RATE_EXACT,
                                    targetNote(), speed_, amount_);
        transmit(block);
        release(block);
    }
};

// Firmware bridge for the shared codec monitor and sequencer callback.
void selectGuide(int voice);
int gridVoice();
int guideVoice();
void setGuideNote(int midi);
bool monitorEnabled();
bool setMonitor(bool enabled, InputSource source);
void stopSession();
void configure(int octaves, unsigned speed, unsigned amount);
Status status();

} // namespace toern_tune
