#pragma once
#include <AudioStream.h>
#include "engine.h"

namespace toern_tune {

struct Status {
    int root, detected, target;
};

class Monitor : public AudioStream {
    audio_block_t *inputs_[1]{};
    Engine &engine_;
    volatile bool active_ = false;
    volatile int root_ = -1;
    volatile Scale scale_ = Minor;
    volatile unsigned speed_ = 65, amount_ = 100;

public:
    explicit Monitor(Engine &engine) : AudioStream(1, inputs_), engine_(engine) {}
    bool active() const { return active_; }
    void setActive(bool active) {
        engine_.reset();
        active_ = active;
    }
    void setRoot(int note) { root_ = note < 0 ? -1 : pitchClass(note); }
    void configure(Scale scale, unsigned speed, unsigned amount) {
        scale_ = scale;
        speed_ = speed;
        amount_ = amount;
    }
    Status status() const { return {root_, engine_.detectedNote(), engine_.correctedNote()}; }

    void update() override {
        audio_block_t *block = active_ ? receiveWritable() : receiveReadOnly();
        if (!block) return;
        if (active_) engine_.process(block->data, AUDIO_BLOCK_SAMPLES, AUDIO_SAMPLE_RATE_EXACT,
                                    root_, scale_, speed_, amount_);
        transmit(block);
        release(block);
    }
};

// Firmware bridge for the shared codec monitor and sequencer callback.
void selectGuide(int voice);
int guideVoice();
void setGuideNote(int midi);
bool setMonitor(bool enabled);
void configure(Scale scale, unsigned speed, unsigned amount);
Status status();

} // namespace toern_tune
