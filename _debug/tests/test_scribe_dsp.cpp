#include "../../platformio/apps/scribe/chords.h"
#include "../../platformio/apps/scribe/clock.h"
#include "../../platformio/apps/scribe/quantize.h"
#include "../../platformio/apps/tune/engine.h"
#include <cassert>
#include <initializer_list>

namespace {
constexpr float SampleRate = 44100;
constexpr float Tau = 6.28318530718f;

float tone(unsigned sample, int midi, unsigned harmonic = 1) {
    const float hz = 440 * std::exp2((midi - 69) / 12.0f);
    return std::sin(Tau * sample * hz * harmonic / SampleRate);
}

toern_scribe::Notes chord(std::initializer_list<int> pitches, bool addHarmonics) {
    toern_scribe::ChordDetector detector;
    toern_scribe::Notes notes;
    int16_t block[128];
    for (unsigned start = 0; start < 16384; start += 128) {
        for (unsigned i = 0; i < 128; ++i) {
            float sample = 0;
            for (int pitch : pitches) {
                sample += 3500 * tone(start + i, pitch);
                if (addHarmonics)
                    sample += 1800 * tone(start + i, pitch, 2) + 600 * tone(start + i, pitch, 3);
            }
            block[i] = int16_t(sample);
        }
        detector.process(block, 128, SampleRate, notes);
    }
    return notes;
}
}

int main() {
    using namespace toern_scribe;
    assert(chord({}, false).count == 0);
    const Notes solo{ {57}, 1 };
    const Notes major{ {60, 64, 67}, 3 };
    const Notes minor{ {55, 58, 62}, 3 };
    assert(chord({57}, true) == solo);
    assert(chord({60, 64, 67}, true) == major);
    assert(chord({55, 58, 62}, false) == minor);

    PitchQuantizer quantizer;
    assert(quantizer.snap(61) == 61);
    quantizer.configure(toern_music_scales::ScaleMajor + 1, 0);
    assert(quantizer.snap(63) == 62 && quantizer.snap(64) == 64);
    const Notes chromaticCluster{{60, 61, 64}, 3};
    const Notes snappedChord{{60, 64}, 2};
    assert(quantizer.snap(chromaticCluster) == snappedChord);
    quantizer.configure(toern_music_scales::ScaleMinor + 1, 0);
    assert(quantizer.snap(63) == 63 && quantizer.snap(64) == 63);
    quantizer.configure(toern_music_scales::ScaleMajor + 1, 2);
    assert(quantizer.snap(61) == 61 && quantizer.snap(60) == 59);
    quantizer.configure(toern_music_scales::ScalePenta + 1, 1);
    assert(quantizer.snap(0) == 1 && quantizer.snap(127) == 126);
    quantizer.configure(0, 1);
    assert(quantizer.snap(127) == 127);

    toern_tune::Engine mono;
    int16_t block[128];
    int pitch = -1;
    for (unsigned start = 0; start < 8192; start += 128) {
        for (unsigned i = 0; i < 128; ++i)
            block[i] = int16_t(6000 * tone(start + i, 69));
        pitch = mono.recognize(block, 128, SampleRate);
    }
    assert(pitch == 69);
    std::fill_n(block, 128, 0);
    for (unsigned i = 0; i < 64; ++i) pitch = mono.recognize(block, 128, SampleRate);
    assert(pitch == -1);

    // Short, connected notes and a short rest between repeated attacks.
    mono.reset();
    for (int key : {60, 62, 64, 65, 67, 69, 71, 72, -1, 72}) {
        unsigned matches = 0;
        for (unsigned start = 0; start < 1792; start += 128) {
            for (unsigned i = 0; i < 128; ++i)
                block[i] = key < 0 ? 0 : int16_t(6000 * tone(start + i, key));
            pitch = mono.recognize(block, 128, SampleRate, true);
            if (start % 256 == 128 && pitch == key) ++matches;
        }
        assert(matches >= 2);
    }

    InputOnset onset;
    int16_t attack[4]{0, 0, 400, 900};
    onset.observe(attack, 4, 102000, 4000);
    assert(onset.take(190000, 42000) == 100000);
    assert(onset.take(190000, 42000) == 148000);

    onset.observe(block, 128, 200000, 2902);
    onset.observe(block, 128, 203000, 2902);
    onset.observe(block, 128, 206000, 2902);
    onset.observe(attack, 4, 210000, 4000);
    // A noise peak 100 ms before a mono detection must not steal its step.
    assert(onset.take(308000, 23000) == 285000);

    RecordClock clock;
    assert(clock.nearest(1000, 1, 100000) == 0);
    clock.push(100000, 63);
    clock.push(200000, 64);
    clock.push(300000, 1);
    assert(clock.nearest(149999, 2, 100000) == 63);
    assert(clock.nearest(150000, 2, 100000) == 64);
    assert(clock.nearest(280000, 2, 100000) == 1);
    assert(clock.nearest(350000, 2, 100000) == 2);
    clock.reset();
    clock.push(UINT32_MAX - 100, 8);
    clock.push(99, 9);
    assert(clock.nearest(UINT32_MAX - 1, 10, 200) == 8);
    assert(clock.nearest(0, 10, 200) == 9);
}
