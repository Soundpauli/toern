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

void process(Engine &engine, std::vector<int16_t> &audio, int guide, unsigned amount) {
    for (size_t i = 0; i < audio.size(); i += 128) {
        engine.process(audio.data() + i, std::min<size_t>(128, audio.size() - i),
                       rate, guide, 100, amount);
    }
}

float renderedPitch(float midi, int guide, unsigned amount) {
    Engine engine;
    std::vector<int16_t> audio(rate);
    for (int i = 0; i < rate; ++i) {
        const float phase = tau * frequency(midi) * i / rate;
        audio[i] = int16_t(11000 * std::sin(phase) + 2600 * std::sin(2 * phase) + 700 * std::sin(3 * phase));
    }
    process(engine, audio, guide, amount);
    assert(engine.detectedNote() == std::lround(midi));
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

double spectralPower(const std::vector<int16_t> &samples, float hz, int start = rate / 2, int end = rate) {
    double real = 0, imaginary = 0;
    for (int i = start; i < end; ++i) {
        const double phase = tau * hz * i / rate;
        real += samples[i] * std::cos(phase);
        imaginary += samples[i] * std::sin(phase);
    }
    return real * real + imaginary * imaginary;
}

void checkGuideChanges() {
    Engine engine;
    std::vector<int16_t> audio(rate);
    for (int i = 0; i < rate; ++i)
        audio[i] = int16_t(10000 * std::sin(tau * frequency(63.1f) * i / rate));
    for (size_t i = 0; i < audio.size(); i += 128) {
        const int guide = i < rate / 2 ? 60 : 72;
        engine.process(audio.data() + i, std::min<size_t>(128, audio.size() - i),
                       rate, guide, 100, 100);
    }
    // The sung pitch never changes while the guide jumps a full octave.
    assert(spectralPower(audio, frequency(60), rate / 4, rate / 2) >
           100 * spectralPower(audio, frequency(72), rate / 4, rate / 2));
    assert(spectralPower(audio, frequency(72), rate * 3 / 4) >
           100 * spectralPower(audio, frequency(60), rate * 3 / 4));
}

void checkWetOutput() {
    Engine engine;
    std::vector<int16_t> audio(rate);
    for (int i = 0; i < rate; ++i) {
        const float phase = tau * frequency(63.1f) * i / rate;
        audio[i] = int16_t(11000 * std::sin(phase) + 2600 * std::sin(2 * phase));
    }
    process(engine, audio, 69, 100);
    // At full correction a sustained note should contain no audible parallel
    // copy of the input fundamental, even though its harmonics are preserved.
    assert(spectralPower(audio, frequency(63.1f)) < .001 * spectralPower(audio, frequency(69)));
}

void checkBriefTrackingLoss() {
    Engine engine;
    std::minstd_rand source(24);
    std::vector<int16_t> audio(rate / 2);
    for (int i = 0; i < int(audio.size()); ++i) {
        const float phase = tau * frequency(63.1f) * i / rate;
        const bool interruption = i >= rate / 4 && i < rate / 4 + 520;
        audio[i] = interruption ? int16_t(int(source() % 16000) - 8000)
                                : int16_t(10000 * std::sin(phase));
    }
    for (size_t i = 0; i < audio.size(); i += 128) {
        engine.process(audio.data() + i, std::min<size_t>(128, audio.size() - i),
                       rate, 69, 90, 100);
        if (i > rate / 5) assert(engine.detectedNote() == 63);
    }
}
}

int main() {
    assert(octaveTarget(-1, 2) == -1);
    assert(octaveTarget(60, 0) == 60);
    assert(octaveTarget(60, 2) == 84);
    assert(octaveTarget(60, -2) == 36);
    assert(octaveTarget(126, 2) == 126);
    assert(octaveTarget(5, -2) == 5);
    assert(std::fabs(renderedPitch(63.1f, 69, 100) - frequency(69)) < 1.f);
    assert(std::fabs(renderedPitch(63.1f, 57, 100) - frequency(57)) < 1.f);
    assert(std::fabs(renderedPitch(57, octaveTarget(57, 1), 100) - frequency(69)) < 1.f);
    assert(std::fabs(renderedPitch(69, octaveTarget(69, -1), 100) - frequency(57)) < 1.f);
    assert(std::fabs(renderedPitch(63.1f, 69, 50) - frequency(66.05f)) < 1.f);
    assert(std::fabs(renderedPitch(63.1f, 69, 0) - frequency(63.1f)) < 1.f);
    assert(std::fabs(renderedPitch(63.1f, -1, 100) - frequency(63.1f)) < 1.f);
    assert(std::fabs(renderedPitch(41.8f, 55, 100) - frequency(55)) < 1.f);
    checkWetOutput();
    checkGuideChanges();
    checkBriefTrackingLoss();

    Engine engine;
    std::minstd_rand source(17);
    std::vector<int16_t> noise(rate / 4);
    for (auto &sample : noise) sample = int16_t(int(source() % 6000) - 3000);
    auto output = noise;
    process(engine, output, 60, 100);
    assert(engine.detectedNote() == -1);
    assert(std::all_of(output.begin(), output.begin() + 1024, [](auto s) { return s == 0; }));
    assert(std::equal(output.begin() + 1024, output.end(), noise.begin()));
    engine.reset();
    std::fill(output.begin(), output.end(), 0);
    process(engine, output, 60, 100);
    assert(std::all_of(output.begin(), output.end(), [](auto s) { return s == 0; }));
    std::puts("TUNE: exact grid targets, octave shifts, correction amount, wet-only output, dropout hold, and unvoiced bypass passed");
}
