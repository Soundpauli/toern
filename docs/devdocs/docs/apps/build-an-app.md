---
title: Build an app
description: A complete minimal app, build instructions, lifecycle callbacks, and capability flags.
---

# Build an app

Create an independent module under `platformio/apps/`. Keep its UI, icons, controls, state, and behavior in that folder. Include public framework headers rather than private sketch globals or another app's implementation.

```text
platformio/apps/mypad/
  app.cpp
  toern_app_mypad.ino
  README.md
```

`app.cpp` makes the entry point a normal C++ translation unit. PlatformIO's existing `apps/**/*.cpp` source filter discovers it automatically:

```cpp title="app.cpp"
#include "toern_app_mypad.ino"
```

Unlike the main Arduino sketch, this file does not receive Arduino's generated function prototypes. Define functions before use or declare them in an app-owned header.

## Working example: five sample pads

Encoder 1 sets velocity. Pads 0–4 trigger loaded sample voices 1–5 at their natural pitch. A long press on encoder 4 returns to the APPS list. The app supplies its own label, velocity bar, and last-pad marker. It pauses the sequencer while active and does not change voice volume or filter settings.

```cpp title="toern_app_mypad.ino"
#include "toern_app_api.h"

#ifndef TOERN_APP_MYPAD
#define TOERN_APP_MYPAD 1
#endif

#if TOERN_APP_MYPAD
static Mode myPadMode = {
  "MPAD",
  {1, 0, 0, 0},             // encoder minimums
  {127, 0, 0, 0},           // encoder maximums
  {100, 0, 0, 0},           // initial positions
  {0x00FFFF, 0, 0, 0xFF0000}
};
static bool previousTouch[5] = {};
static int lastPad = 0;

static FLASHMEM void enterPad() {
  // Avoid triggering a pad that was already held when the app opened.
  for (int pad = 0; pad < 5; ++pad)
    previousTouch[pad] = appReadTouch(pad);
}

static FLASHMEM void touchPad() {
  for (int pad = 0; pad < 5; ++pad) {
    const bool held = appReadTouch(pad);
    if (held && !previousTouch[pad]) {
      lastPad = pad;
      const int voice = pad + 1;
      appPlayVoice(voice, appVoicePitchRow(voice), appGetEncoder(0));
    }
    previousTouch[pad] = held;
  }
}

static FLASHMEM void buttonPad(const uint8_t states[4]) {
  if (states[3] == 2) appExitToApps();
}

static FLASHMEM void drawPad() {
  static elapsedMillis frame;
  if (frame < 33) return;
  frame = 0;
  appClearLeds();
  appDrawText("PAD", 2, 10, UI_CYAN);
  const int width = 1 + (appGetEncoder(0) - 1)
      * (appMatrixWidth() - 1) / 126;
  for (int x = 1; x <= width; ++x) appSetPixel(x, 2, UI_GREEN);
  appSetPixel(lastPad + 1, 4, UI_WHITE);
  appShowLeds();
}

static ToernApp myPadApp = {
  "MPAD", "MPAD", UI_CYAN, &myPadMode,
  APP_FLAG_PAUSE_SEQUENCER | APP_FLAG_OWN_TOUCH_PADS
      | APP_FLAG_SHOW_IN_APPS_MENU | APP_FLAG_CUSTOM_TOUCH1,
  nullptr,       // onLaunch: use the default mode launch
  nullptr,       // onEnable
  enterPad,      // onEnter
  nullptr,       // onExit
  nullptr,       // onLoop
  drawPad,       // onDraw
  buttonPad,     // onButtons
  nullptr,       // onConsumeButton
  touchPad,      // onTouches
  nullptr,       // onAllowFastRecordHold
  nullptr        // onBackgroundLoop
};
TOERN_REGISTER_APP(myPadApp);
#endif
```

This example uses existing voice levels and loaded samples; muted, disabled, unloaded, or quiet voices may be inaudible. It triggers on touch-down and lets the sample voice's normal playback/release behavior finish. Add an explicit note-off policy for sustained instruments. It does not automatically resume transport on exit.

## Build and install

From the repository root:

```bash
# Existing apps disabled; the new module above enables itself by default.
pio run -d platformio -e teensy41-base

# Flash the connected instrument when ready.
pio run -d platformio -e teensy41-base -t upload
```

Open **MENU → APPS**, turn encoder 4 to select `MPAD`, and short-press it to launch. Hold encoder 4 in the launcher to return to the root menu. `APP_FLAG_SHOW_IN_APPS_MENU` supplies the sole launcher entry; keep app controls in its folder. The `teensy41` profile includes AGENT, KITTY, NOVATION, REMOTE and LOOPER. The other apps are opt-in. The `teensy41-base` profile disables every optional app, and `teensy41-app-agen`, `-backing`, `-auto`, `-song`, `-touchy`, `-launchpad`, `-img`, `-pong`, `-firework`, `-4demo`, `-remote`, and `-looper` select individual apps. These profiles contain explicit flags for the built-in apps; a custom app needs its own flag if it should also be excluded from a build.

To make a reusable custom profile, extend `env:teensy41-base`, inherit its `build_flags`, and add `-D TOERN_APP_MYPAD=0` or `=1` as needed. For built-in apps, remove the inherited disabled flag with `build_unflags` before adding the enabled flag; see the [app flag catalogue](https://github.com/Soundpauli/toern/blob/main/platformio/apps/README.md#app-selection-and-other-build-options). Guard the entire implementation, including its registration and companion compilation units, so disabling the app removes its code and state. No app-specific UI code needs to be added to the framework.

Write a README listing controls, APIs, introduced graphics/functions, resources, and build flags. Check [build setup](../contributing/build-setup) and [memory](../contributing/memory) before adding a large engine. Verify the app both alone and in the intended combined profile, then check physical controls/audio on the instrument.

## Mode and app descriptor

`Mode` contains `name`, four unsigned `minValues`, `maxValues`, `pos`, and four `knobcolor` values in `0xRRGGBB`. Encoder APIs operate on the **current** mode. Use nonnegative ranges; convert an encoder position to a signed musical parameter inside your app if necessary.

`ToernApp` starts with `id`, `menuLabel`, `accentColor`, `mode`, and `flags`, followed by the callbacks in the example's order. Use a unique stable ID of one to four characters. Display labels can be longer and are clipped to the panel width. Both the descriptor and its `Mode` must outlive registration. The registration macro creates a static `ToernAppRegistrar`; do not access hardware in static constructors. Initialize hardware in a lifecycle callback.

Registration requires a non-null ID and at least one of `mode`, `onLaunch`, or `onBackgroundLoop`. Re-registering the same pointer succeeds; duplicate ID strings are not rejected. A headless service can use a null mode, a background callback/flag, and omit the launcher flag.

## Lifecycle callbacks

All callbacks are optional; use `nullptr` for unused fields. Ordinary app callbacks run through foreground/background loop dispatch, not at a fixed frame rate. Rate-limit animation in your app.

| Field / signature | When it runs / responsibility |
| --- | --- |
| `void onLaunch()` | Overrides default launching completely. A custom launcher must arrange its own mode/home behavior; the normal `STAY_HOME` launch is skipped |
| `void onEnable(bool enabled)` | Home-app enable/disable notification. Release persistent state and resources when disabled |
| `void onEnter()` | Transition into this app's `Mode`; initialize screen/input state |
| `void onExit()` | Transition away from its mode, including opening a child screen. This is different from disabling a persistent home app |
| `void onLoop()` | Foreground service work before drawing |
| `void onDraw()` | Foreground render dispatch; inspect encoders and flush LEDs when a frame is due |
| `void onButtons(const uint8_t states[4])` | Encoder events: `1` short, `2` long, `9` release. Handle your exit action; the active callback consumes framework button dispatch |
| `bool onConsumeButton(const uint8_t states[4])` | Home-app fallback when no active app button callback handles the event. Return true to consume, e.g. an entry-hold release |
| `void onTouches()` | Poll debounced pads with `appReadTouch`. Detect edges yourself. Touch 1 defaults to exit after the callback, unless `CUSTOM_TOUCH1` is set; an app-specific exit is honored. Nonexclusive dispatch also services the shared fill-chord hook |
| `bool onAllowFastRecordHold(int encoderIndex)` | Whether a hold on encoder 0–3 can arm the shared fast-record gesture; home callback takes precedence |
| `void onInputLoop()` | Bounded control-transport polling before hardware input on every main loop, including exclusive app loops. Keep musical/audio/display work out of this callback. REMOTE uses it so controls work inside other apps |
| `void onBackgroundLoop()` | Service tick for registered apps with `BACKGROUND_SERVICE`, even when their screen is inactive, whenever the host reaches background dispatch |
| `void onEditorLoop()` | Optional shared-editor extension tick. Check whether the intended editor is active; reset/suspend app-owned overlay state outside it. Skipped by exclusive-loop apps |
| `void onEditorDraw()` | Optional overlay renderer inside a shared DRAW/SINGLE frame; write pixels without clearing/flushing the whole frame. PONG uses these two callbacks for its app-owned engine |
| `void onPlayheadDraw(unsigned column, unsigned page, const ToernPlayheadHit *hits, uint8_t count)` | Draw-time notification of visible, audible playhead hits. Borrowed hit array, valid only during the callback; column/page zero signals a hidden playhead. FIRE owns its filtering, fresh-column detection and particle rendering |
| `void onSettingsLoaded()` | Reload app-owned preferences after boot or shared settings/preset restore. It can run before hardware initialization: read/update settings state without drawing or accessing hardware |
| `uint8_t onTouchMask()` | Optional background pad reservation for apps with `BACKGROUND_SERVICE`: bits 0–4 hide those pads from stock gestures. Return app state/context only; do not read touches or cause side effects here. `appReadTouch` still exposes physical input to apps |

The editor/settings callbacks and `onTouchMask` are trailing fields defaulted to `nullptr`, so the minimal descriptor above can omit them. They do not require a separate controller-provider slot or a visible foreground app screen.

For an app that runs on top of stock functions, keep an app-owned ON/OFF flag and
service it in `onBackgroundLoop`. Exiting its settings screen should keep that
flag unchanged; `appExitToApps` does not stop background services. Use
`appTriggerVoice` to audition without selecting a different stock voice/cursor.
If the app replaces a stock touch action, return only that pad's bit from
`onTouchMask`; the stock reader suppresses it until release, even if disabled
mid-press. App readers retain the physical held state. Reservations suppress
stock gestures, not other apps: define foreground priority in the app, and avoid
overlapping enabled background mappings for the same pad. Do not pause or mute
the sequencer for an overlay. See [DEMO-BTN](https://github.com/Soundpauli/toern/blob/main/platformio/apps/4demo/README.md)
for the complete example; PONG uses editor callbacks for a visual overlay.

Default launch enables a `STAY_HOME` app, disables a different home app as needed, and switches modes. Entering sample/filter screens calls `onExit`; a home app can remain enabled until it returns or is explicitly disabled. Separate foreground cleanup from permanent shutdown when using child screens. Default mode transitions can stop an active performance when entering another app unless that app has `KEEP_PERFORMANCE`.

## Capability flags

Combine flags with `|`. `APP_FLAG_NONE` is zero.

| Flag | Effect |
| --- | --- |
| `APP_FLAG_SHOW_IN_APPS_MENU` | Include the app in the APPS launcher. Set for apps with a UI |
| `APP_FLAG_PAUSE_SEQUENCER` | Pause sequencing and block sequencer/MIDI transport while the app/home app requires it |
| `APP_FLAG_EXCLUSIVE_LOOP` | Own the foreground path; ordinary sequencer, MIDI-clock, and SD-server servicing is suspended. This is not a separate thread; do not rely on ordinary background dispatch continuing |
| `APP_FLAG_STAY_HOME` | Keep this app as the return destination from shared sample/filter screens while enabled |
| `APP_FLAG_CUSTOM_TOUCH1` | Supply your own touch-1 action instead of the default exit to APPS; set this for pad instruments such as TOUCHY and the example above |
| `APP_FLAG_OWN_TOUCH_PADS` | Give pads 0–4 to the foreground app and disable normal FN/touch shortcuts |
| `APP_FLAG_ALLOW_CHILD_SCREENS` | Permit sample/filter child screens even with child lock enabled |
| `APP_FLAG_MUTE_MAIN_BUS` | Mute the main sequencer mix while foreground; useful with app-owned stereo audio |
| `APP_FLAG_BACKGROUND_SERVICE` | Opt into `onBackgroundLoop`; the callback must check its own enabled/service state |
| `APP_FLAG_KEEP_PERFORMANCE` | Allow a settings/editor app to coexist with the currently running performance provider |

For UI and voice functions, continue to the [core API reference](./api-reference). Advanced engines can add a [performance provider](./performance-and-generation) or [controller integration](./controller-api).

## Saving app settings

Keep preferences in your app and register pure serialization/load callbacks:

```cpp
static bool enabled = false;
static void savePreferences(uint8_t *b) { b[0] = enabled; }
static void loadPreferences(const uint8_t *b) { enabled = b && b[0] == 1; }
TOERN_APP_PREFERENCES(myApp, 1, 1, savePreferences, loadPreferences, nullptr, nullptr);
```

This stores a version-1, one-byte record under the app's ID, survives reboot and
participates in ETC → SETS presets and backups. New/older presets without that
record get the callback's defaults. App records survive firmware profiles that
omit the app. Use the optional `ready` callback to apply hardware-dependent state
after the kit/audio graph is initialized. Supply `busy` for app-owned audio or
SD work that must defer writes. See the [complete contract](./api-reference#versioned-app-preferences).

Touch 1 exits every foreground app to APPS by default, including apps without an `onTouches` callback. Held entry touches must be released before a fresh exit press. `OWN_TOUCH_PADS` alone does not override this exit: use `CUSTOM_TOUCH1` when pad 0 belongs to the app. Background services remain enabled according to their own state.

`ToernApp::menuOrder` defaults to 0; lower values appear first in APPS and ties retain registration order. Set this metadata before registration (DEMO-BTN uses 32767 to appear last). Registry IDs and iteration order are unchanged. Display names may be longer than four characters; small displays clip them.
