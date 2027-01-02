#include "host.h"
#if TOERN_APP_LOOPER
#include "toern_app_api.h"
#include "src/toern_audio_runtime.h"
#include "src/toern_pattern_slots.h"
#include "engine.h"
#include <Audio.h>
#include <SD.h>
#include <new>
namespace {
using namespace looper;
using Guard = toern_audio::StateGuard;
EXTMEM int16_t loopMemory[Pages][Page];
alignas(Engine) DMAMEM uint8_t engineStorage[sizeof(Engine)];
Engine *engine;
bool ready, inDraw, lost, recoveryOnly;
bool saveRequested, patternWriting;
bool clickEnabled = true, sessionForeground = false;
bool previousMute[Tracks]{};
bool handingOff[Tracks]{};
volatile unsigned clickFrames = 0;
float clickPhase = 0, clickFrequency = 1400;
int observedTake[Tracks] = {-2, -2, -2, -2};
bool observedMute[Tracks]{};
bool rebuildPattern = true;
bool kitSaveVisual;
unsigned kitSaveTracks, kitSaveCompleted;
uint8_t voice[Tracks]{}, gridBase[Tracks]{}, gridRepeats[Tracks]{};
Mode loopMode = {
    "LOOP", {0, 0, 0, 0}, {3, 100, 24, 3}, {2, 100, 12, 0}, {0x20ff40, 0x4444ff, 0xff8040, 0xffffff}};
int selected;
const char *message;
uint32_t messageUntil;
void tell(const char *text) {
    message = text;
    messageUntil = millis() + 1600;
}
bool samplerHandoffActive() {
    return std::any_of(handingOff, handingOff + Tracks, [](bool active) { return active; });
}
class LoopAudio : public AudioStream {
    audio_block_t *inputs[1];

  public:
    LoopAudio() : AudioStream(1, inputs) {}
    void update() override {
        audio_block_t *b = receiveReadOnly();
        if (ready && (sessionForeground || samplerHandoffActive())) {
            if (clickFrames) {
                auto *click = allocate();
                if (click) {
                    for (int n = 0; n < AUDIO_BLOCK_SAMPLES; ++n) {
                        click->data[n] =
                            clickFrames ? int16_t(sinf(clickPhase) * 1800.f * clickFrames / 880.f) : 0;
                        if (clickFrames) {
                            --clickFrames;
                            clickPhase += 6.2831853f * clickFrequency / 44100.f;
                        }
                    }
                    transmit(click, 5);
                    release(click);
                }
            }
            engine->capture(b ? b->data : nullptr, AUDIO_BLOCK_SAMPLES);
            for (int i = 0; i < Tracks; ++i) {
                auto &t = engine->tracks[i];
                const bool playback = t.sounding && t.current >= 0 &&
                                      (sessionForeground || handingOff[i]);
                if (!playback)
                    handingOff[i] = false;
                const bool monitor = b && engine->recording && engine->owner == i;
                if (!monitor && !playback)
                    continue;
                auto *out = allocate();
                if (!out) {
                    if (playback) {
                        int16_t scratch[AUDIO_BLOCK_SAMPLES];
                        engine->render(i, scratch, AUDIO_BLOCK_SAMPLES);
                    }
                    continue;
                }
                if (playback)
                    engine->render(i, out->data, AUDIO_BLOCK_SAMPLES);
                else
                    std::fill_n(out->data, AUDIO_BLOCK_SAMPLES, 0);
                if (monitor)
                    for (int n = 0; n < AUDIO_BLOCK_SAMPLES; ++n) {
                        int sum = out->data[n] + b->data[n];
                        out->data[n] = std::max(-32768, std::min(32767, sum));
                    }
                transmit(out, i);
                release(out);
            }
        }
        if (b)
            release(b);
    }
} loopAudio;
} // namespace
void looperClockStep(unsigned position, float bpm) {
    if (!ready || lost || !position)
        return;
    Guard lock;
    if (!sessionForeground)
        return;
    engine->step(position, bpm);
    if (clickEnabled && sessionForeground && (engine->stepInBar - 1) % 4 == 0) {
        clickFrames = 880;
        clickPhase = 0;
        clickFrequency = engine->stepInBar == 1 ? 2000 : 1400;
    }
}
bool looperTransportStop() {
    if (ready) {
        Guard lock;
        engine->stop();
        std::fill_n(handingOff, Tracks, false);
    }
    return sessionForeground;  // A Looper Stop leaves the session in RAM.
}
bool looperGridHit(int ch) {
    if (!ready || ch < 1)
        return false;
    Guard lock;
    for (int i = 0; i < Tracks; ++i)
        if (voice[i] == ch) {
            if (!sessionForeground) {
                if (handingOff[i])
                    engine->tracks[i].sounding = handingOff[i] = false;
                return false;
            }
            if (!engine->tracks[i].grid)
                return true;
            engine->tracks[i].origin = engine->tick;
            engine->restart(engine->tracks[i]);
            return true;
        }
    return false;
}
namespace {
#include "kit.h"
bool pendingUndo[Tracks]{};
bool settings, carry2, inFx, touchDown[5]{};
enum class Prompt { None, Load, Finish, Save };
Prompt prompt;
uint8_t chord;
bool shifting;
constexpr int ShiftCenter = 128;
constexpr int LastLength = 3;
uint32_t chordAt, nextFrame, drawHintUntil;
enum class TileHint { None, Clear, Volume, Transpose, Shift };
struct TileFeedback {
    TileHint hint;
    uint32_t since;
};
TileFeedback feedback[Tracks]{};
unsigned lengthChoice[Tracks] = {1, 1, 1, 1};
const uint32_t colors[] = {0x00aa55, 0xff8822, 0x3377ff, 0xcc33aa};
const unsigned lengths[] = {16, 32, 64, 128};

FLASHMEM void syncControls() {
    auto &t = engine->tracks[selected];
    appSetEncoder(3, selected);
    appSetEncoder(1, voice[selected] ? appGetEditVoiceVolume(voice[selected]) : 16);
    appSetEncoder(2, t.pitch + 12);
    if (!shifting)
        appSetEncoder(0, LastLength - lengthChoice[selected]);
}
FLASHMEM void setSettings(bool open) {
    settings = open;
    shifting = false;
    if (open) {
        int values[] = {int(engine->tracks[selected].stretch), int(engine->countIn),
                        int(clickEnabled), engine->quantum == 16};
        for (int i = 0; i < 4; ++i)
            appSetEncoderRange(i, 0, 1, values[i]);
    } else {
        appSetEncoderRange(3, 0, Tracks - 1, selected);
        appSetEncoderRange(1, 0, 16, voice[selected] ? appGetEditVoiceVolume(voice[selected]) : 16);
        appSetEncoderRange(2, 0, 24, engine->tracks[selected].pitch + 12);
        appSetEncoderRange(0, 0, LastLength, LastLength - lengthChoice[selected]);
    }
    for (int i = 0; i < 4; ++i)
        appSetEncoderColor(i, colors[i]);
}
FLASHMEM void confirmKit(Prompt kind) {
    prompt = kind;
    appSetEncoderRange(3, 0, kind == Prompt::Save ? 2 : 1, 0);
    for (int i = 0; i < 3; ++i)
        appSetEncoderColor(i, 0);
}
FLASHMEM void resetSession() {
    Guard lock;
    ready = recoveryOnly = storeError = false;
    engine = new (engineStorage) Engine(loopMemory);
    for (int i = 0; i < Tracks; ++i) {
        voice[i] = 5 + i;
        gridRepeats[i] = gridBase[i] = 0;
        disk[i] = {};
        saved[i] = 0;
        mirrorNeedsPublish[i] = pendingUndo[i] = false;
        feedback[i] = {};
        lengthChoice[i] = 1;
    }
    rebuildPattern = true;
}
FLASHMEM void startSession(bool load) {
    if (load || !ready) {
        const bool available = load && openKit(false);
        if (!load || available || !ready) {
            resetSession();
            bool restored = true;
            if (available) {
                storageTransferBegin(true, false);
                restored = restoreTracks(storageTransferProgress, false);
                storageTransferFinish(restored, false);
                if (!restored)
                    resetSession();
            }
            if (load && (!available || !restored))
                tell("KIT ERR");
            if (!looperConnect(loopAudio, voice)) {
                tell("AUDIO ERR");
                return;
            }
            for (int i = 0; i < Tracks; ++i) {
                const auto &t = engine->tracks[i];
                if (t.current >= 0)
                    for (unsigned k = 0; k < 4; ++k)
                        if (engine->clips[t.current].steps == lengths[k])
                            lengthChoice[i] = k;
            }
            ToernWsola::init();
            ready = true;
        } else {
            tell("KIT ERR");
        }
    }
    if (!sessionForeground)
        for (int i = 0; i < Tracks; ++i)
            previousMute[i] = appVoiceMuted(voice[i]);
    std::fill_n(handingOff, Tracks, false);
    sessionForeground = true;
    for (auto &t : engine->tracks)
        t.grid = false;
    setSettings(false);
}
FLASHMEM void enter() {
    const bool returning = inDraw || inFx;
    inFx = inDraw = false;
    carry2 = appReadTouch(1);
    settings = false;
    prompt = Prompt::None;
    chord = 0;
    for (int p = 0; p < 5; ++p)
        touchDown[p] = appReadTouch(p);
    if (returning && ready)
        startSession(false);
    else
        confirmKit(Prompt::Load);
}
FLASHMEM void record() {
    if (recoveryOnly) {
        tell("SD READ");
        return;
    }
    if (!ready || !voice[selected]) {
        tell("NO VOICE");
        return;
    }
    if (engine->owner == selected) {
        Guard lock;
        engine->arm(selected, 0, appBpm());
        return;
    }
    if (writing == selected) {
        tell("SAVING");
        return;
    }
    Guard lock;
    if (!engine->arm(selected, lengths[lengthChoice[selected]], appBpm()))
        tell("NO ROOM / BUSY");
}
FLASHMEM void undo() {
    feedback[selected].hint = TileHint::None;
    if (engine->owner == selected) {
        Guard lock;
        engine->cancel();
        return;
    }
    if (writing == selected) {
        pendingUndo[selected] = true;
        return;
    }
    Guard lock;
    engine->undo(selected);
}
FLASHMEM void toggle() {
    Guard lock;
    auto &t = engine->tracks[selected];
    if (engine->owner == selected || t.current < 0)
        return;
    if (engine->running)
        t.pending = Action::Toggle;
    else {
        t.muted = !t.muted;
        ++t.revision;
    }
}
FLASHMEM void syncPattern();
void readTakeForSampler(int id, unsigned offset, int16_t *out, unsigned count) {
    engine->copyTake(id, offset, out, count);
}
FLASHMEM void exitApp() {
    if (ready && sessionForeground) {
        syncPattern();
        const bool playing = appIsPlaying();
        bool active[Tracks]{};
        // Prepare the sampler voices while the Looper player is still audible.
        for (int i = 0; i < Tracks; ++i) {
            const auto &track = engine->tracks[i];
            active[i] = !previousMute[i];
            if (track.current >= 0) {
                looperInstallTake(voice[i], track.current, engine->clips[track.current].frames, readTakeForSampler);
                active[i] = !track.muted;
            }
        }
        {
            Guard lock;
            clickFrames = 0;
            for (int i = 0; i < Tracks; ++i) {
                auto &track = engine->tracks[i];
                handingOff[i] = playing && track.sounding && active[i];
                if (!handingOff[i])
                    track.sounding = false;
            }
            sessionForeground = false;
        }
        looperPatternVoices(voice, active);
    }
    inDraw = false;
    looperOpenDraw();
}
FLASHMEM void shiftEncoder(bool held) {
    if (shifting) {
        int delta = ShiftCenter - appGetEncoder(0);
        if (delta) {
            appSetEncoder(0, ShiftCenter);
            if (writing != selected && !recoveryOnly) {
                Guard lock;
                if (engine->shiftTake(selected, delta))
                    feedback[selected] = {TileHint::Shift, millis()};
            }
        }
        if (!held)
            appSetEncoderRange(0, 0, LastLength, LastLength - lengthChoice[selected]);
    } else if (held) {
        lengthChoice[selected] = LastLength - appGetEncoder(0);
        appSetEncoderRange(0, 0, 2 * ShiftCenter, ShiftCenter);
    }
    shifting = held;
}
FLASHMEM void touches() {
    bool held[5], edge[5];
    for (int i = 0; i < 5; ++i) {
        held[i] = appReadTouch(i);
        edge[i] = held[i] && !touchDown[i];
        touchDown[i] = held[i];
    }
    if (saveRequested)
        return;
    if (prompt == Prompt::Load || prompt == Prompt::Save) {
        if (prompt == Prompt::Save && (edge[0] || edge[1])) {
            prompt = Prompt::None;
            setSettings(false);
        } else if (prompt == Prompt::Load && edge[0]) {
            prompt = Prompt::None;
            startSession(false);
        }
        return;
    }
    if (prompt == Prompt::Finish) {
        if (edge[1]) {
            prompt = Prompt::None;
            return;
        }
        if (edge[4] || edge[3]) {
            {
                Guard lock;
                if (engine->owner >= 0) {
                    if (edge[3] && engine->recording) {
                        engine->openLength = true;
                        engine->finish();
                    } else
                        engine->cancel();
                }
            }
            confirmKit(Prompt::Save);
        }
        return;
    }
    if (edge[0]) {
        if (settings)
            setSettings(false);
        else if (!ready)
            exitApp();
        else if (engine->recording)
            prompt = Prompt::Finish;
        else {
            {
                Guard lock;
                if (engine->owner >= 0)
                    engine->cancel();
            }
            confirmKit(Prompt::Save);
        }
        return;
    }
    if (!ready)
        return;
    if (edge[2]) {
        setSettings(!settings);
        return;
    }
    if (settings)
        return;
    if (edge[1]) {
        for (auto &t : engine->tracks)
            t.grid = true;
        inDraw = true;
        carry2 = true;
        drawHintUntil = millis() + 1100;
        looperOpenDraw();
        return;
    }
    shiftEncoder(held[4]);
    if (chord == 3) {
        if (!held[3] && !held[4])
            chord = 0;
        return;
    }
    if (held[3] && held[4]) {
        chord = 3;
        undo();
    } else if (edge[3]) {
        chord = 1;
        chordAt = millis();
    } else if (chord == 1 && (millis() - chordAt >= 45 || !held[3])) {
        record();
        chord = 3;
    }
}
// Regenerate the session arrangement only after take/undo/mute changes.
FLASHMEM void syncPattern() {
    bool changed = rebuildPattern;
    for (int i = 0; i < Tracks; ++i)
        changed |= observedTake[i] != engine->tracks[i].current || observedMute[i] != engine->tracks[i].muted;
    if (!changed || engine->owner >= 0)
        return;
    unsigned span = 16;
    for (auto &t : engine->tracks)
        if (t.current >= 0) {
            unsigned steps = engine->clips[t.current].steps;
            unsigned a = span, b = steps;
            while (b) {
                unsigned remainder = a % b;
                a = b;
                b = remainder;
            }
            span = std::min<unsigned>(APP_PATTERN_STEPS, span / a * steps);
        }
    looperPreparePattern();
    bool active[Tracks]{};
    auto &p = appPattern();
    for (unsigned x = APP_PATTERN_STEPS; x > span; --x) {
        bool backing = false;
        for (unsigned y = 1; y <= APP_PATTERN_ROWS; ++y)
            backing |= p.grid[x][y].channel != 0;
        if (backing)
            span = x;
    }
    looperExtendGrid(span);
    {
        Guard lock;
        for (int i = 0; i < Tracks; ++i) {
            auto &t = engine->tracks[i];
            observedTake[i] = t.current;
            observedMute[i] = t.muted;
            active[i] = t.current >= 0 && !t.muted;
            gridRepeats[i] = gridBase[i] = 0;
            if (t.current < 0 || !voice[i])
                continue;
            unsigned period = engine->clips[t.current].steps, row = appVoicePitchRow(voice[i]);
            if (!period || row < 1 || row > APP_PATTERN_ROWS)
                continue;
            for (unsigned x = 1; x <= span; x += period) {
                unsigned target = row;
                if (p.grid[x][target].channel)
                    for (target = 2; target <= APP_PATTERN_ROWS && p.grid[x][target].channel; ++target) {}
                if (target <= APP_PATTERN_ROWS) {
                    p.grid[x][target] = {voice[i], 127, 100, 0, NOTE_MIDI_PITCH_NONE};
                    ++gridRepeats[i];
                }
            }
        }
    }
    looperPatternVoices(voice, active);
    appUpdatePatternLength();
    appRequestRedraw();
    rebuildPattern = false;
}
FLASHMEM void buttons(const uint8_t s[4]) {
    if (saveRequested)
        return;
    if (prompt == Prompt::Load || prompt == Prompt::Save) {
        if (s[3] != 1)
            return;
        const int choice = appGetEncoder(3);
        const bool load = prompt == Prompt::Load;
        prompt = Prompt::None;
        if (load) {
            startSession(choice == 1);
        } else if (choice == 0) {
            setSettings(false);
        } else if (choice == 1) {
            exitApp();
        } else if (recoveryOnly || !prepareKitSave()) {
            tell(recoveryOnly ? "SD READ" : "KIT ERR");
            setSettings(false);
        } else {
            storeError = false;
            patternWriting = false;
            saveRequested = true;
        }
        return;
    }
    if (!ready || prompt == Prompt::Finish)
        return;
    if (!settings && s[0] == 2) {
        if (recoveryOnly) {
            tell("SD READ");
            return;
        }
        if (writing == selected) {
            tell("SAVING");
            return;
        }
        Guard lock;
        pendingUndo[selected] = false;
        engine->clearVoice(selected);
        feedback[selected] = {TileHint::Clear, millis()};
        return;
    }
    if (settings) {
        for (int i = 0; i < 4; ++i)
            if (s[i] == 1)
                appSetEncoder(i, !appGetEncoder(i));
        return;
    }
    if (s[0] == 1) {
        {
            Guard lock;
            if (engine->owner == selected) {
                engine->cancel();
                return;
            }
        }
        record();
        return;
    }
#if TOERN_EXT_TOUCH
    if (s[3] == 2) {
        undo();
        return;
    }
#endif
    if (s[3] == 1 && !appReadTouch(4)) {
        toggle();
        return;
    }
    if (s[2] == 1) {
        if (appIsPlaying())
            appPause();
        else
            appPlay(true);
        return;
    }
    if (s[1] == 1 && voice[selected]) {
        inFx = true;
        appOpenFilterScreen(voice[selected]);
    }
}
FLASHMEM void drawLabel(const char *label, int row, CRGB color) {
    int width = -1;
    for (const char *c = label; *c; ++c)
        width += appGlyphWidth(*c) + 1;
    int x = 1;
    if (width > appMatrixWidth()) {
        int overflow = width - appMatrixWidth();
        int phase = (millis() / 125) % (overflow + 12);
        x -= std::min(overflow, std::max(0, phase - 5));
    }
    appDrawText(label, x, row, color);
}
// A 16-pixel tile leaves 12 columns for ink after its sides and gutters.
FLASHMEM void drawTileLabel(const char *label, int x, int y, CRGB ink, bool blinkVoice) {
    if (strlen(label) < 4) {
        appDrawText(label, x + 2, y, ink);
        return;
    }
    if (label[1] == ' ') {
        char number[] = {label[0], 0};
        if (!blinkVoice || (millis() / 250) % 2 == 0)
            appDrawText(number, x + 2, y, blinkVoice ? UI_ORANGE : ink);
        appDrawText(label + 2, x + 7, y, ink);
        return;
    }
    // The four-character readouts (100%, +/-10T through +/-12T) all contain
    // a 1. Use a single stroke for it and set the unit against the number.
    int pen = x + 2;
    for (int i = 0; i < 4; ++i) {
        if (label[i] == '1') {
            for (int row = 0; row < 5; ++row)
                appSetPixel(pen, y + row, ink);
            ++pen;
        } else {
            char glyph[] = {label[i], 0};
            CRGB color = ink;
            if (i == 3)
                color.nscale8_video(145);
            appDrawText(glyph, pen, y, color);
            pen += appGlyphWidth(label[i]);
        }
        if (i < 2)
            ++pen;
    }
}
FLASHMEM void drawEditorHint() {
    if (inDraw && int32_t(drawHintUntil - millis()) > 0)
        appDrawText("T2", 1, 10, UI_CYAN);
}
FLASHMEM void drawScreen() {
    if (int32_t(millis() - nextFrame) < 0)
        return;
    nextFrame = millis() + 40;
    appClearLeds();
    char text[24];
    if (prompt == Prompt::Load || prompt == Prompt::Save) {
        const int choice = appGetEncoder(3);
        const bool load = prompt == Prompt::Load;
        const bool cancel = !load && choice == 0;
        const bool accept = choice == (load ? 1 : 2);
        drawLabel(load ? "LOAD?" : "SAVE?", 11, UI_RED);
        drawLabel(cancel ? "CANCEL" : accept ? "YES" : "NO", 5, cancel ? UI_ORANGE : accept ? UI_GREEN : UI_BLUE);
        appSetEncoderColor(3, cancel ? 0xff8822 : accept ? 0x00ff00 : 0x0000ff);
    } else if (saveRequested)
        drawLabel("SAVING", 8, UI_ORANGE);
    else if (!ready)
        drawLabel("KIT ERR", 8, UI_RED);
    else if (prompt == Prompt::Finish) {
        drawLabel("4 END", 10, UI_GREEN);
        drawLabel("5 DROP", 4, UI_ORANGE);
    } else if (settings) {
        engine->quantum = appGetEncoder(3) ? 16 : 4;
        engine->countIn = appGetEncoder(1);
        clickEnabled = appGetEncoder(2);
        auto &t = engine->tracks[selected];
        bool stretch = appGetEncoder(0);
        if (t.stretch != stretch && engine->owner != selected) {
            Guard lock;
            t.stretch = stretch;
            t.dsp.reset();
            ++t.revision;
        }
        const char *labels[] = {t.stretch ? "TSR" : "TAPE", engine->countIn ? "IN+" : "IN-",
                                clickEnabled ? "CLK+" : "CLK-", engine->quantum == 16 ? "BAR" : "BEAT"};
        for (int i = 0; i < 4; ++i)
            appDrawText(labels[i], 1 + (i % 2) * 16, 10 - (i / 2) * 8, CRGB(colors[i]));
    } else {
        int next = appGetEncoder(3);
        if (next >= 0 && next < Tracks && next != selected) {
            selected = next;
            syncControls();
        }
        auto &t = engine->tracks[selected];
        int level = voice[selected] ? appGetEditVoiceVolume(voice[selected]) : 16,
            pitch = appGetEncoder(2) - 12;
        int requested = appGetEncoder(1);
        if (voice[selected] && requested != level) {
            feedback[selected] = {TileHint::Volume, millis()};
            appSetEditVoiceVolume(voice[selected], requested);
            level = appGetEditVoiceVolume(voice[selected]);
            appSetEncoder(1, level);
        }
        if (voice[selected] && engine->owner != selected && pitch != t.pitch) {
            feedback[selected] = {TileHint::Transpose, millis()};
            Guard lock;
            t.setMix(100, pitch);
        }
        if (!shifting)
            lengthChoice[selected] = LastLength - appGetEncoder(0);
        struct Lane {
            bool queued, capturing, loaded, muted;
            unsigned dot, beatsLeft;
            int shiftOffset;
        } lanes[Tracks]{};
        bool running, clickBeat;
        {
            // Latch one sequencer step for all cursors and the metronome LED.
            Guard lock;
            running = engine->running;
            clickBeat = (engine->stepInBar - 1) % 4 == 0;
            for (int i = 0; i < Tracks; ++i) {
                const auto &track = engine->tracks[i];
                auto &lane = lanes[i];
                lane.queued = engine->owner == i;
                lane.capturing = lane.queued && engine->recording;
                lane.loaded = track.current >= 0;
                lane.muted = track.muted;
                if (lane.queued && !lane.capturing)
                    lane.beatsLeft = engine->beatsUntilRecording();
                if (lane.loaded)
                    lane.shiftOffset = engine->clips[track.current].shiftOffset;
                if (running && (lane.capturing || (!lane.queued && lane.loaded && !lane.muted))) {
                    unsigned steps = lane.capturing ? engine->length : engine->clips[track.current].steps;
                    lane.dot = Engine::playheadDot(engine->tick, lane.capturing ? engine->beginAt : track.origin, steps);
                }
            }
        }
        for (int i = 0; i < Tracks; ++i) {
            const auto &lane = lanes[i];
            int x = 1 + (i % 2) * LaneDots, y = 10 - (i / 2) * 8;
            CRGB color = voice[i] ? appVoiceColor(voice[i]) : CRGB(colors[i]);
            if (i != selected) {
                uint8_t peak = std::max({color.r, color.g, color.b});
                color = blend(color, CRGB(peak, peak, peak), 80);
                color.nscale8_video(178);
            }

            auto &hint = feedback[i];
            if (millis() - hint.since >= 1400 || lane.queued)
                hint.hint = TileHint::None;
            const char *label = text;
            CRGB ink = color;
            if (lane.capturing) {
                label = "REC";
                ink = UI_RED;
            } else if (lane.queued) {
                snprintf(text, sizeof(text), "%u", lane.beatsLeft);
                ink = UI_RED;
            } else if (hint.hint == TileHint::Clear) {
                label = "CLR";
                ink = UI_WHITE;
            } else if (hint.hint == TileHint::Volume)
                snprintf(text, sizeof(text), "%d", voice[i] ? appGetEditVoiceVolume(voice[i]) : 16);
            else if (hint.hint == TileHint::Transpose)
                snprintf(text, sizeof(text), "%+dT", engine->tracks[i].pitch);
            else if (hint.hint == TileHint::Shift)
                snprintf(text, sizeof(text), lane.shiftOffset ? "%+d" : "%d", lane.shiftOffset);
            else
                snprintf(text, sizeof(text), "%d %uB", int(voice[i]), 1u << lengthChoice[i]);
            if (i == selected) {
                CRGB border = color;
                border.nscale8_video(88);
                for (unsigned j = 0; j < LaneDots; ++j)
                    appSetPixel(x + j, y + 6, border);
                for (int row = y; row < y + 6; ++row) {
                    appSetPixel(x, row, border);
                    appSetPixel(x + LaneDots - 1, row, border);
                }
            }
            drawTileLabel(label, x, y, ink, lane.loaded && lane.muted);
            for (unsigned j = 1; j <= LaneDots; ++j) {
                const bool division = (j - 1) % 4 == 0;
                if (!lane.loaded && !lane.capturing && !division)
                    continue;
                CRGB pixel = color;
                if (j != lane.dot)
                    pixel.nscale8_video(division ? 95 : 52);
                appSetPixel(x + j - 1, y - 1, pixel);
            }
        }
        const char *alert = storeError         ? "SD ERR"
                            : lost             ? "CLOCK?"
                            : engine->overflow ? "FULL"
                            : engine->noInput  ? "INPUT?"
                                               : nullptr;
        if (message && int32_t(messageUntil - millis()) > 0)
            alert = message;
        if (alert) {
            appClearLeds();
            drawLabel(alert, 7, UI_ORANGE);
        }
        if (clickEnabled && sessionForeground && running)
            appSetPixel(appMatrixWidth() - 2, 15, clickBeat ? UI_WHITE : UI_DIM_WHITE);
        if (writing >= 0 || saveRequested)
            appSetPixel(appMatrixWidth() - 5, 15, UI_YELLOW);
    }
    appShowLeds();
}
// A take can write and verify two private WAVs and the numbered KIT WAV.
FLASHMEM unsigned kitTrackSaveProgress() {
    unsigned portion = 0;
    switch (io) {
    case Io::Pcm:
    case Io::VerifyAsset: {
        const unsigned frames = engine->clips[pcmId].frames;
        portion = (pcmId == srcId ? 30 : 0) + (io == Io::VerifyAsset ? 15 : 0) + offset * 15 / frames;
        break;
    }
    case Io::Mirror:
    case Io::VerifyMirror:
        portion = (io == Io::Mirror ? 60 : 78);
        if (nextFile.active.frames)
            portion += offset * 18 / nextFile.active.frames;
        break;
    case Io::Manifest:
        portion = 98;
        break;
    default:
        break;
    }
    return portion;
}
FLASHMEM void serviceKitWithFeedback(bool flush) {
    const bool wasWriting = writing >= 0;
    if (flush || wasWriting)
        serviceKit();
    if (!wasWriting && writing >= 0 && !kitSaveVisual) {
        kitSaveTracks = 0;
        kitSaveCompleted = 0;
        for (int i = 0; i < Tracks; ++i)
            if (voice[i] && saved[i] != engine->tracks[i].revision)
                ++kitSaveTracks;
        storageTransferBegin(true, true);
        storageTransferShowKitSave();
        kitSaveVisual = true;
    }
    if (!kitSaveVisual)
        return;
    if (!storageTransferIs(true, true)) {
        kitSaveVisual = false;
        return;
    }
    if (storeError || (!wasWriting && writing < 0)) {
        storageTransferFinish(!storeError, false);
        kitSaveVisual = false;
        return;
    }
    if (wasWriting && writing < 0)
        ++kitSaveCompleted;
    if (writing >= 0)
        storageTransferProgress((kitSaveCompleted * 100 + kitTrackSaveProgress()) /
                                std::max(kitSaveTracks, kitSaveCompleted + 1));
}
FLASHMEM void service() {
    if (!ready)
        return;
    bool clockGone = appIsPlaying() && looperClockLost();
    if (clockGone && !lost) {
        looperTransportStop();
        tell("CLOCK LOST");
    }
    lost = clockGone;
    if (inDraw) {
        if (!appInPatternEditor())
            inDraw = false;
        else {
            bool now = appReadTouch(1);
            if (now && !carry2) {
                carry2 = true;
                toernLaunchAppById("LOOP");
            } else
                carry2 = now;
        }
    }
    if (sessionForeground)
        syncPattern();
    if (saveRequested && !kitSavePending()) {
        serviceKitWithFeedback(true);
        if (storeError) {
            saveRequested = false;
            tell("SD ERR");
            setSettings(false);
        } else if (writing < 0 && !kitSaveVisual) {
            bool clean = true;
            for (int i = 0; i < Tracks; ++i)
                clean &= saved[i] == engine->tracks[i].revision;
            if (clean) {
                const int result = looperSavePattern(kit, !patternWriting);
                patternWriting = result == 1;
                if (result == 2) {
                    saveRequested = false;
                    exitApp();
                } else if (result < 0) {
                    saveRequested = false;
                    tell("PATT ERR");
                    setSettings(false);
                }
            }
        }
    }
    for (int i = 0; i < Tracks; ++i)
        if (pendingUndo[i] && writing != i) {
            Guard lock;
            pendingUndo[i] = false;
            engine->undo(i);
        }
}
uint8_t mask() { return inDraw && appInPatternEditor() ? 2 : 0; }
ToernApp looperApp = {"LOOP",
                      "LOOPER",
                      UI_CYAN,
                      &loopMode,
                      APP_FLAG_SHOW_IN_APPS_MENU | APP_FLAG_OWN_TOUCH_PADS | APP_FLAG_CUSTOM_TOUCH1 |
                          APP_FLAG_BACKGROUND_SERVICE | APP_FLAG_STAY_HOME | APP_FLAG_ALLOW_CHILD_SCREENS |
                          APP_FLAG_KEEP_PERFORMANCE,
                      nullptr,
                      nullptr,
                      enter,
                      nullptr,
                      nullptr,
                      drawScreen,
                      buttons,
                      nullptr,
                      touches,
                      nullptr,
                      service,
                      nullptr,
                      drawEditorHint,
                      nullptr,
                      nullptr,
                      mask};
TOERN_REGISTER_APP(looperApp);
} // namespace
#if TOERN_REMOTE_CONTROL
FLASHMEM void looperPrintState() {
    if (!ready) {
        Serial.print(",\"looper\":null");
        return;
    }
    auto &t = engine->tracks[selected];
    Serial.printf(
        ",\"looper\":{\"track\":%d,\"kit\":%u,\"tick\":%lu,\"owner\":%d,\"rec\":%d,\"frames\":%u,\"prev_"
        "frames\":%u,\"saving\":%d,\"error\":%d,\"draw\":%d,\"lost\":%d}",
        selected + 1, kit, (unsigned long)engine->tick, engine->owner, int(engine->recording),
        t.current >= 0 ? engine->clips[t.current].frames : 0,
        t.previous >= 0 ? engine->clips[t.previous].frames : 0,
        int(saveRequested || writing >= 0), int(storeError), int(inDraw),
        int(lost));
    Serial.printf(",\"looper_io\":%d,\"looper_write\":%d,\"looper_errline\":%d,\"looper_pattern\":%d",
                  int(io), writing, errorLine, int(rebuildPattern));
    Serial.printf(",\"looper_take\":%lu",
                  static_cast<unsigned long>(t.current >= 0 ? engine->clips[t.current].fileId : 0));
}
#endif
void looperFootCommand(unsigned cc, unsigned value) {
    if (!ready || saveRequested || prompt != Prompt::None || value < 64 || (toernActiveApp() != &looperApp && !inDraw))
        return;
    if (cc == 80)
        record();
    else if (cc == 81)
        undo();
    else if (cc == 82)
        toggle();
    else if (cc == 83)
        appPause();
}
#endif
