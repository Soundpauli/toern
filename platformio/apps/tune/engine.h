#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace toern_tune {

enum Scale : uint8_t { Chromatic, Major, Minor, MajorPentatonic, MinorPentatonic, ScaleCount };

inline int pitchClass(int note) {
    return (note % 12 + 12) % 12;
}

inline int targetNote(float midi, int root, Scale scale) {
    constexpr uint16_t masks[] = {0xFFF, 0xAB5, 0x5AD, 0x295, 0x4A9};
    // Until the first guide note, chromatic correction needs no assumed key.
    const uint16_t mask = masks[root < 0 ? Chromatic : scale];
    const int center = int(std::floor(midi));
    int best = center;
    float distance = 12.0f;
    for (int note = center - 3; note <= center + 4; ++note) {
        if (!(mask & (1u << pitchClass(note - root)))) continue;
        const float candidate = std::fabs(midi - note);
        if (candidate < distance) {
            best = note;
            distance = candidate;
        }
    }
    return best;
}

class Engine {
    static constexpr unsigned Ring = 2048;
    static constexpr unsigned Decimation = 4;
    static constexpr unsigned Window = 128;
    static constexpr unsigned MinLag = 11;
    static constexpr unsigned MaxLag = 145;
    static constexpr unsigned AnalysisSize = 512;
    static constexpr unsigned Delay = 1024;
    static constexpr unsigned AnalysisBack = 128;
    static constexpr unsigned AnalyzeEvery = 512;
    static constexpr float VoicedThreshold = .18f;
    static constexpr float TrackingThreshold = .30f;
    static constexpr unsigned HoldFrames = 2;
    static_assert(Window + MaxLag + AnalysisBack < AnalysisSize, "analysis ring fits");
    float divisions_[AnalysisSize]{};
    int16_t samples_[Ring]{};
    float difference_[MaxLag + 1]{};
    unsigned cursor_ = 0, analysisCursor_ = 0, age_ = 0, decimate_ = 0, sinceAnalysis_ = 0;
    float inputDc_ = 0, sum_ = 0;
    float period_ = 200, phase_ = 0, shift_ = 1, targetShift_ = 1, wet_ = 0;
    int detected_ = -1, target_ = -1;
    int lastRoot_ = -2;
    Scale lastScale_ = Chromatic;
    unsigned missedFrames_ = 0;

    float analyzePeriod() {
        // Center the pitch estimate near the delayed output, so that a
        // consonant arriving at the mic doesn't unlock a vowel still in flight.
        const unsigned history = age_ / Decimation - Window - MaxLag;
        const unsigned start = analysisCursor_ - Window - std::min(history, AnalysisBack);
        float energy = 0;
        for (unsigned i = 0; i < Window; ++i) {
            const float x = divisions_[(start + i) & (AnalysisSize - 1)];
            energy += x * x;
        }
        if (energy < Window * 100.0f * 100.0f) return 0;

        float running = 0;
        float trackedPeriod = 0, trackedScore = TrackingThreshold;
        difference_[0] = 1;
        for (unsigned lag = 1; lag <= MaxLag; ++lag) {
            float squared = 0;
            for (unsigned i = 0; i < Window; ++i) {
                const unsigned index = start + i;
                const float delta = divisions_[index & (AnalysisSize - 1)] -
                                    divisions_[(index - lag) & (AnalysisSize - 1)];
                squared += delta * delta;
            }
            running += squared;
            difference_[lag] = running > 0 ? squared * lag / running : 1;
            const unsigned center = lag - 1;
            if (center < MinLag || difference_[center] > difference_[lag] ||
                difference_[center] > difference_[center - 1]) continue;
            const float a = difference_[center - 1], b = difference_[center], c = difference_[lag];
            if (b > TrackingThreshold) continue;
            const float curvature = a - 2 * b + c;
            const float offset = curvature > 0 ? .5f * (a - c) / curvature : 0;
            const float candidate = Decimation * (center + offset);
            if (b <= VoicedThreshold) return candidate;
            if (detected_ >= 0 && b < trackedScore && std::fabs(candidate - period_) < period_ * .16f) {
                trackedPeriod = candidate;
                trackedScore = b;
            }
        }
        return trackedPeriod;
    }

    float read(float delay) const {
        const unsigned whole = unsigned(delay);
        const float part = delay - whole;
        const unsigned index = cursor_ - 1 - whole;
        const float first = samples_[index & (Ring - 1)];
        const float second = samples_[(index - 1) & (Ring - 1)];
        return first + part * (second - first);
    }

public:
    void reset() {
        cursor_ = analysisCursor_ = age_ = decimate_ = sinceAnalysis_ = 0;
        inputDc_ = sum_ = phase_ = wet_ = 0;
        period_ = 200;
        shift_ = targetShift_ = 1;
        detected_ = target_ = -1;
        lastRoot_ = -2;
        lastScale_ = Chromatic;
        missedFrames_ = 0;
        // The indices and age checks prevent reading previous session data.
    }

    int detectedNote() const { return detected_; }
    int correctedNote() const { return target_; }

    void process(int16_t *data, size_t count, float sampleRate, int root, Scale scale,
                 unsigned speed, unsigned amount) {
        const float softness = 100 - speed;
        const float timeMs = 4.0f + .0246f * softness * softness;
        const float smoothing = 1000.0f / (sampleRate * timeMs);
        for (size_t i = 0; i < count; ++i) {
            const float sample = data[i];
            samples_[cursor_++ & (Ring - 1)] = data[i];
            if (age_ < Ring) ++age_;
            inputDc_ += .004f * (sample - inputDc_);
            sum_ += sample - inputDc_;
            if (++decimate_ == Decimation) {
                divisions_[analysisCursor_++ & (AnalysisSize - 1)] = sum_ / Decimation;
                sum_ = 0;
                decimate_ = 0;
            }
            if (++sinceAnalysis_ >= AnalyzeEvery && age_ >= (Window + MaxLag) * Decimation) {
                sinceAnalysis_ = 0;
                const float measured = analyzePeriod();
                if (measured > 0 || (detected_ >= 0 && missedFrames_ < HoldFrames)) {
                    if (measured > 0) {
                        missedFrames_ = 0;
                        phase_ *= measured / period_;
                        period_ = measured;
                    } else {
                        ++missedFrames_;
                    }
                    const float midi = 69 + 12 * std::log2(sampleRate / (440.0f * period_));
                    detected_ = int(std::lround(midi));
                    const int nearest = targetNote(midi, root, scale);
                    if (target_ < 0 || root != lastRoot_ || scale != lastScale_ ||
                        std::fabs(target_ - midi) > std::fabs(nearest - midi) + .20f) {
                        target_ = nearest;
                    }
                    lastRoot_ = root;
                    lastScale_ = scale;
                    targetShift_ = std::exp2((target_ - midi) * amount / 1200.0f);
                } else {
                    detected_ = target_ = -1;
                    targetShift_ = 1;
                }
            }

            // Start the delayed dry signal before the pitch taps are primed.
            if (age_ <= Delay + MaxLag * Decimation) {
                data[i] = age_ > Delay ? int16_t(read(Delay)) : 0;
                continue;
            }
            shift_ += smoothing * (targetShift_ - shift_);
            const bool voiced = detected_ >= 0 && amount > 0;
            // A bounded transition reaches wet-only instead of perpetually
            // mixing in dry audio. Leave the delayed dry path for unvoiced sounds.
            wet_ = voiced ? std::min(1.0f, wet_ + .012f) : std::max(0.0f, wet_ - .008f);
            phase_ += 1 - shift_;
            if (phase_ < 0) phase_ += period_;
            if (phase_ >= period_) phase_ -= period_;
            const float mix = phase_ / period_;
            const float fade = mix * mix * (3 - 2 * mix);
            // Both taps are a measured pitch period apart for coherent joins.
            const float dry = read(Delay);
            const float first = read(Delay + phase_);
            const float second = read(Delay + phase_ - period_);
            const float tuned = first + fade * (second - first);
            const float out = wet_ == 1.0f ? tuned : dry + wet_ * (tuned - dry);
            data[i] = int16_t(std::max(-32768.0f, std::min(32767.0f, out)));
        }
    }
};

} // namespace toern_tune
