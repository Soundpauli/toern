#include "toern_app_api.h"

#ifndef TOERN_APP_FIREWORK
#define TOERN_APP_FIREWORK 0
#endif

#if TOERN_APP_FIREWORK

void fireworkPlot(int x, int y, uint8_t r, uint8_t g, uint8_t b) {
  appSetPixel(x, y, CRGB(r, g, b));
}

void fireworkBang(int voice, int velocity) {
  if (voice < 1 || voice > 8) return;
  if (appVoiceDisabled(voice)) return;
  if (appScratchRecordActive()) return;
  appTriggerVoice(voice, appVoicePitchRow(voice), velocity);
}

int fireworkRandom(int limit) {
  if (limit <= 1) return 0;
  return (int)random(limit);
}

#include "firework_engine.ino.h"

static Mode fireworkMode = {
  "FWRK", {1, 1, 0, 0}, {16, 2, 0, 0}, {5, 1, 0, 0},
  {0xFFB000, 0xFF5000, 0, 0xFFFFFF}
};
static bool fireworkEntryHeld = true;
extern unsigned int RefreshTime;
// FastLEDshow presents only after more than RefreshTime ms. 15 lets a 16 ms frame through.
static const unsigned int kFireworkRefreshMs = 15;
static const unsigned int kUiRefreshMs = 33;

static void fireworkSyncControls() {
  fireworkSetControls(appGetEncoder(0), appGetEncoder(1));
}

static int fireworkChopCount = -1;
static uint32_t fireworkChopShownAt = 0;

static void fireworkFinishTake() {
  if (!appScratchRecordReady()) return;
  fireworkChopCount = appChopScratchToVoices();
  fireworkChopShownAt = millis();
  appSetEncoder(0, fwRate);
  appSetEncoder(1, fwSalvo);
}

static void enterFirework() {
  fireworkChopCount = -1;
  fireworkEntryHeld = true;
  RefreshTime = kFireworkRefreshMs;
  fireworkSetMatrix(appMatrixWidth(), appMatrixHeight());
  fireworkReset();
  appSetEncoder(0, fwRate);
  appSetEncoder(1, fwSalvo);
  fireworkSyncControls();
}

static FLASHMEM void drawFirework() {
  static elapsedMillis frame;
  if (frame < 16) return;
  frame = 0;
  fireworkFinishTake();
  if (fireworkChopCount >= 0 && millis() - fireworkChopShownAt < 900) {
    appClearLeds();
    char label[4];
    label[0] = (char)('0' + (fireworkChopCount > 9 ? 9 : fireworkChopCount));
    label[1] = 0;
    appDrawText(label, 14, 8, CRGB(255, 180, 40));
    appShowLeds();
    return;
  }
  fireworkChopCount = -1;
  fireworkSyncControls();
  fireworkSetMatrix(appMatrixWidth(), appMatrixHeight());
  appClearLeds();
  fireworkTick();
  fireworkDraw();
  appShowLeds();
}

static void fireworkButtons(const uint8_t states[4]) {
  if (fireworkEntryHeld) {
    bool held = false;
    for (int enc = 0; enc < 4; ++enc) held |= appButtonHeld(enc) || states[enc] != 0;
    if (!held) fireworkEntryHeld = false;
    return;
  }
  fireworkFinishTake();
  if (appScratchRecordActive()) {
    if (states[0] == 1) appStopScratchRecord();
    if (states[3] == 1 || states[3] == 2) {
      appCancelScratchRecord();
      appExitToApps();
    }
    return;
  }
  if (states[0] == 1) {
    appStartScratchRecord();
    return;
  }
  if (states[3] == 1 || states[3] == 2) appExitToApps();
}

static void exitFirework() {
  appCancelScratchRecord();
  fireworkReset();
  RefreshTime = kUiRefreshMs;
}

static ToernApp fireworkApp = {
  "FWRK", "FIREWORK", CRGB(255, 140, 0), &fireworkMode,
  APP_FLAG_PAUSE_SEQUENCER | APP_FLAG_STAY_HOME | APP_FLAG_SHOW_IN_APPS_MENU,
  nullptr, nullptr, enterFirework, exitFirework, nullptr, drawFirework, fireworkButtons,
  nullptr, nullptr, nullptr, nullptr
};

TOERN_REGISTER_APP(fireworkApp);
#endif
