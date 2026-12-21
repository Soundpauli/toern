#include "toern_apps_config.h"

#if TOERN_APP_SCRIBE
#include "toern_app_api.h"
#include "apps/tune/engine.h"
#include "capture.h"
#include "chords.h"
#include "clock.h"
#include <cstdio>

namespace {
using namespace toern_scribe;

Mode mode = {
    "SCR", {0, 0, 0, 0}, {1, 1, 1, 0}, {0, 0, 0, 0},
    {0x267dff, 0xb36a24, 0x20ddae, 0}
};
DMAMEM toern_tune::Engine mono;
DMAMEM ChordDetector poly;
bool enabled, armed, overwrite, chords, listening, backHeld;
bool wasPlaying;
int voice = 0;
const void *grid = nullptr;
Notes candidate, stable, shown;
unsigned confirmations = 0, monoSamples = 0;
InputOnset inputOnset;
uint32_t candidateAt = 0, detectedAt = 0, armNoticeAt = 0;
bool armNotice = false;
elapsedMillis frame;
const CRGB blue(20, 86, 255), green(18, 185, 54);

void resetNotes() {
    candidate = stable = shown = {};
    confirmations = monoSamples = 0;
    inputOnset.reset();
}

void syncOptions() {
    const bool nextEnabled = appGetEncoder(0) != 0;
    if (enabled != nextEnabled) {
        enabled = nextEnabled;
        armed = false;
        resetNotes();
    }
    overwrite = appGetEncoder(1) != 0;
    chords = appGetEncoder(2) != 0;
}

FLASHMEM void enter() {
    backHeld = true;
    frame = 100;
}

FLASHMEM void menuDraw() {
    if (frame < 45) return;
    frame = 0;
    syncOptions();
    appClearLeds();
    appDrawText(enabled ? "ON" : "OFF", 1, 11, enabled ? blue : UI_RED);
    appDrawText("OV", 1, 6, UI_CYAN);
    appDrawText(overwrite ? "Y" : "N", 10, 6, UI_WHITE);
    appDrawText("CH", 1, 1, UI_CYAN);
    appDrawText(chords ? "Y" : "N", 10, 1, UI_WHITE);
    appShowLeds();
}

FLASHMEM void buttons(const uint8_t states[4]) {
    if (states[3] == 1) {
        syncOptions();
        appExitToDraw();
        return;
    }
    for (unsigned i = 0; i < 3; ++i) {
        if (states[i] == 1) appSetEncoder(i, appGetEncoder(i) ? 0 : 1);
    }
    syncOptions();
}

FLASHMEM void touches() {
    const bool back = appReadTouch(0);
    if (back && !backHeld) {
        appSyncTouch(0, true);
        syncOptions();
        appExitToDraw();
    }
    backHeld = back;
}

void detected(const Notes &notes, uint32_t timestamp) {
    if (!(notes == candidate)) {
        candidate = notes;
        confirmations = 1;
        candidateAt = timestamp;
        return;
    }
    if (candidate.count) {
        shown = candidate;
        detectedAt = millis();
    }
    if (confirmations != 1) return;
    confirmations = 2;
    if (candidate == stable) return;

    Notes attack;
    for (unsigned i = 0; i < candidate.count; ++i) {
        if (std::find(stable.pitch, stable.pitch + stable.count, candidate.pitch[i]) == stable.pitch + stable.count)
            attack.pitch[attack.count++] = candidate.pitch[i];
    }
    stable = candidate;
    if (!candidate.count) return;
    if (attack.count) {
        const uint32_t onset = inputOnset.take(candidateAt, chords ? 42000 : 23000);
        if (armed && wasPlaying)
            writeNotes(grid, voice, overwrite ? candidate.pitch : attack.pitch,
                       overwrite ? candidate.count : attack.count, onset, overwrite);
    }
}

FLASHMEM void editorLoop() {
    const bool listen = enabled && appInPatternEditor() && inputAvailable();
    const int nextVoice = listen ? currentVoice() : 0;
    const auto *nextGrid = listen ? currentGrid() : nullptr;
    const bool playing = listen && appIsPlaying();
    if (listen != listening || nextVoice != voice || nextGrid != grid || playing != wasPlaying) {
        setListening(listen);
        listening = listen;
        voice = nextVoice;
        grid = nextGrid;
        wasPlaying = playing;
        mono.reset();
        poly.reset();
        resetNotes();
    }
    if (!listening) return;
    InputBlock block;
    constexpr uint32_t blockUs = uint32_t(AUDIO_BLOCK_SAMPLES * 1000000.0f / AUDIO_SAMPLE_RATE_EXACT);
    for (unsigned blocks = 0; blocks < 8 && takeInput(block); ++blocks) {
        inputOnset.observe(block.samples, AUDIO_BLOCK_SAMPLES, block.timestamp, blockUs);
        Notes notes;
        if (chords) {
            if (poly.process(block.samples, AUDIO_BLOCK_SAMPLES, AUDIO_SAMPLE_RATE_EXACT, notes))
                detected(notes, block.timestamp);
        } else {
            const int pitch = mono.recognize(block.samples, AUDIO_BLOCK_SAMPLES, AUDIO_SAMPLE_RATE_EXACT);
            if ((monoSamples += AUDIO_BLOCK_SAMPLES) >= 512) {
                monoSamples = 0;
                if (pitch >= 0 && pitch < 128) {
                    notes.count = 1;
                    notes.pitch[0] = uint8_t(pitch);
                }
                detected(notes, block.timestamp);
            }
        }
    }
}

FLASHMEM void editorDraw() {
    if (!enabled || !appInPatternEditor()) return;
    const unsigned now = millis();
    const unsigned width = appMatrixWidth();
    const unsigned start = (now / 65) % width;
    for (unsigned i = 0; i < 4; ++i)
        appSetPixel((start + i) % width + 1, 1, armed ? green : blue);

    if (armNotice && now - armNoticeAt < 620) {
        appDrawText("SCR", 2, 8, armed ? blue : UI_RED);
    } else if (shown.count && now - detectedAt < 900) {
        constexpr const char *names[] = {"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
        const unsigned midi = shown.pitch[(now / 270) % shown.count];
        char note[8];
        snprintf(note, sizeof(note), "%s%d", names[midi % 12], int(midi / 12) - 1);
        appDrawText(note, 2, 8, UI_YELLOW);
    }
}

ToernApp app = {
    "SCR", "SCRIBE", blue, &mode,
    APP_FLAG_SHOW_IN_APPS_MENU | APP_FLAG_OWN_TOUCH_PADS | APP_FLAG_CUSTOM_TOUCH1 | APP_FLAG_KEEP_PERFORMANCE,
    nullptr, nullptr, enter, nullptr, nullptr, menuDraw, buttons, nullptr, touches,
    nullptr, nullptr, editorLoop, editorDraw
};
TOERN_REGISTER_APP(app);
} // namespace

namespace toern_scribe {
bool gridEnabled() { return enabled; }
bool toggleFromFn() {
    if (!enabled) return false;
    armed = !armed;
    armNotice = true;
    armNoticeAt = millis();
    resetNotes();
    return true;
}
}
#endif
