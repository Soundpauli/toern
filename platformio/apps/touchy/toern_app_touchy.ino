// Five-pad instrument. Sample playback, loading, filters and voice gain all use
// the existing paths; only this screen and its input mapping are new.
// Uses framework voice, recording, LED and input primitives.
#include "toern_app_api.h"
static void syncTouchyEncoders();
static void setTouchyEnabled(bool enabled);

#if TOERN_APP_TCHY
#include "touchy_display.ino.h"
static bool touchyEnabled=false;
Mode touchyMode = { "TOUCHYCAT", { 0, 1, 0, 0 }, { 48, 127, 32, 32 }, { 24, 100, 0, 0 }, { 0x7F2020, 0x7F5510, 0x207F40, 0x20407F } };
static const CRGB touchyPadColors[5] = {
  CRGB(255, 64, 64), CRGB(255, 170, 32), CRGB(64, 255, 128),
  CRGB(64, 128, 255), CRGB(220, 64, 255)
};
static uint8_t touchyLastVoice = 1;
static uint8_t touchyVelocity[6] = {APP_DEFAULT_VELOCITY,APP_DEFAULT_VELOCITY,APP_DEFAULT_VELOCITY,APP_DEFAULT_VELOCITY,APP_DEFAULT_VELOCITY,APP_DEFAULT_VELOCITY};
static unsigned int touchySavedVolume[6];
static bool touchyRecordHeld = false;
static bool touchyPrevious[5] = {};

void onTouchyModeEnter() {
  // A held FN/exit pad must be released before it can play a TOUCHY voice.
  for (int pad=0;pad<5;pad++) touchyPrevious[pad] = appReadTouch(pad);
}

static void syncTouchyEncoders() {
  const int ch = touchyLastVoice;
  appSelectVoice(ch);
  const int values[4] = {appGetVoiceFilter(ch,OCTAVE), touchyVelocity[ch],
    appGetVoiceFilter(ch,REVERB), appGetVoiceFilter(ch,LOWCUT)};
  for (int i=0; i<4; i++) {
    appSetEncoder(i,values[i]);
  }
}

static bool touchyTintActive = false;
static int8_t touchyEntryHeldEncoder = -1;

bool consumeTouchyEntryHold(const uint8_t states[4]) {
  if (touchyEntryHeldEncoder < 0) return false;
  if (states[touchyEntryHeldEncoder] == 0) { touchyEntryHeldEncoder = -1; return false; }
  return true; // The hold that opened a screen must not activate that screen.
}

FLASHMEM static void setTouchyEnabled(bool enabled) {
  if (enabled == touchyEnabled) return;
  if (enabled && appIsPlaying()) appPause();
  if (enabled) appCancelTransportStart();
  for (int ch=1; ch<=5; ch++) {
    if (enabled) touchySavedVolume[ch] = appGetVoiceVolume(ch);
    appSetVoiceVolume(ch,enabled ? 16 : touchySavedVolume[ch]);
  }
  touchyEnabled = enabled;
  extern ToernApp touchyApp;
  if (enabled && toernHomeApp() != &touchyApp) toernSetHomeApp(&touchyApp, true);
  else if (!enabled && toernHomeApp() == &touchyApp) toernSetHomeApp(&touchyApp, false);
}

static void selectTouchyVoice(uint8_t voice) {
  appSelectVoice(voice);
  syncTouchyEncoders();
}

FLASHMEM void checkTouchyTouches() {
  for (int i = 0; i < 5; i++) {
    const bool held = appReadTouch(i);
    if (held && !touchyPrevious[i]) {
      touchyLastVoice = i + 1;
      touchyTintActive = true;
      selectTouchyVoice(touchyLastVoice);
      appNoteActivity();
      appSetVoiceVolume(touchyLastVoice,16);
      appPlayVoice(touchyLastVoice,appVoicePitchRow(touchyLastVoice),touchyVelocity[touchyLastVoice]);
    }
    touchyPrevious[i] = held;
    appSyncTouch(i,held);
  }
}

FLASHMEM void handleTouchyButtons(const uint8_t states[4]) {
  if (touchyRecordHeld) {
    if (states[0] == 9 || !appButtonHeld(0)) {
      touchyRecordHeld = false;
      appStopFastRecord();
    }
    return;
  }
  for (int i = 0; i < 4; i++) {
    if (states[i] == 1 || (states[i] == 2 && !appButtonWas(i,2))) {
      if (states[i] == 2 && (i == 2 || i == 3)) touchyEntryHeldEncoder = i;
      if (states[i] == 2 && i == 3) {

        appExitToApps();
      } else if (states[i] == 2 && i == 0) {
        selectTouchyVoice(touchyLastVoice);
        touchyRecordHeld = true;
        appStartFastRecord(touchyLastVoice);
      } else if (states[i] == 2 && i == 2) {
        selectTouchyVoice(touchyLastVoice);
        appOpenFilterScreen(touchyLastVoice);
      } else if (states[i] == 1 || i == 0) {
        // Browser selection must not change the last pad-selected voice.
        appOpenSampleBrowser(i+1);
      }
      return;
    }
  }
}

FLASHMEM void showTouchyMode() {
  const int ch = touchyLastVoice;
  const FilterType types[4] = {OCTAVE, OCTAVE, REVERB, LOWCUT};
  for (int voice=1; voice<=5; voice++) {
    if (appGetVoiceVolume(voice)!=16) appSetVoiceVolume(voice,16);
  }
  for (int i=0; i<4; i++) {
    const int value = constrain((int)touchyMode.pos[i], (int)touchyMode.minValues[i], (int)touchyMode.maxValues[i]);
    if (i == 1) { touchyVelocity[ch] = value; continue; }
    if (i == 2 && (ch == 3 || ch == 5)) continue;
    appSetVoiceFilter(ch,types[i],value);
  }
  static elapsedMillis frame;
  if (frame < 33) return;
  frame = 0;
  appClearLeds();
  const unsigned long now = millis();
  CRGB tint(170,62,105);
  if (touchyTintActive) {
    const CRGB pad = touchyPadColors[touchyLastVoice - 1];
    tint = CRGB(pad.r * 3 / 5, pad.g * 3 / 5, pad.b * 3 / 5);
  }
  drawTouchyCatFrame(now,tint);
  appShowLeds();
}

// --- Register TCHY as a ToernApp ---
static void touchyAppEnter() {
  onTouchyModeEnter();
  syncTouchyEncoders();
}

static bool touchyAllowFastRecHold(int enc) {
  return enc == 0;
}

ToernApp touchyApp = {
  "TCHY",
  "TOUCHYCAT",
  CRGB(255, 110, 180),
  &touchyMode,
  APP_FLAG_PAUSE_SEQUENCER | APP_FLAG_STAY_HOME | APP_FLAG_OWN_TOUCH_PADS
      | APP_FLAG_ALLOW_CHILD_SCREENS | APP_FLAG_SHOW_IN_APPS_MENU | APP_FLAG_CUSTOM_TOUCH1,
  nullptr,
  setTouchyEnabled,
  touchyAppEnter,
  nullptr,
  nullptr,
  showTouchyMode,
  handleTouchyButtons,
  consumeTouchyEntryHold,
  checkTouchyTouches,
  touchyAllowFastRecHold,
  nullptr
};

static bool touchyRestoreEnabled=false,touchyRestoreHasVolumes=false;
static uint8_t touchyRestoreVolumes[5]={};
static void saveTouchyPreferences(uint8_t *b){
  b[0]=touchyEnabled;b[1]=touchyLastVoice;
  for(unsigned ch=1;ch<=5;++ch){b[ch+1]=touchyVelocity[ch];b[ch+6]=touchyEnabled?touchySavedVolume[ch]:0;}
}
static void loadTouchyPreferences(const uint8_t *b){
  touchyRestoreEnabled=b&&b[0]==1;touchyRestoreHasVolumes=b;
  touchyLastVoice=b&&b[1]>=1&&b[1]<=5?b[1]:1;
  for(unsigned ch=1;ch<=5;++ch){touchyVelocity[ch]=b&&b[ch+1]>=1&&b[ch+1]<=127?b[ch+1]:APP_DEFAULT_VELOCITY;touchyRestoreVolumes[ch-1]=b&&b[ch+6]<=16?b[ch+6]:16;}
}
static void readyTouchyPreferences(){
  if(touchyEnabled)setTouchyEnabled(false);
  if(touchyRestoreEnabled){
    if(touchyRestoreHasVolumes)for(unsigned ch=1;ch<=5;++ch)appSetVoiceVolume(ch,touchyRestoreVolumes[ch-1]);
    toernLaunchApp(&touchyApp);
  }
}
TOERN_APP_PREFERENCES(touchyApp,1,12,saveTouchyPreferences,loadTouchyPreferences,readyTouchyPreferences,nullptr);

TOERN_REGISTER_APP(touchyApp);
#endif
