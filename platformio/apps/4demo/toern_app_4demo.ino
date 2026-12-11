#include "toern_app_api.h"

#if TOERN_APP_4DEMO
static Mode fourDemoMode = {
  "4Demo", {0,0,0,0}, {0,0,0,0}, {0,0,0,0}, {0,0,0,0x0000FF}
};
static bool fourDemoTouchHeld = false, fourDemoEntryHeld = true;

static void enterFourDemo() {
  if (appIsPlaying()) appPause();
  // Touch indices are zero-based: touch 4 is pad 3.
  fourDemoTouchHeld = appReadTouch(3);
  fourDemoEntryHeld = true;
}

static void fourDemoTouches() {
  const bool held = appReadTouch(3);
  if (held && !fourDemoTouchHeld) {
    // Voice pitch arguments are grid rows; channel 13's home row is C4.
    appPlayVoice(13, appVoicePitchRow(13), 127);
  }
  fourDemoTouchHeld = held;
  appSyncTouch(3, held);
}

static void drawFourDemo() {
  static elapsedMillis frame;
  if (frame < 33) return;
  frame = 0;
  appClearLeds();
  appDrawText("4Demo", 2, 10, UI_CYAN);
  appDrawText("13C4", 1, 3, fourDemoTouchHeld ? UI_GREEN : UI_WHITE);
  appDrawIndicator('L', 'X', 4);
  appShowLeds();
}

static void fourDemoButtons(const uint8_t states[4]) {
  if (fourDemoEntryHeld) {
    bool held = false;
    for (int enc = 0; enc < 4; ++enc) held |= appButtonHeld(enc) || states[enc] != 0;
    if (!held) fourDemoEntryHeld = false;
    return;
  }
  if (states[3] == 1 || states[3] == 2) appExitToApps();
}

static ToernApp fourDemoApp = {
  "4DEM", "4Demo", UI_CYAN, &fourDemoMode,
  APP_FLAG_SHOW_IN_APPS_MENU | APP_FLAG_OWN_TOUCH_PADS | APP_FLAG_PAUSE_SEQUENCER,
  nullptr, nullptr, enterFourDemo, nullptr, nullptr, drawFourDemo, fourDemoButtons,
  nullptr, fourDemoTouches, nullptr, nullptr
};
TOERN_REGISTER_APP(fourDemoApp);
#endif
