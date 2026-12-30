#pragma once
#include <stdint.h>
#include <stddef.h>
#include <algorithm>
#include <cmath>
#include "src/toern_wsola.h"

namespace looper {
constexpr int Tracks = 4, Page = 1024, Pages = 2304;
constexpr unsigned LaneDots = 16;
constexpr unsigned MaxFrames = Pages * Page;
enum class Action { None, Record, Undo, Toggle };
struct Clip {
    uint16_t pages[Pages]{};
    unsigned allocated = 0, frames = 0, steps = 0;
    uint32_t fileId = 0;
    unsigned startStep = 0, startFrame = 0;
    int shiftOffset = 0;
    unsigned sourceFrame(unsigned frame) const {
        frame += startFrame;
        return frame < frames ? frame : frame - frames;
    }
};
struct Track {
    int current = -1, previous = -1;
    bool undoable = false, muted = false, grid = false, sounding = false;
    bool stretch = true;
    int pitch = 0, level = 100;
    float position = 0, rate = 1, durationRate = 1;
    uint32_t origin = 0, revision = 0;
    Action pending = Action::None;
    ToernWsola dsp;

    void setMix(int newLevel, int semitones) {
        level = newLevel;
        if (pitch != semitones) {
            pitch = semitones;
            rate = powf(2.f, semitones / 12.f);
            dsp.reset();
        }
        ++revision;
    }
};
struct Engine {
    int16_t (*pcm)[Page];
    bool used[Pages]{}, occupied[Tracks * 2 + 1]{};
    Clip clips[Tracks * 2 + 1]{};
    Track tracks[Tracks]{};
    uint32_t tick = 0, end = 0;
    int work = -1, owner = -1;
    static constexpr unsigned CountInSteps = 4 * 4;
    unsigned length = 32, quantum = 16, stepInBar = 1;
    bool countIn = true;
    uint32_t beginAt = 0;
    bool muteAtEnd = false, openLength = false, freeLength = false;
    float captureBpm = 120;
    bool running = false, recording = false, overflow = false, noInput = false;
    explicit Engine(int16_t (*memory)[Page]) : pcm(memory) {}
    int reserve(unsigned frames) {
        if (!frames || frames > MaxFrames)
            return -1;
        int id = 0;
        while (id < Tracks * 2 + 1 && occupied[id])
            ++id;
        if (id == Tracks * 2 + 1)
            return -1;
        auto &c = clips[id];
        c.allocated = c.frames = c.steps = c.fileId = c.startStep = c.startFrame = 0;
        c.shiftOffset = 0;
        unsigned wanted = (frames + Page - 1) / Page;
        for (int p = 0; p < Pages && c.allocated < wanted; ++p)
            if (!used[p]) {
                used[p] = true;
                c.pages[c.allocated++] = p;
            }
        if (c.allocated < wanted) {
            release(id);
            return -1;
        }
        occupied[id] = true;
        return id;
    }
    void release(int id) {
        if (id < 0)
            return;
        auto &c = clips[id];
        while (c.allocated)
            used[c.pages[--c.allocated]] = false;
        occupied[id] = false;
    }
    int16_t &sample(int id, unsigned index) { return pcm[clips[id].pages[index / Page]][index % Page]; }
    void copyTake(int id, unsigned offset, int16_t *out, unsigned count) {
        const auto &clip = clips[id];
        while (count) {
            unsigned source = clip.sourceFrame(offset);
            unsigned block = std::min({count, Page - source % Page, clip.frames - source});
            std::copy_n(&sample(id, source), block, out);
            count -= block;
            offset += block;
            out += block;
        }
    }
    void cancel() {
        if (owner >= 0)
            tracks[owner].pending = Action::None;
        release(work);
        work = owner = -1;
        recording = muteAtEnd = openLength = freeLength = false;
    }
    bool arm(int i, unsigned steps, float bpm, bool freeFirst = false) {
        auto &t = tracks[i];
        if (owner == i) {
            if (recording && freeLength)
                finish();
            else if (recording && openLength)
                end = tick + quantum - (stepInBar - 1) % quantum;
            else if (!recording)
                cancel();
            return true;
        }
        if (owner >= 0 || bpm < 1)
            return false;
        length = steps;
        openLength = !length;
        freeLength = openLength && freeFirst;
        captureBpm = bpm;
        float estimate = openLength ? 44100.f * 12 : 44100.f * 15.f / bpm * length;
        unsigned available = std::count(used, used + Pages, false) * Page;
        if (estimate > available)
            return false;
        work = reserve(std::min(available, (unsigned)(estimate * 1.12f) + 256));
        if (work < 0)
            return false;
        owner = i;
        overflow = noInput = false;
        t.pending = Action::Record;
        beginAt = (running ? tick + 1 : 0) + (countIn ? CountInSteps : 0);
        if (freeLength) {
            recording = true;
            t.pending = Action::None;
        }
        return true;
    }
    unsigned beatsUntilRecording() const {
        if (!running)
            return std::max<unsigned>(1, (beginAt + 3) / 4);
        unsigned steps = std::max<int32_t>(1, int32_t(beginAt - tick));
        unsigned phase = (stepInBar - 1 + steps) % quantum;
        if (phase)
            steps += quantum - phase;
        return (steps + 3) / 4;
    }
    bool shiftTake(int i, int delta) {
        auto &t = tracks[i];
        if (owner == i || t.current < 0)
            return false;
        auto &c = clips[t.current];
        const int offset = std::clamp(c.shiftOffset + delta, -15, 15);
        if (!c.steps || offset == c.shiftOffset)
            return false;
        c.shiftOffset = offset;
        const int period = int(c.steps);
        c.startStep = (offset % period + period) % period;
        c.startFrame = c.frames * c.startStep / c.steps;
        c.fileId = 0;
        t.dsp.reset();
        ++t.revision;
        return true;
    }
    void restart(Track &t) {
        t.sounding = t.current >= 0 && !t.muted;
        t.position = 0;
        t.dsp.reset();
    }
    void swapTake(int i) {
        auto &t = tracks[i];
        std::swap(t.current, t.previous);
        ++t.revision;
        if (running && !t.grid)
            restart(t);
        else
            t.sounding = false;
    }
    void undo(int i) {
        if (owner == i) {
            cancel();
            return;
        }
        auto &t = tracks[i];
        if (!t.undoable)
            return;
        if (running && t.current >= 0 && !t.muted && !t.grid)
            t.pending = Action::Undo;
        else
            swapTake(i);
    }
    void clearVoice(int i) {
        if (owner == i)
            cancel();
        auto &t = tracks[i];
        t.pending = Action::None;
        if (t.current < 0)
            return;
        release(t.previous);
        t.previous = t.current;
        t.current = -1;
        t.sounding = t.muted = false;
        t.undoable = true;
        ++t.revision;
    }
    static unsigned playheadDot(uint32_t tick, uint32_t origin, unsigned steps) {
        // Display coordinates are one-based. Every dot spans an equal part of a fixed-length take.
        return 1 + (steps ? ((tick - origin) % steps) * LaneDots / steps : 0);
    }
    void stop() {
        cancel();
        running = false;
        tick = 0;
        for (auto &t : tracks) {
            t.pending = Action::None;
            t.origin = 0;
            t.sounding = false;
        }
    }
    void finish() {
        auto &t = tracks[owner];
        auto &c = clips[work];
        if (c.frames) {
            release(t.previous);
            t.previous = t.current;
            t.current = work;
            t.undoable = true;
            c.steps = openLength
                          ? (freeLength
                                 ? std::max(1u, (unsigned)std::lround(c.frames * captureBpm / (44100.f * 15)))
                                 : std::max<unsigned>(1, tick - beginAt))
                          : length;
            while (c.allocated > (c.frames + Page - 1) / Page)
                used[c.pages[--c.allocated]] = false;
            t.origin = tick;
            t.muted = muteAtEnd;
            ++t.revision;
            work = -1;
            restart(t);
        }
        cancel();
    }
    void step(unsigned column, float bpm) {
        if (!column)
            return;
        stepInBar = 1 + (column - 1) % 16;
        const bool boundary = (stepInBar - 1) % quantum == 0;
        if (!running) {
            tick = stepInBar - 1;
            running = true;
        } else
            ++tick;
        if (recording && !freeLength && tick == end)
            finish();
        for (int i = 0; i < Tracks; ++i) {
            auto &t = tracks[i];
            unsigned period = t.current >= 0 ? clips[t.current].steps : quantum;
            bool wrap = (tick - t.origin) % period == 0;
            if (t.pending == Action::Undo && wrap) {
                swapTake(i);
                t.pending = Action::None;
                wrap = true;
                t.origin = tick;
            }
            if (t.pending == Action::Toggle && boundary) {
                t.muted = !t.muted;
                ++t.revision;
                t.pending = Action::None;
                if (t.muted)
                    t.sounding = false;
                else {
                    t.origin = tick;
                    wrap = true;
                }
            }
            if (t.current >= 0)
                t.durationRate = clips[t.current].frames * bpm / (44100.f * 15 * clips[t.current].steps);
            if (wrap && !t.grid)
                restart(t);
            if (i == owner && !recording && int32_t(tick - beginAt) >= 0 && boundary) {
                recording = true;
                beginAt = tick;
                end = openLength ? UINT32_MAX : tick + length;
                t.pending = Action::None;
            }
        }
    }
    void capture(const int16_t *input, int count) {
        // A returned block means the input stream is present again, including
        // after a dropout has already cancelled the open take.
        if (input)
            noInput = false;
        if (!recording)
            return;
        if (!input) {
            noInput = true;
            cancel();
            return;
        }
        auto &c = clips[work];

        if (c.frames + count > std::min(MaxFrames, c.allocated * Page)) {
            overflow = true;
            cancel();
            return;
        }
        for (int k = 0; k < count; ++k) {
            int inputSample = input[k];

            sample(work, c.frames++) = std::max(-32768, std::min(32767, inputSample));
        }
    }
    void render(int i, int16_t *out, int count) {
        auto &t = tracks[i];
        const auto &clip = clips[t.current];
        unsigned n = clip.frames;
        auto read = [&](float at, bool) -> float {
            if (at < 0 || at >= n)
                return 0;
            unsigned a = (unsigned)at;
            unsigned source = clip.sourceFrame(a);
            float v = sample(t.current, source);
            unsigned next = a + 1 < n ? (source + 1 == n ? 0 : source + 1) : source;
            return v + (sample(t.current, next) - v) * (at - a);
        };
        for (int k = 0; k < count; ++k) {
            if (t.position >= n) {
                if (!running && !t.muted && !t.grid)
                    restart(t);
                else {
                    out[k] = 0;
                    t.sounding = false;
                    continue;
                }
            }
            float v = t.stretch ? t.dsp.next(read, t.rate, t.durationRate, t.position) : read(t.position, false);
            float fade = std::min(1.f, std::min(t.position + 1, n - t.position) / 32.f);
            out[k] = (int16_t)(v * fade * t.level * .01f);
            t.position += t.stretch ? t.durationRate : t.rate;
        }
    }
};
} // namespace looper
