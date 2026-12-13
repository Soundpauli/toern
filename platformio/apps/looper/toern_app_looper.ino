#include "host.h"
#if TOERN_APP_LOOPER
#include "toern_app_api.h"
#include "src/toern_audio_runtime.h"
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
bool ready, inDraw, lost;
bool needsSeed, seedStarted, patternDirty, patternWriting;
uint8_t voice[Tracks]{}, gridBase[Tracks]{}, gridRepeats[Tracks]{};
Mode loopMode = {
    "LOOP", {1, 0, 0, 0}, {5, 100, 24, 5}, {1, 100, 12, 1}, {0x20ff40, 0x4444ff, 0xff8040, 0xffffff}};
int selected;
const char *message;
uint32_t messageUntil;
void tell(const char *text) {
    message = text;
    messageUntil = millis() + 1600;
}
class LoopAudio : public AudioStream {
    audio_block_t *inputs[1];

  public:
    LoopAudio() : AudioStream(1, inputs) {}
    void update() override {
        audio_block_t *b = receiveReadOnly();
        if (ready) {
            engine->capture(b ? b->data : nullptr, AUDIO_BLOCK_SAMPLES);
            for (int i = 0; i < Tracks; ++i) {
                auto &t = engine->tracks[i];
                const bool playback = t.sounding && t.current >= 0;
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
                        int sum = out->data[n] + b->data[n] * t.level / 100;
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
    if (!ready || lost)
        return;
    Guard lock;
    engine->step(position, bpm);
}
void looperTransportStop() {
    if (ready) {
        Guard lock;
        engine->stop();
    }
}
bool looperGridHit(int ch) {
    if (!ready || ch < 1)
        return false;
    Guard lock;
    for (int i = 0; i < Tracks; ++i)
        if (voice[i] == ch && engine->tracks[i].grid) {
            engine->restart(engine->tracks[i]);
            return true;
        }
    return false;
}
namespace {
#include "kit.h"
bool pendingUndo[Tracks]{};
bool settings, exitPrompt, carry2, inFx, touchDown[5]{};
uint8_t chord;
uint32_t chordAt, nextFrame, drawHintUntil;
char controlValue[18];
unsigned barsIndex = 1, menuItem = 0;
const unsigned lengths[] = {16, 32, 64, 128, 0, 0};

FLASHMEM void syncControls() {
    auto &t = engine->tracks[selected];
    appSetEncoder(0, selected + 1);
    appSetEncoder(1, t.level);
    appSetEncoder(2, t.pitch + 12);
    appSetEncoder(3, barsIndex);
}
FLASHMEM void setSettings(bool open) {
    settings = open;
    menuItem = 0;
    appSetEncoderRange(3, 0, open ? 4 : 5, open ? 0 : barsIndex);
}
FLASHMEM void enter() {
    if (inDraw || inFx)
        patternDirty = true;
    inFx = false;
    inDraw = false;
    carry2 = appReadTouch(1);
    settings = exitPrompt = false;
    chord = 0;
    for (int p = 0; p < 5; ++p)
        touchDown[p] = appReadTouch(p);
    if (!ready) {
        memset(voice, 0, sizeof(voice));
        engine = new (engineStorage) Engine(loopMemory);
        if (!openKit()) {
            tell("KIT ERR");
            return;
        }
        char marker[48];
        snprintf(marker, sizeof(marker), "kits/%u/backing.ok", kit);
        needsSeed = !SD.exists(marker);
        if (!needsSeed && !looperRecallSession(kit)) {
            tell("KIT ERR");
            return;
        }
        if (!restoreTracks() || !looperConnect(loopAudio, voice)) {
            tell("KIT ERR");
            return;
        }
        char backing[48];
        snprintf(backing, sizeof(backing), "patterns/%u/%u.txt", kit, kit);
        patternDirty = needsSeed || !SD.exists(backing);
        ToernWsola::init();
        ready = true;
    }
    if (ready) {
        if (!needsSeed)
            looperRecallSession(kit);
        setSettings(false);
        syncControls();
    }
}
FLASHMEM void record() {
    if (!ready || !voice[selected]) {
        tell("NO VOICE");
        return;
    }
    if (engine->owner == selected) {
        Guard lock;
        engine->arm(selected, 0, appBpm());
        return;
    }
    if (engine->tracks[selected].current >= 0 &&
        (engine->tracks[selected].pitch || engine->tracks[selected].stretch)) {
        tell("DUB AT 0");
        return;
    }
    if (needsSeed || writing == selected || engine->tracks[selected].revision != saved[selected]) {
        tell("SAVING");
        return;
    }
    Guard lock;
    if (!engine->arm(selected, lengths[barsIndex], appBpm(), barsIndex == 5))
        tell("NO ROOM / BUSY");
}
FLASHMEM void undo() {
    if (engine->owner == selected) {
        Guard lock;
        engine->cancel();
        return;
    }
    if (engine->tracks[selected].revision != saved[selected] || writing == selected) {
        pendingUndo[selected] = true;
        return;
    }
    Guard lock;
    engine->undo(selected);
}
FLASHMEM void toggle() {
    Guard lock;
    if (engine->owner == selected) {
        if (!engine->recording) {
            engine->cancel();
            return;
        }
        if (engine->openLength) {
            engine->muteAtEnd = true;
            engine->arm(selected, 0, appBpm());
            return;
        }
        engine->muteAtEnd = true;
        tell("END AT WRAP");
        return;
    }
    auto &t = engine->tracks[selected];
    if (engine->running)
        t.pending = Action::Toggle;
    else {
        t.muted = !t.muted;
        ++t.revision;
    }
}
FLASHMEM void exitApp() {
    if (engine) {
        Guard lock;
        if (engine->owner >= 0)
            engine->cancel();
    }
    inDraw = false;
    appExitToApps();
}
FLASHMEM void touches() {
    bool held[5], edge[5];
    for (int i = 0; i < 5; ++i) {
        held[i] = appReadTouch(i);
        edge[i] = held[i] && !touchDown[i];
        touchDown[i] = held[i];
    }
    // The four-button MODULR panel uses its third button for record.
#if TOERN_EXT_TOUCH
    edge[3] = edge[3] || edge[2];
    held[3] = held[3] || held[2];
#endif
    if (edge[0]) {
        if (settings) {
            setSettings(false);
            return;
        }
        if (ready && engine->recording) {
            exitPrompt = true;
            tell("4 END 5 DROP");
        } else
            exitApp();
        return;
    }
    if (!ready)
        return;
    if (exitPrompt) {
        if (edge[4]) {
            exitPrompt = false;
            exitApp();
        }
        if (edge[3]) {
            if (engine->openLength) {
                Guard lock;
                engine->arm(selected, 0, appBpm());
            }
            exitPrompt = false;
            inDraw = false;
            appExitToApps();
        }
        if (edge[1])
            exitPrompt = false;
        return;
    }
    if (edge[1]) {
        if (settings)
            setSettings(false);
        inDraw = true;
        carry2 = true;
        drawHintUntil = millis() + 1100;
        looperOpenDraw();
        return;
    }
    if (chord == 3) {
        if (!held[3] && !held[4])
            chord = 0;
        return;
    }
    if (!chord && (edge[3] || edge[4])) {
        chord = edge[3] ? 1 : 2;
        chordAt = millis();
    }
    if (chord) {
        if (held[3] && held[4]) {
            chord = 3;
            undo();
            return;
        }
        if (millis() - chordAt >= 45 || (!held[3] && !held[4])) {
            if (chord == 1)
                record();
            else
                toggle();
            chord = 3;
        }
    }
}
FLASHMEM void placeGrid() {
    auto &t = engine->tracks[selected];
    if (t.current < 0 || engine->owner == selected) {
        tell("NO TAKE");
        return;
    }
    unsigned v = voice[selected], row = appVoicePitchRow(v), steps = engine->clips[t.current].steps;
    auto &p = appPattern();
    if (row < 1 || row > APP_PATTERN_ROWS) {
        tell("NO CELL");
        return;
    }
    if (steps < 4) {
        tell("TOO SHORT");
        return;
    }
    if (t.grid) {
        const unsigned base = 1u + gridBase[selected];
        Guard lock;
        for (unsigned n = 0; n < gridRepeats[selected]; ++n) {
            unsigned x = base + n * steps;
            if (x > APP_PATTERN_STEPS)
                break;
            auto &cell = p.grid[x][row];
            if (cell.channel == v && cell.velocity == 127 && cell.probability == 100 && !cell.condition &&
                cell.midiPitch == NOTE_MIDI_PITCH_NONE)
                cell = {};
        }
        t.grid = false;
        t.sounding = false;
        t.origin = engine->tick + 1;
        ++t.revision;
        gridRepeats[selected] = 0;
        patternDirty = true;
    } else {
        unsigned base = (p.edit - 1) * appPatternWidth() + 1;
        unsigned end = std::max(looperGridSpan(), base + steps - 1);
        if (end > APP_PATTERN_STEPS) {
            tell("GRID FULL");
            return;
        }
        for (unsigned x = base; x <= end; ++x) {
            for (unsigned y = 1; y <= APP_PATTERN_ROWS; ++y)
                if (p.grid[x][y].channel == v) {
                    tell("VOICE USED");
                    return;
                }
            if ((x - base) % steps == 0 && p.grid[x][row].channel) {
                tell("CELL USED");
                return;
            }
        }
        if (!looperExtendGrid(end)) {
            tell("GRID FULL");
            return;
        }
        Guard lock;
        gridBase[selected] = base - 1;
        gridRepeats[selected] = 0;
        for (unsigned x = base; x + steps - 1 <= end; x += steps) {
            p.grid[x][row] = {uint8_t(v), 127, 100, 0, NOTE_MIDI_PITCH_NONE};
            ++gridRepeats[selected];
        }
        t.grid = true;
        t.sounding = false;
        ++t.revision;
        patternDirty = true;
    }
    appUpdatePatternLength();
    appRequestRedraw();
    tell(t.grid ? "GRID" : "LIVE");
}
FLASHMEM void buttons(const uint8_t s[4]) {
    if (!ready)
        return;
    if (s[3] == 2) {
        setSettings(!settings);
        return;
    }
    if (settings) {
        menuItem = appGetEncoder(3);
        if (s[3] == 1) {
            if (menuItem == 0)
                engine->quantum = engine->quantum == 16 ? 4 : 16;
            if (menuItem == 1)
                engine->countIn = !engine->countIn;
            if (menuItem == 2)
                placeGrid();
            if (menuItem == 3) {
                appPause();
                looperTransportStop();
            }
            if (menuItem == 4)
                setSettings(false);
        }
        return;
    }
    if (s[0] == 1) {
        if (appIsPlaying())
            appPause();
        else
            appPlay(true);
    }
    if (s[1] == 1 && voice[selected]) {
        inFx = true;
        appOpenFilterScreen(voice[selected]);
    }
    if (s[2] == 1) {
        Guard lock;
        auto &t = engine->tracks[selected];
        if (engine->owner != selected) {
            t.stretch = !t.stretch;
            t.dsp.reset();
            ++t.revision;
            tell(t.stretch ? "STR" : "TAPE");
        }
    }
    if (s[3] == 1)
        setSettings(true);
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
    if (!ready)
        drawLabel("KIT ERR", 8, UI_RED);
    else if (exitPrompt) {
        drawLabel("4 END", 10, UI_GREEN);
        drawLabel("5 DROP", 4, UI_ORANGE);
    } else if (settings) {
        const char *labels[] = {engine->quantum == 16 ? "BAR" : "BEAT", engine->countIn ? "CNT 1" : "CNT 0",
                                "GRID", "STOP", "BACK"};
        menuItem = appGetEncoder(3);
        drawLabel(labels[menuItem], 9, UI_YELLOW);
        appDrawText("SET", 1, 3, UI_DIM_WHITE);
    } else {
        int next = appGetEncoder(0) - 1;
        if (next >= 0 && next < Tracks && next != selected) {
            selected = next;
            syncControls();
        }
        auto &t = engine->tracks[selected];
        int level = appGetEncoder(1), pitch = appGetEncoder(2) - 12;
        if (voice[selected] && engine->owner != selected && (level != t.level || pitch != t.pitch)) {
            if (pitch != t.pitch)
                snprintf(controlValue, sizeof(controlValue), "%+d ST", pitch);
            else
                snprintf(controlValue, sizeof(controlValue), "%d%%", level);
            tell(controlValue);
            float rate = powf(2.f, pitch / 12.f);
            Guard lock;
            t.level = level;
            t.pitch = pitch;
            t.rate = rate;
            t.dsp.reset();
            ++t.revision;
        }
        barsIndex = std::min(5u, (unsigned)appGetEncoder(3));
        const char *state = lost               ? "CLOCK?"
                            : storeError       ? "SD ERR"
                            : engine->overflow ? "FULL"
                            : engine->noInput  ? "INPUT?"
                            : engine->owner == selected
                                ? (engine->recording ? (t.current >= 0 ? "DUB" : "REC") : "ARM")
                            : t.grid         ? "GRID"
                            : t.muted        ? "MUTE"
                            : t.current >= 0 ? (t.sounding || engine->running ? "PLAY" : "RDY")
                                             : "NEW";
        if (message && int32_t(messageUntil - millis()) > 0)
            state = message;
        drawLabel(state, 10, storeError ? UI_ORANGE : engine->recording ? UI_RED : UI_WHITE);
        if (barsIndex < 4)
            snprintf(text, sizeof(text), "%d %uB", selected + 1, 1u << barsIndex);
        else
            snprintf(text, sizeof(text), "%d %s", selected + 1, barsIndex == 4 ? "OPEN" : "FREE");
        drawLabel(text, 4, UI_CYAN);
        for (int i = 0; i < Tracks; ++i) {
            const auto &lane = engine->tracks[i];
            CRGB color = engine->owner == i  ? (engine->recording ? UI_RED : UI_YELLOW)
                         : lane.muted        ? UI_ORANGE
                         : lane.grid         ? UI_BLUE
                         : lane.current >= 0 ? UI_GREEN
                                             : UI_BG_DARK;
            int x = 1 + i * 3;
            appSetPixel(x, 2, color);
            appSetPixel(x + 1, 2, color);
            if (i == selected)
                appSetPixel(x, 3, UI_WHITE);
        }
        if (engine->running)
            appSetPixel(1 + engine->tick % 16, 1, engine->recording ? UI_RED : UI_GREEN);
        if (writing >= 0 || needsSeed || patternWriting)
            appSetPixel(appMatrixWidth(), 2, UI_YELLOW);
    }
    appShowLeds();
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
    if (needsSeed) {
        if (storeError && int32_t(millis() - retryAt) < 0)
            return;
        int state = looperSeedKit(kit, !seedStarted);
        seedStarted = state == 1;
        if (state == 2) {
            char marker[48];
            snprintf(marker, sizeof(marker), "kits/%u/backing.ok", kit);
            if (writeBlob(marker, &kit, sizeof(kit))) {
                needsSeed = false;
                storeError = false;
            } else
                ioFailed(__LINE__);
        } else if (state < 0)
            ioFailed(__LINE__);
        return;
    }
    serviceKit();
    if ((patternDirty || patternWriting) && engine->owner < 0 && writing < 0 &&
        (!storeError || int32_t(millis() - retryAt) >= 0)) {
        int state = looperSavePattern(kit, !patternWriting);
        if (!patternWriting && state == 1)
            patternDirty = false;
        patternWriting = state == 1;
        if (state < 0) {
            patternDirty = true;
            ioFailed(__LINE__);
        }
        if (state == 2)
            storeError = false;
    }
    for (int i = 0; i < Tracks; ++i)
        if (pendingUndo[i] && saved[i] == engine->tracks[i].revision && writing != i) {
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
        int(needsSeed || patternWriting || patternDirty || writing >= 0 || t.revision != saved[selected]),
        int(storeError), int(inDraw), int(lost));
    Serial.printf(",\"looper_io\":%d,\"looper_write\":%d,\"looper_errline\":%d,\"looper_pattern\":%d",
                  int(io), writing, errorLine, int(patternDirty || patternWriting));
    Serial.printf(",\"looper_take\":%lu",
                  static_cast<unsigned long>(t.current >= 0 ? engine->clips[t.current].fileId : 0));
}
#endif
void looperFootCommand(unsigned cc, unsigned value) {
    if (!ready || value < 64 || (toernActiveApp() != &looperApp && !inDraw))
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
