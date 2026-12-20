#include "toern_apps_config.h"

#if TOERN_APP_TUNE
#include "toern_app_api.h"
#include "monitor.h"
#include <cstdio>

namespace {
using namespace toern_tune;

constexpr int voices[] = {1, 2, 3, 4, 5, 6, 7, 8, 11, 13, 14};
constexpr const char *notes[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
constexpr unsigned octaveCenter = 2;
Mode tuneMode = {
    "TUNE", {0, 0, 0, 0}, {10, 2 * octaveCenter, 100, 100}, {8, octaveCenter, 100, 100},
    {0x45b7ff, 0x20ddae, 0xf6a137, 0xea5978}
};
InputSource input = InputSource::Mic;
bool backHeld, monitorHeld, viewHeld, inputHeld, playHeld;
bool backToGrid;
bool pitchView;
bool recordingBusy;
unsigned selectedControl;
int lastValues[4]{};
elapsedMillis frame, feedback;

int octaveOffset() { return lastValues[1] - int(octaveCenter); }

void applyControls(bool entering) {
    bool changed = entering;
    for (unsigned i = 0; i < 4; ++i) {
        const int value = appGetEncoder(i);
        if (lastValues[i] == value) continue;
        lastValues[i] = value;
        changed = true;
        selectedControl = i;
        feedback = 0;
    }
    if (!changed) return;
    selectGuide(voices[lastValues[0]]);
    configure(octaveOffset(), lastValues[2], lastValues[3]);
}

void tick() { applyControls(false); }

FLASHMEM void enter() {
    recordingBusy = false;
    backHeld = true;
    monitorHeld = appReadTouch(1);
    viewHeld = appReadTouch(2);
    inputHeld = appReadTouch(3);
    playHeld = appReadTouch(4);
    if (!monitorEnabled()) {
        pitchView = false;
        const int voice = gridVoice();
        for (unsigned i = 0; i < sizeof(voices) / sizeof(voices[0]); ++i) {
            if (voices[i] == voice) {
                appSetEncoder(0, i);
                break;
            }
        }
    }
    for (unsigned i = 0; i < 4; ++i) lastValues[i] = appGetEncoder(i);
    applyControls(true);
    feedback = 1000;
}

FLASHMEM void exit() {
    if (!backToGrid || !monitorEnabled()) stopSession();
}

static void toggleTransport() {
    if (appIsPlaying()) appPause();
    else appPlay();
}

static void togglePitchView() {
    pitchView = !pitchView;
    feedback = 1000;
}

FLASHMEM void buttons(const uint8_t states[4]) {
    if (appButtonsMatch(states, 1, 0, 0, 0)) togglePitchView();
    else if (appButtonsMatch(states, 0, 0, 1, 0)) toggleTransport();
}

FLASHMEM void touches() {
    const bool back = appReadTouch(0), monitor = appReadTouch(1), view = appReadTouch(2);
    const bool source = appReadTouch(3), play = appReadTouch(4);
    if (back && !backHeld) {
        appSyncTouch(0, true);
        backToGrid = true;
        appExitToDraw();
        backToGrid = false;
        return;
    }
    if (monitor && !monitorHeld) {
        recordingBusy = !setMonitor(!monitorEnabled(), input);
        feedback = recordingBusy ? 0 : 1000;
    }
    if (view && !viewHeld) togglePitchView();
    if (source && !inputHeld) {
        const InputSource next = input == InputSource::Mic ? InputSource::Line : InputSource::Mic;
        recordingBusy = monitorEnabled() && !setMonitor(true, next);
        if (!recordingBusy) input = next;
        selectedControl = 4;
        feedback = 0;
    }
    if (play && !playHeld) toggleTransport();
    backHeld = back;
    monitorHeld = monitor;
    viewHeld = view;
    inputHeld = source;
    playHeld = play;
}

bool allowFastRecord(int) { return false; }

static void displayNote(char *text, size_t size, int midi) {
    if (midi < 0 || midi > 127) snprintf(text, size, "--");
    else snprintf(text, size, "%s%d", notes[midi % 12], midi / 12 - 1);
}

FLASHMEM void draw() {
    if (frame < 55) return;
    frame = 0;
    appClearLeds();
    char label[8]{}, value[8]{};
    const Status pitch = status();
    const bool enabled = monitorEnabled();
    CRGB color = enabled ? UI_WHITE : UI_CYAN;
    if (recordingBusy && feedback < 900) {
        snprintf(label, sizeof(label), "REC");
        snprintf(value, sizeof(value), "BUSY");
    } else if (feedback < 900) {
        switch (selectedControl) {
            case 0: snprintf(label, sizeof(label), "GUID"); snprintf(value, sizeof(value), "V%d", voices[lastValues[0]]); break;
            case 1: snprintf(label, sizeof(label), "OCT"); snprintf(value, sizeof(value), octaveOffset() ? "%+d" : "%d", octaveOffset()); break;
            case 2: snprintf(label, sizeof(label), "RATE"); snprintf(value, sizeof(value), "%d", lastValues[2]); break;
            case 3: snprintf(label, sizeof(label), "AMT"); snprintf(value, sizeof(value), "%d", lastValues[3]); break;
            case 4: snprintf(label, sizeof(label), "IN"); snprintf(value, sizeof(value), "%s", input == InputSource::Mic ? "MIC" : "LINE"); break;
        }
    } else if (enabled && pitchView) {
        displayNote(label, sizeof(label), pitch.target);
        displayNote(value, sizeof(value), pitch.detected);
        color = UI_YELLOW;
    } else if (enabled) {
        snprintf(label, sizeof(label), "V%d", voices[lastValues[0]]);
        displayNote(value, sizeof(value), pitch.target);
    } else {
        snprintf(label, sizeof(label), "%s", input == InputSource::Mic ? "MIC" : "LINE");
        snprintf(value, sizeof(value), "OFF");
    }
    appDrawText(label, 1, 11, UI_CYAN);
    appDrawText(value, 1, 5, color);
    if (enabled && pitch.detected >= 0) appSetPixel(13, 2, UI_YELLOW);
    if (enabled && pitch.target >= 0) appSetPixel(15, 2, UI_GREEN);
    appShowLeds();
}

ToernApp app = {
    "TUNE", "TUNE", UI_CYAN, &tuneMode,
    APP_FLAG_SHOW_IN_APPS_MENU | APP_FLAG_OWN_TOUCH_PADS | APP_FLAG_KEEP_PERFORMANCE | APP_FLAG_CUSTOM_TOUCH1,
    nullptr, nullptr, enter, exit, tick, draw, buttons, nullptr, touches, allowFastRecord, nullptr
};
TOERN_REGISTER_APP(app);
} // namespace
#endif
