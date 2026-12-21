#pragma once
#include <cstddef>
#include <cstdint>

namespace toern_scribe {

// Timestamp clear attacks independently of the slower pitch analysis.
class InputOnset {
    uint32_t at_ = 0;
    unsigned quietBlocks_ = 3;
    bool pending_ = false;

public:
    void reset() { quietBlocks_ = 3; pending_ = false; }
    void observe(const int16_t *samples, size_t count, uint32_t blockEnd, uint32_t duration) {
        for (size_t i = 0; i < count; ++i) {
            if (samples[i] > -220 && samples[i] < 220) continue;
            if (quietBlocks_ >= 3) {
                at_ = blockEnd - (duration * (count - i)) / count;
                pending_ = true;
            }
            quietBlocks_ = 0;
            return;
        }
        if (quietBlocks_ < 3) ++quietBlocks_;
    }
    uint32_t take(uint32_t detection, uint32_t latency) {
        // Background noise can cross the gate well before the played note.
        // Bound the lookback to the active detector's analysis window.
        const bool recent = pending_ && detection - at_ <= 3 * latency;
        pending_ = false;
        return recent ? at_ : detection - latency;
    }
};

class RecordClock {
    static constexpr unsigned Capacity = 8;
    struct Step { uint32_t at; uint16_t number; };
    Step steps_[Capacity]{};
    unsigned head_ = 0, count_ = 0;

public:
    void reset() { head_ = count_ = 0; }
    void push(uint32_t time, uint16_t number) {
        steps_[head_] = {time, number};
        head_ = (head_ + 1) % Capacity;
        if (count_ < Capacity) ++count_;
    }
    // Nearest sequencer boundary. Prediction covers onsets during the latter
    // half of the current step, just like live MIDI quantization.
    uint16_t nearest(uint32_t time, uint16_t upcoming, uint32_t duration) const {
        if (!count_) return 0;
        const auto current = steps_[(head_ + Capacity - 1) % Capacity];
        if (int32_t(time - current.at) >= int32_t(duration / 2)) return upcoming;
        for (unsigned i = 0; i + 1 < count_; ++i) {
            const auto next = steps_[(head_ + Capacity - 1 - i) % Capacity];
            const auto prev = steps_[(head_ + Capacity - 2 - i) % Capacity];
            const uint32_t midpoint = prev.at + (next.at - prev.at) / 2;
            if (int32_t(time - midpoint) >= 0) return next.number;
        }
        return steps_[(head_ + Capacity - count_) % Capacity].number;
    }
};
}
