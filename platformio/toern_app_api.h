#pragma once

// =============================================================================
// Toern Standalone App API
// =============================================================================
// Drop a folder under `platformio/apps/<name>/` with `toern_app_<name>.ino`
// that defines a `ToernApp` struct and calls `TOERN_REGISTER_APP(myApp);`
// at file scope. Add an `app.cpp` beside it that includes the .ino. App modules
// compile separately via `apps/**/*.cpp`; the core never includes app sources.
// It will automatically appear in the APPS menu and plug into Toern's audio,
// LED matrix, encoders, touch pads, sample browser, and filter screens.
// =============================================================================

#include <Arduino.h>
#include <FastLED.h>
#include "toern_app_palette.h"
#include "toern_apps_config.h"
#include "toern_app_types.h"
#include "src/toern_note_store.h"
#include "toern_app_performance.h"
#include "src/toern_app_preferences.h"
#include "toern_control_input.h"
#include "toern_usb_midi_host.h"

struct ToernAppPreferences {
  uint8_t version;
  uint16_t size;
  void (*save)(uint8_t *bytes);          // Pure, fixed-size serialization; no IO
  void (*load)(const uint8_t *bytes);    // nullptr means factory defaults; no hardware IO
  void (*ready)();                      // Apply after kit/audio initialization or SETS load
  bool (*busy)() = nullptr;             // App audio/SD activity that defers EEPROM/SD writes
};

struct Mode {
  const char *name;
  unsigned int minValues[4];
  unsigned int maxValues[4];
  unsigned int pos[4];
  uint32_t knobcolor[4];
};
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
  APP_FLAG_BACKGROUND_SERVICE  = 1u << 7,
  // Settings/editor for the currently running performance provider.
  APP_FLAG_KEEP_PERFORMANCE    = 1u << 8,
  // App supplies its own touch-1 action instead of the default exit to APPS.
  APP_FLAG_CUSTOM_TOUCH1       = 1u << 9
};

struct ToernPlayheadHit {
  uint8_t column, row, voice;
};

struct ToernApp {
  const char *id;         // Stable 1..4-char storage/registry ID
  const char *menuLabel;  // Display label shown in APPS; clipped to panel width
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
  void (*onTouches)();                                   // Foreground pads; touch 1 exits unless CUSTOM_TOUCH1
  bool (*onAllowFastRecordHold)(int encoderIndex);       // Return true if holding encoderIndex arms fast-rec
  void (*onBackgroundLoop)();                            // Background service tick (when APP_FLAG_BACKGROUND_SERVICE is set)
  // Optional shared-editor overlays. Apps own their state, drawing and policy.
  void (*onEditorLoop)() = nullptr;                      // Loop tick; check editor context, reset when inactive
  void (*onEditorDraw)() = nullptr;                      // Draw overlay into the editor frame; do not flush
  void (*onPlayheadDraw)(unsigned column, unsigned page, const ToernPlayheadHit *hits, uint8_t count) = nullptr;
  void (*onSettingsLoaded)() = nullptr;                  // Reload app-owned preferences after boot/preset restore
  // Background input overlay: bit 0..4 reserves that pad from stock actions.
  // Return a mask from app state/context only; do not poll inputs in this callback.
  uint8_t (*onTouchMask)() = nullptr;
  const ToernAppPreferences *preferences = nullptr;
  int16_t menuOrder = 0;  // APPS only: lower values first, ties keep registration order
  // Bounded control transport polling, before hardware input, even in exclusive apps.
  void (*onInputLoop)() = nullptr;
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
bool toernAppClaimsTouch(int pad);
bool toernAppAllowsChildScreens();
bool toernAppMutesMainBus();
void toernAppServiceBackground();
void toernAppServiceInput();
bool toernAppCapturePreferences(toern_app_preferences::Store &store);
void toernAppRestorePreferences(const toern_app_preferences::Store &store);
void toernAppPreferencesReady();
bool toernAppPreferencesBusy();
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

struct ToernAppPreferencesRegistrar {
  ToernAppPreferencesRegistrar(ToernApp &app,const ToernAppPreferences &prefs) { app.preferences=&prefs; }
};
#define TOERN_APP_PREFERENCES(appVar, version, size, save, load, ready, busy) \
  static const ToernAppPreferences TOERN_APP_CONCAT(appVar, _preferences)={version,size,save,load,ready,busy}; \
  static ToernAppPreferencesRegistrar TOERN_APP_CONCAT(appVar, _preferencesReg)(appVar,TOERN_APP_CONCAT(appVar, _preferences))

// =============================================================================
// Beginner-Friendly App API (thin wrappers over Toern core)
// =============================================================================

// --- LED Matrix ---
void appClearLeds();
void appSetPixel(int x, int y, CRGB color);
void appDrawText(const char *text, int x, int y, CRGB color);
// Draw only the intro's two dim waves into the current frame (no logo/flush).
void appDrawIntroWaves(uint32_t elapsedMs);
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
// Audition without changing the selected stock voice or cursor.
void appTriggerVoice(int voice, int pitch, int velocity = 100);
void appStopVoice(int voice);
void appSetVoiceVolume(int voice, int vol);
void appSetVoiceFilter(int voice, int filterType, int value);

// --- Built-in Toern Screens ---
void appOpenSampleBrowser(int voice);
void appOpenFilterScreen(int voice);
void appExitToMenu();
void appExitToApps();
void appExitToDraw();
void appStartFastRecord(int voice);
void appStopFastRecord();
// FIREWORK scratch take: record into the preview slot, then chop onsets onto voices 1-8.
bool appStartScratchRecord();
bool appScratchRecordActive();
bool appScratchRecordReady();
void appStopScratchRecord();
void appCancelScratchRecord();
int appChopScratchToVoices();

// --- Sequencer, transport and arrangement data ---
bool appIsPlaying();
void appPlay(bool fromStart = true);
void appPause();
void appSetSongMode(bool enabled);
void appSetSongStep(int pos0Based, uint8_t pattern);
uint8_t appGetSongStep(int pos0Based);
// --- Basic screen/input/audio services ---
void appSetEncoderRange(int enc, int minimum, int maximum, int value);
bool appButtonHeld(int enc);
bool appButtonWas(int enc, uint8_t state);
void appSyncTouch(int pad, bool held);
void appNoteActivity();
void appPrepareStandaloneAudio();
class AudioStream;
// Connect the app's stereo stream to headphone and USB output; release on exit.
bool appConnectStereoOutput(AudioStream &source);
void appDisconnectStereoOutput(AudioStream &source);
void appDrawIndicator(char size, char color, int encoderNumber);
void appIndicatorPositions(int encoderNumber, int &x1, int &x2, int &x3);
int appGlyphWidth(unsigned char character);
uint8_t appGlyphColumn(unsigned char character, int column);
void appDisableHome();
void appOpenMainMenu();
void appInvalidateGenerationUndo();

// A scoped performance can redirect the working grid without touching bank storage.
// Mutate this view only from a sequencer callback or under StateGuard.
struct ToernPatternAccess {
  NoteGridView &grid;
  unsigned &edit, &page, &cursor, &step, &stepForUI;
  uint16_t &loop;
  int &editorPage;
};
ToernPatternAccess &appPattern();
unsigned appPatternWidth();
float appBpm();
bool appCanPerform();
bool appInPatternEditor();
bool appMuteNext();
void appClearPaint();
void appSyncEditorCursor();
void appRequestRedraw();
void appShowFailure();
void appUpdatePatternLength();
void appProtectPatternEdit(bool protect);
bool appPageMutesEnabled();
void appCopyPageMutes(int fromPage,int toPage);
int appSynthTranspose(int voice);
bool appVoiceDisabled(int voice);
bool appVoiceMuted(int voice,bool forEditor=false);
bool appVoiceFaderMuted(int voice);
void appSetControlVolume(int voice,int volume,int previousVolume);
void appStopVoiceAudio(int voice);
struct ToernVoiceLevel {
  unsigned volume, mute;
  uint8_t lastVolume;
  bool volumeOnReader;
};
ToernVoiceLevel appGetVoiceLevel(int voice);
void appRestoreVoiceLevel(int voice,const ToernVoiceLevel &level);
int appGetVoiceVolume(int voice);
int appGetEditVoiceVolume(int voice);
void appSetEditVoiceVolume(int voice, int volume);
int appGetVoiceFilter(int voice,int filterType);
void appSelectVoice(int voice);
int appVoicePitchRow(int voice);
void appTriggerGridNote(unsigned step, unsigned row, bool allowMuted = false);
bool appImageModeEnabled();
void appSetImageMode(bool enabled);
uint8_t appReadSettingsByte(unsigned offset);            // Existing allocated settings offsets 0..59
void appWriteSettingsByte(unsigned offset, uint8_t value);
CRGB appVoiceColor(int voice);
void appCancelTransportStart();
bool appSongModeActive();
int appSongPosition();
float appMarqueePosition();
bool appButtonsMatch(const uint8_t states[4],uint8_t a,uint8_t b,uint8_t c,uint8_t d);
