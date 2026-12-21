#pragma once
#include "chords.h"
#include "../../src/toern_music_scales.h"

namespace toern_scribe {

class PitchQuantizer {
    static constexpr uint16_t Chromatic = 0xfff;
    uint16_t allowed_ = Chromatic;

    bool allowed(unsigned pitch) const { return allowed_ & (1u << (pitch % 12)); }

public:
    void configure(unsigned selection, unsigned root) {
        using namespace toern_music_scales;
        if (selection == 0 || selection > ScaleCount) {
            allowed_ = Chromatic;
            return;
        }
        const auto scale = Scale(selection - 1);
        allowed_ = 0;
        for (unsigned degree = 0; degree < scaleCount(scale); ++degree)
            allowed_ |= 1u << scalePc(root, scale, degree);
    }

    uint8_t snap(uint8_t pitch) const {
        if (allowed(pitch)) return pitch;
        for (int distance = 1; distance < 12; ++distance) {
            const int lower = pitch - distance, upper = pitch + distance;
            if (lower >= 0 && allowed(lower)) return uint8_t(lower);
            if (upper <= 127 && allowed(upper)) return uint8_t(upper);
        }
        return pitch;
    }

    Notes snap(const Notes &input) const {
        Notes result;
        for (unsigned i = 0; i < input.count; ++i) {
            const uint8_t pitch = snap(input.pitch[i]);
            if (std::find(result.pitch, result.pitch + result.count, pitch) == result.pitch + result.count)
                result.pitch[result.count++] = pitch;
        }
        return result;
    }
};

}
