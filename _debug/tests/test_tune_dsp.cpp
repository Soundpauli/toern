#include "../../platformio/apps/tune/engine.h"
#include <cassert>
#include <cstdio>
#include <random>
#include <vector>

using namespace toern_tune;

namespace {
constexpr int rate = 44100;
constexpr float tau = 6.28318530718f;
float frequency(float midi) {
    return 440.0f * std::exp2((midi - 69) / 12);
}

void process(Engine &engine, std::vector<int16_t> &audio, int root, Scale scale, unsigned amount) {
    for (size_t i = 0; i < audio.size(); i += 128) {
        engine.process(audio.data() + i, std::min<size_t>(128, audio.size() - i),
                       rate, root, scale, 100, amount);
    }
}

float renderedPitch(float midi, int root, Scale scale, unsigned amount, int expectedNote) {
    Engine engine;
    std::vector<int16_t> audio(rate);
    for (int i = 0; i < rate; ++i) {
        const float phase = tau * frequency(midi) * i / rate;
        audio[i] = int16_t(11000 * std::sin(phase) + 2600 * std::sin(2 * phase) + 700 * std::sin(3 * phase));
    }
    process(engine, audio, root, scale, amount);
    assert(engine.detectedNote() == std::lround(midi));
    assert(engine.correctedNote() == expectedNote);
    int crossings = 0;
    float first = 0, last = 0;
    for (int i = rate / 2; i < rate; ++i) {
        if (audio[i - 1] <= 0 && audio[i] > 0) {
            last = i - 1 + float(-audio[i - 1]) / (audio[i] - audio[i - 1]);
            if (crossings++ == 0) first = last;
        }
    }
    assert(crossings > 10);
    return (crossings - 1) * rate / (last - first);
}
}

int main() {
    assert(pitchClass(-1) == 11);
    assert(targetNote(63.1f, 0, Major) == 64);
    assert(targetNote(63.1f, 0, Minor) == 63);
    assert(targetNote(63.1f, 3, Major) == 63);
    assert(targetNote(63.1f, -1, Major) == 63);
    assert(std::fabs(renderedPitch(63.1f, 0, Major, 100, 64) - frequency(64)) < 1.f);
    assert(std::fabs(renderedPitch(63.1f, 3, Major, 100, 63) - frequency(63)) < 1.f);
    assert(std::fabs(renderedPitch(62.8f, 0, Major, 100, 62) - frequency(62)) < 1.f);
    assert(std::fabs(renderedPitch(63.1f, 0, Major, 50, 64) - frequency(63.55f)) < 1.f);
    assert(std::fabs(renderedPitch(63.1f, 0, Major, 0, 64) - frequency(63.1f)) < 1.f);
    assert(std::fabs(renderedPitch(41.8f, 0, Major, 100, 41) - frequency(41)) < 1.f);

    Engine engine;
    std::minstd_rand source(17);
    std::vector<int16_t> noise(rate / 4);
    for (auto &sample : noise) sample = int16_t(int(source() % 6000) - 3000);
    auto output = noise;
    process(engine, output, 0, Minor, 100);
    assert(engine.detectedNote() == -1);
    assert(std::all_of(output.begin(), output.begin() + 1024, [](auto s) { return s == 0; }));
    assert(std::equal(output.begin() + 1024, output.end(), noise.begin()));
    engine.reset();
    std::fill(output.begin(), output.end(), 0);
    process(engine, output, 0, Minor, 100);
    assert(std::all_of(output.begin(), output.end(), [](auto s) { return s == 0; }));
    std::puts("TUNE: key changes, up/down correction, low voice, amount, dry delay, and unvoiced bypass passed");
}
