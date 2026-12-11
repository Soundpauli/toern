#include "toern_app_api.h"

#if TOERN_APP_4DEMO
static Mode fourDemoMode = {
  "DEMO-BTN", {0,0,0,0}, {0,0,1,0}, {0,0,0,0}, {0,0,0x00FF00,0x0000FF}
};
static bool fourDemoEnabled = false;
static uint32_t fourDemoReadyAfter=0;
static bool fourDemoTouchHeld = false, fourDemoEntryHeld = true;

static void enterFourDemo() {
  appSetEncoder(2, fourDemoEnabled ? 1 : 0);
  // Touch indices are zero-based: touch 4 is pad 3.
  fourDemoTouchHeld = appReadTouch(3);
  fourDemoEntryHeld = true;
}

static bool fourDemoRunsHere() {
  const ToernApp *active = toernActiveApp();
  return fourDemoEnabled && (!active || active->mode == &fourDemoMode);
}

static uint8_t fourDemoTouchMask() {
  return fourDemoRunsHere() ? (1u << 3) : 0;
}

static void syncFourDemo() {
  const bool enabled = appGetEncoder(2) != 0;
  if (enabled == fourDemoEnabled) return;
  fourDemoEnabled = enabled;
  fourDemoTouchHeld = appReadTouch(3);
}

static void fourDemoTouches() {
  const bool held = appReadTouch(3);
  if (fourDemoRunsHere() && int32_t(millis()-fourDemoReadyAfter)>=0 && held && !fourDemoTouchHeld) {
    // Voice pitch arguments are grid rows; channel 13's home row is C4.
    appTriggerVoice(13, appVoicePitchRow(13), 127);
  }
  fourDemoTouchHeld = held;
}

static void drawFourDemo() {
  static elapsedMillis frame;
  if (frame < 33) return;
  frame = 0;
  syncFourDemo();
  appClearLeds();
  appDrawText("DEMO-BTN", 2, 10, UI_CYAN);
  appDrawText(fourDemoEnabled ? "ON" : "OFF", 2, 3, fourDemoEnabled ? UI_GREEN : UI_RED);
  appDrawIndicator('L', fourDemoEnabled ? 'G' : 'R', 3);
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
  if (states[2] == 1) {
    appSetEncoder(2, fourDemoEnabled ? 0 : 1);
    syncFourDemo();
  } else if (states[3] == 1 || states[3] == 2) appExitToApps();
}

static ToernApp fourDemoApp = {
  "4DEM", "DEMO-BTN", UI_CYAN, &fourDemoMode,
  APP_FLAG_SHOW_IN_APPS_MENU | APP_FLAG_OWN_TOUCH_PADS |
    APP_FLAG_BACKGROUND_SERVICE | APP_FLAG_KEEP_PERFORMANCE,
  nullptr, nullptr, enterFourDemo, nullptr, nullptr, drawFourDemo, fourDemoButtons,
  nullptr, fourDemoTouches, nullptr, fourDemoTouches,
  nullptr, nullptr, nullptr, nullptr, fourDemoTouchMask, nullptr, 32767
};

static void saveFourDemoPreferences(uint8_t *b){b[0]=fourDemoEnabled;}
static void loadFourDemoPreferences(const uint8_t *b){fourDemoEnabled=b&&b[0]==1;fourDemoTouchHeld=true;}
static void readyFourDemoPreferences(){fourDemoReadyAfter=millis()+50;(void)appReadTouch(3);fourDemoTouchHeld=true;if(toernActiveApp()==&fourDemoApp)enterFourDemo();}
TOERN_APP_PREFERENCES(fourDemoApp,1,1,saveFourDemoPreferences,loadFourDemoPreferences,readyFourDemoPreferences,nullptr);

TOERN_REGISTER_APP(fourDemoApp);
#endif
