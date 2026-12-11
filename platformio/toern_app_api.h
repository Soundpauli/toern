#pragma once

// =============================================================================
// Toern Single-File .ino App API
// =============================================================================
// Drop any `toern_app_<name>.ino` file into `platformio/` that defines a
// `ToernApp` struct and calls `TOERN_REGISTER_APP(myApp);` at file scope.
// It will automatically appear in the APPS menu and plug into Toern's audio,
// LED matrix, encoders, touch pads, sample browser, and filter screens.
// =============================================================================

#include <Arduino.h>
#include <FastLED.h>
#include "toern_apps_config.h"

struct Mode;
extern Mode appsLauncherMode;

// Capability flags for ToernApp::flags (combine with |)
enum ToernAppFlags : uint16_t {
  APP_FLAG_NONE                = 0,
  // Owns the entire foreground loop() (suspends sequencer, MIDI clock, SD server).
  APP_FLAG_EXCLUSIVE_LOOP      = 1u << 0,
  // Pauses the sequencer when enabled and blocks sequencer play/MIDI transport.
  APP_FLAG_PAUSE_SEQUENCER     = 1u << 1,
  // Acts as the home screen while enabled (returning from Sample Browser/Filter comes back here).
  APP_FLAG_STAY_HOME           = 1u << 2,
  // Touch pads 0..4 belong to the app (disables FN modifier and sequencer touch shortcuts).
  APP_FLAG_OWN_TOUCH_PADS      = 1u << 3,
  // Allows opening Sample Browser / Filter screens even when child lock is enabled.
  APP_FLAG_ALLOW_CHILD_SCREENS = 1u << 4,
  // Mutes the main sequencer stereo mix bus while foreground (e.g. standalone WAV player).
  APP_FLAG_MUTE_MAIN_BUS       = 1u << 5,
  // Show in the APPS browser menu (set for all user/LLM apps).
  APP_FLAG_SHOW_IN_APPS_MENU   = 1u << 6,
  // Runs onBackgroundLoop() every loop() tick even while another screen is active (e.g. Launchpad).
  APP_FLAG_BACKGROUND_SERVICE  = 1u << 7
};

struct ToernApp {
  const char *id;         // Short 4-char identifier, e.g. "TCHY", "BACK", "DRUM"
  const char *menuLabel;  // 4-char label shown in APPS menu
  CRGB accentColor;       // Theme color in APPS menu
  Mode *mode;             // App's Mode struct (encoder min/max/pos/knob colors)
  uint16_t flags;         // Bitmask of ToernAppFlags

  // Optional lifecycle & I/O callbacks (leave nullptr if unused)
  void (*onLaunch)();                                    // Optional custom launch action (overrides default switchMode)
  void (*onEnable)(bool enabled);                        // Home/persistent apps: enabled/disabled
  void (*onEnter)();                                     // Called when switching into this app
  void (*onExit)();                                      // Called when leaving this app
  void (*onLoop)();                                      // Called each loop() tick while foreground
  void (*onDraw)();                                      // Called to render LEDs & read encoders
  void (*onButtons)(const uint8_t states[4]);            // Encoder button events (1=short, 2=long, 9=release)
  bool (*onConsumeButton)(const uint8_t states[4]);      // Return true to swallow entry-hold release
  void (*onTouches)();                                   // Poll touch pads 0..4 while foreground
  bool (*onAllowFastRecordHold)(int encoderIndex);       // Return true if holding encoderIndex arms fast-rec
  void (*onBackgroundLoop)();                            // Background service tick (when APP_FLAG_BACKGROUND_SERVICE is set)
};

// --- Registry & core dispatch (implemented in toern_apps.ino) ---
bool toernRegisterApp(ToernApp *app);
int toernAppCount();
ToernApp *toernAppAt(int index);
ToernApp *toernFindAppById(const char *id);
ToernApp *toernFindAppByMode(const Mode *m);
ToernApp *toernActiveApp();
ToernApp *toernHomeApp();
bool toernAppHasFlag(uint16_t flag);
bool toernAppIsExclusive();
bool toernAppPausesSequencer();
bool toernAppOwnsTouchPads();
bool toernAppAllowsChildScreens();
bool toernAppMutesMainBus();
void toernAppServiceBackground();
void toernLaunchApp(ToernApp *app);
void toernLaunchAppById(const char *id);
void toernSetHomeApp(ToernApp *app, bool enabled);
void toernExitCurrentAppToMenu();

// Auto-registration helper: place `TOERN_REGISTER_APP(myApp);` in your app_*.ino
struct ToernAppRegistrar {
  ToernAppRegistrar(ToernApp *app) { toernRegisterApp(app); }
};
#define TOERN_APP_CONCAT_INNER(a, b) a##b
#define TOERN_APP_CONCAT(a, b) TOERN_APP_CONCAT_INNER(a, b)
#define TOERN_REGISTER_APP(appVar) \
  static ToernAppRegistrar TOERN_APP_CONCAT(_toernAppReg_, appVar)(&(appVar))

// =============================================================================
// Beginner-Friendly App API (thin wrappers over Toern core)
// =============================================================================

// --- LED Matrix ---
void appClearLeds();
void appSetPixel(int x, int y, CRGB color);
void appDrawText(const char *text, int x, int y, CRGB color);
void appShowLeds();
int appMatrixWidth();
int appMatrixHeight();

// --- Touch Pads (0..4) ---
bool appReadTouch(int pad);

// --- Encoders (0..3) ---
int appGetEncoder(int enc);
void appSetEncoder(int enc, int value);
void appSetEncoderColor(int enc, uint32_t rgb);

// --- Audio & Voices (1..8 = samples, 11 = poly synth, 13..14 = mono synths) ---
void appPlayVoice(int voice, int pitch, int velocity = 100);
void appStopVoice(int voice);
void appSetVoiceVolume(int voice, int vol);
void appSetVoiceFilter(int voice, int filterType, int value);

// --- Built-in Toern Screens ---
void appOpenSampleBrowser(int voice);
void appOpenFilterScreen(int voice);
void appExitToMenu();
void appExitToDraw();
void appStartFastRecord(int voice);
void appStopFastRecord();

// --- Sequencer, Transport, Song & Generation ---
bool appIsPlaying();
void appPlay(bool fromStart = true);
void appPause();
void appSetSongMode(bool enabled);
void appSetSongStep(int pos0Based, uint8_t pattern);
uint8_t appGetSongStep(int pos0Based);
void appGenerateSong();
bool appToggleAutogen();
void appStopAutogen();
bool appIsAutogenActive();
void appOpenModeSetting(int settingId);
