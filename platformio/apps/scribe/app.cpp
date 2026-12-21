#include "toern_apps_config.h"

#if TOERN_APP_SCRIBE
#include "toern_app_api.h"
#include "apps/tune/engine.h"
#include "capture.h"
#include "chords.h"
#include "clock.h"
#include "quantize.h"
#include <cstdio>

namespace {
using namespace toern_scribe;

enum Option { Active, Source, Overwrite, Chords, Scale, Root, OptionCount };
constexpr int limits[] = {1, 1, 1, 1, toern_music_scales::ScaleCount, 11};
constexpr const char *labels[] = {"SCR", "TYPE", "OVWR", "CHRD", "QNT", "ROOT"};
Mode mode = {
    "SCR", {0, 0, 0, 0}, {0, 0, 1, OptionCount - 1}, {0, 0, 0, 0},
    {0, 0, 0x20ddae, 0x20dd54}
};
DMAMEM toern_tune::Engine mono;
DMAMEM ChordDetector poly;
bool armed, listening, wasPlaying, backHeld;
int option = Active;
int settings[OptionCount]{};
PitchQuantizer quantizer;
constexpr const char *noteNames[] = {"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
constexpr const char *scaleNames[] = {"OFF","MAJ","MIN","HRM","DOR","PEN","BLU"};
static_assert(sizeof(scaleNames) / sizeof(*scaleNames) == toern_music_scales::ScaleCount + 1,
              "Every scale has a display label");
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
    releaseNotes();
}

void selectOption(int next) {
    option = next;
    appSetEncoderRange(2, 0, limits[option], settings[option]);
}

void syncOptions() {
    const int next = appGetEncoder(3);
    if (next != option) {
        selectOption(next);
        return;
    }
    const int value = appGetEncoder(2);
    if (value == settings[option]) return;
    settings[option] = value;
    if (option == Active) armed = false;
    if (option == Scale || option == Root) quantizer.configure(settings[Scale], settings[Root]);
}

FLASHMEM void enter() {
    backHeld = true;
    appSetEncoder(3, Active);
    selectOption(Active);
    frame = 100;
}

FLASHMEM void menuDraw() {
    if (frame < 45) return;
    frame = 0;
    const int value = settings[option];
    const char *text = value ? "ON" : "OFF";
    if (option == Source) text = value ? "INST" : "VOX";
    if (option == Scale) text = scaleNames[value];
    if (option == Root) text = noteNames[value];
    drawOption(labels[option], text, option, OptionCount, option == Source || option == Root || value);
}

FLASHMEM void buttons(const uint8_t states[4]) {
    syncOptions();
    if (states[3] == 1) {
        appExitToDraw();
    } else if (states[2] == 1) {
        appSetEncoder(2, (settings[option] + 1) % (limits[option] + 1));
        syncOptions();
    }
}

FLASHMEM void touches() {
    const bool back = appReadTouch(0);
    if (back && !backHeld) {
        syncOptions();
        appSyncTouch(0, true);
        appExitToDraw();
    }
    backHeld = back;
}

void detected(const Notes &notes, uint32_t timestamp) {
    const Notes snapped = quantizer.snap(notes);
    if (!(snapped == candidate)) {
        candidate = snapped;
        confirmations = 0;
        candidateAt = timestamp;
    }
    const bool vocal = !settings[Source] && !settings[Chords];
    unsigned required = 2;
    if (vocal && candidate.count) {
        // A held vowel can straddle two notes for several vibrato cycles.
        const bool neighbor = stable.count && std::abs(int(candidate.pitch[0]) - stable.pitch[0]) <= 2;
        required = neighbor ? 9 : 3;
    }
    // A return to the held pitch needs no new attack confirmation.
    if (candidate == stable) required = 1;
    if (confirmations < required) ++confirmations;
    if (confirmations < required) return;
    if (candidate.count) {
        shown = candidate;
        detectedAt = millis();
    }
    const uint32_t latency = settings[Chords] ? 46000 : (settings[Source] ? 9000 : 23000);
    if (candidate == stable) {
        if (armed && wasPlaying && candidate.count && (settings[Chords] || mono.measuredPitch()))
            sustainNotes(grid, voice, candidate.pitch, candidate.count, timestamp - latency, settings[Overwrite]);
        return;
    }

    Notes attack;
    for (unsigned i = 0; i < candidate.count; ++i) {
        if (std::find(stable.pitch, stable.pitch + stable.count, candidate.pitch[i]) == stable.pitch + stable.count)
            attack.pitch[attack.count++] = candidate.pitch[i];
    }
    stable = candidate;
    if (!candidate.count) {
        releaseNotes();
        return;
    }
    if (armed && wasPlaying)
        sustainNotes(grid, voice, candidate.pitch, candidate.count, candidateAt - latency, settings[Overwrite]);
    if (attack.count) {
        const uint32_t onset = inputOnset.take(candidateAt, latency);
        if (armed && wasPlaying) {
            const Notes &recorded = settings[Overwrite] ? candidate : attack;
            writeNotes(grid, voice, recorded.pitch, recorded.count, onset, settings[Overwrite]);
        }
    }
}

FLASHMEM void editorLoop() {
    const bool listen = settings[Active] && appInPatternEditor() && inputAvailable();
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
        if (settings[Chords]) {
            if (poly.process(block.samples, AUDIO_BLOCK_SAMPLES, AUDIO_SAMPLE_RATE_EXACT, notes))
                detected(notes, block.timestamp);
        } else {
            const bool instrument = settings[Source];
            int pitch = mono.recognize(block.samples, AUDIO_BLOCK_SAMPLES, AUDIO_SAMPLE_RATE_EXACT, instrument);
            if ((monoSamples += AUDIO_BLOCK_SAMPLES) >= (instrument ? 256u : 512u)) {
                monoSamples = 0;
                if (!instrument && pitch >= 0 && stable.count &&
                    std::fabs(mono.inputPitch() - stable.pitch[0]) < .72f)
                    pitch = stable.pitch[0];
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
    if (!settings[Active] || !appInPatternEditor()) return;
    const unsigned now = millis();
    const unsigned width = appMatrixWidth();
    const unsigned start = (now / 65) % width;
    for (unsigned i = 0; i < 4; ++i)
        appSetPixel((start + i) % width + 1, 1, armed ? green : blue);

    if (armNotice && now - armNoticeAt < 620) {
        appDrawText("SCR", 2, 8, armed ? blue : UI_RED);
    } else if (shown.count && now - detectedAt < 900) {
        const unsigned midi = shown.pitch[(now / 270) % shown.count];
        char note[8];
        snprintf(note, sizeof(note), "%s%d", noteNames[midi % 12], int(midi / 12) - 1);
        appDrawText(note, 2, 8, UI_YELLOW);
    }
}

ToernApp app = {
    "SCR", "SCRIBE", blue, &mode,
    APP_FLAG_SHOW_IN_APPS_MENU | APP_FLAG_OWN_TOUCH_PADS | APP_FLAG_CUSTOM_TOUCH1 | APP_FLAG_KEEP_PERFORMANCE,
    nullptr, nullptr, enter, nullptr, syncOptions, menuDraw, buttons, nullptr, touches,
    nullptr, nullptr, editorLoop, editorDraw
};
TOERN_REGISTER_APP(app);
} // namespace

namespace toern_scribe {
bool gridEnabled() { return settings[Active]; }
bool toggleFromFn() {
    if (!settings[Active]) return false;
    armed = !armed;
    armNotice = true;
    armNoticeAt = millis();
    resetNotes();
    return true;
}
}
#endif
