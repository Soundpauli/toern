#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace toern_scribe {

struct Notes {
    uint8_t pitch[3]{};
    unsigned count = 0;
    bool operator==(const Notes &other) const {
        return count == other.count && std::equal(pitch, pitch + count, other.pitch);
    }
};

// A windowed spectrum supplies independent fundamentals when chord capture
// is requested. Harmonic peaks belonging to a lower note are rejected.
class ChordDetector {
    static constexpr unsigned Window = 1024;
    static constexpr unsigned Size = 2048;
    static constexpr unsigned Decimation = 4;
    static constexpr unsigned Hop = 256;
    static constexpr float Tau = 6.28318530718f;
    float frame_[Window]{}, real_[Size]{}, imaginary_[Size]{};
    unsigned position_ = 0, filled_ = 0, hop_ = 0, phase_ = 0;
    float sum_ = 0;

    void fft() {
        for (unsigned i = 1, reversed = 0; i < Size; ++i) {
            unsigned bit = Size >> 1;
            for (; reversed & bit; bit >>= 1) reversed ^= bit;
            reversed ^= bit;
            if (i < reversed) std::swap(real_[i], real_[reversed]);
        }
        for (unsigned width = 2; width <= Size; width *= 2) {
            const unsigned half = width / 2;
            const float dx = std::cos(-Tau / width), dy = std::sin(-Tau / width);
            for (unsigned start = 0; start < Size; start += width) {
                float x = 1, y = 0;
                for (unsigned offset = 0; offset < half; ++offset) {
                    const unsigned a = start + offset, b = a + half;
                    const float u = real_[b] * x - imaginary_[b] * y;
                    const float v = real_[b] * y + imaginary_[b] * x;
                    real_[b] = real_[a] - u; imaginary_[b] = imaginary_[a] - v;
                    real_[a] += u; imaginary_[a] += v;
                    const float next = x * dx - y * dy;
                    y = x * dy + y * dx; x = next;
                }
            }
        }
    }

    Notes analyze(float sampleRate) {
        float mean = 0;
        for (float sample : frame_) mean += sample;
        mean /= Window;
        const float dx = std::cos(Tau / Window), dy = std::sin(Tau / Window);
        float x = 1, y = 0;
        for (unsigned i = 0; i < Window; ++i) {
            real_[i] = (frame_[(position_ + i) % Window] - mean) * .5f * (1 - x);
            const float next = x * dx - y * dy;
            y = x * dy + y * dx; x = next;
        }
        std::fill(real_ + Window, real_ + Size, 0);
        std::fill(imaginary_, imaginary_ + Size, 0);
        fft();

        const float binHz = sampleRate / (Decimation * Size);
        const unsigned low = std::max(2u, unsigned(76 / binHz));
        const unsigned high = std::min(Size / 2 - 2, unsigned(1450 / binHz));
        float peak = 0, energy = 0;
        for (unsigned k = low - 1; k <= high + 1; ++k) {
            float power = real_[k] * real_[k] + imaginary_[k] * imaginary_[k];
            real_[k] = power;
            peak = std::max(peak, power);
            energy += power;
        }
        if (peak < 1.e8f || peak < energy * .065f) return {};

        struct Candidate { float hz, power; uint8_t midi; };
        Candidate fundamentals[12]{};
        unsigned count = 0;
        for (unsigned k = low; k <= high && count < 12; ++k) {
            const float b = real_[k];
            if (b < peak * .025f || b <= real_[k - 1] || b < real_[k + 1]) continue;
            const float left = std::log(std::max(1.0f, real_[k - 1]));
            const float center = std::log(b);
            const float right = std::log(std::max(1.0f, real_[k + 1]));
            const float curve = left - 2 * center + right;
            const float offset = curve < 0 ? .5f * (left - right) / curve : 0;
            const float hz = (k + offset) * binHz;
            const float midi = 69 + 12 * std::log2(hz / 440);
            const int note = int(std::lround(midi));
            if (note < 39 || note > 102 || std::fabs(midi - note) > .40f) continue;
            bool harmonic = false;
            for (unsigned i = 0; i < count; ++i) {
                const float ratio = hz / fundamentals[i].hz;
                const int multiple = int(std::lround(ratio));
                if (multiple >= 2 && std::fabs(ratio - multiple) < multiple * .016f) {
                    harmonic = true;
                    break;
                }
            }
            if (!harmonic) fundamentals[count++] = {hz, b, uint8_t(note)};
        }
        std::sort(fundamentals, fundamentals + count, [](const Candidate &a, const Candidate &b) {
            return a.power > b.power;
        });
        Notes result;
        for (unsigned i = 0; i < count && result.count < 3; ++i) {
            if (fundamentals[i].power < fundamentals[0].power * .06f) break;
            result.pitch[result.count++] = fundamentals[i].midi;
        }
        if (result.count >= 2 && result.pitch[0] > result.pitch[1])
            std::swap(result.pitch[0], result.pitch[1]);
        if (result.count == 3 && result.pitch[1] > result.pitch[2]) {
            std::swap(result.pitch[1], result.pitch[2]);
            if (result.pitch[0] > result.pitch[1])
                std::swap(result.pitch[0], result.pitch[1]);
        }
        return result;
    }

public:
    void reset() { position_ = filled_ = hop_ = phase_ = 0; sum_ = 0; }
    bool process(const int16_t *samples, size_t count, float sampleRate, Notes &notes) {
        bool ready = false;
        for (size_t i = 0; i < count; ++i) {
            sum_ += samples[i];
            if (++phase_ < Decimation) continue;
            frame_[position_++ % Window] = sum_ / Decimation;
            phase_ = 0;
            sum_ = 0;
            if (filled_ < Window) ++filled_;
            if (++hop_ < Hop || filled_ < Window) continue;
            hop_ = 0;
            notes = analyze(sampleRate);
            ready = true;
        }
        return ready;
    }
};
}
