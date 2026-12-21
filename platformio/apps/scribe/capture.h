#pragma once
#include <AudioStream.h>
#include <algorithm>
#include <atomic>

namespace toern_scribe {

struct InputBlock {
    int16_t samples[AUDIO_BLOCK_SAMPLES];
    uint32_t timestamp;
};

class Capture : public AudioStream {
    static constexpr unsigned Slots = 8;
    audio_block_t *inputs_[1]{};
    InputBlock blocks_[Slots]{};
    std::atomic<unsigned> head_{0}, tail_{0};
    bool listening_ = false;

public:
    Capture() : AudioStream(1, inputs_) {}
    // Called with the audio IRQ excluded.
    void listen(bool enabled) {
        listening_ = enabled;
        head_ = 0;
        tail_ = 0;
    }
    bool take(InputBlock &block) {
        const auto tail = tail_.load(std::memory_order_relaxed);
        if (tail == head_.load(std::memory_order_acquire)) return false;
        block = blocks_[tail];
        tail_.store((tail + 1) % Slots, std::memory_order_release);
        return true;
    }
    void update() override {
        auto *input = receiveReadOnly();
        if (!input) return;
        if (listening_) {
            const auto head = head_.load(std::memory_order_relaxed);
            const auto next = (head + 1) % Slots;
            if (next != tail_.load(std::memory_order_acquire)) {
                std::copy_n(input->data, AUDIO_BLOCK_SAMPLES, blocks_[head].samples);
                blocks_[head].timestamp = micros();
                head_.store(next, std::memory_order_release);
            }
        }
        release(input);
    }
};

void drawOption(const char *label, const char *value, int option, int count, bool active);
bool inputAvailable();
int currentVoice();
const void *currentGrid();
void setListening(bool enabled);
bool takeInput(InputBlock &block);
void releaseNotes();
void sustainNotes(const void *grid, int voice, const uint8_t *pitches, unsigned count, uint32_t through, bool overwrite);
bool skipAttack(const void *cell, unsigned row, int voice, uint8_t pitch);
void endStep();
void writeNotes(const void *grid, int voice, const uint8_t *notes, unsigned count, uint32_t onset, bool overwrite);
bool gridEnabled();
bool toggleFromFn();

} // namespace toern_scribe
