# TOUCHYCAT — Five-pad live instrument

Touchy turns touch pads 1–5 into live triggers for sample voices 1–5. It owns the
pad mapping, last-played-voice parameter controls, recording gestures and animated
instrument screen. Playback, filters, sample browsing and Fastrec use shared
framework services.

Encoder and touch numbers below are physical, starting at **1**. API indices
start at **0**. Matrix coordinates start at **1**. The app compiles independently
through [app.cpp](app.cpp) and registers with `TOERN_REGISTER_APP`.

## Behavior and controls

| Control | Action |
| --- | --- |
| Touch pad 1–5 | Select and trigger sample voice 1–5 once per new press; update the animation tint. |
| Turn encoder 1 / 2 | Set the last pad-selected voice's OCTAVE parameter / velocity. |
| Turn encoder 3 / 4 | Set that voice's reverb / lowcut. Reverb changes are skipped for voices 3 and 5. |
| Short-press encoder 1–4 | Open the sample browser for voice 1–4, respectively. This does not change the last pad-selected voice. |
| Hold encoder 1 | Start Fastrec for the last pad-selected voice; release stops/cancels it. |
| Hold encoder 3 | Open the shared filter screen for the last pad-selected voice. |
| Hold encoder 4 | Disable Touchy, restore saved volumes and return to the APPS list. |

Enabling the app pauses the sequencer, cancels a pending transport start, snapshots
volumes for voices 1–5 and sets their live levels to 16. The instrument keeps those
levels at 16 while drawing; disabling restores the saved levels. Touch states are
latched on entry so an already-held pad does not immediately trigger a note.
Velocity is app-local per voice and initially uses `APP_DEFAULT_VELOCITY` (127).

## Files and app-owned functions

| File / functions | Responsibility |
| --- | --- |
| [toern_app_touchy.ino](toern_app_touchy.ino): `setTouchyEnabled()` | Volume snapshot/restore, transport pause and persistent home-app registration. |
| `onTouchyModeEnter()`, `touchyAppEnter()` | Latch touches and restore encoder values for the last pad voice. |
| `selectTouchyVoice()`, `syncTouchyEncoders()` | Select the voice and synchronize octave/velocity/reverb/lowcut controls. |
| `checkTouchyTouches()` | Edge-trigger pad voices and remember the pad color. |
| `handleTouchyButtons()` | Sample/filter/menu gestures and recording press/release lifecycle. |
| `consumeTouchyEntryHold()` | Prevent the hold that opened a child screen from also activating that screen. |
| `touchyAllowFastRecHold()` | Permit the framework's fast-record hold path on encoder 1. |
| `showTouchyMode()` | Apply app parameters, choose animation tint and render at roughly 30 FPS. |
| [touchy_display.ino.h](touchy_display.ino.h): `drawTouchyCatFrame()` | Complete app-owned cat/rainbow artwork and animation. |

## Graphics introduced by this app

`drawTouchyCatFrame()` contains a 21×11 character-coded cat sprite, six rainbow
colors, three tail shapes and four foot poses. A four-phase animation advances
every 250 ms, with a sinusoidal horizontal/vertical path and rainbow wave. It clips
by drawing only the instrument's visible 16-row matrix and scales RGB brightness
by one half. There are no external bitmap/image files.

The starting tint is pink. After a pad trigger, the cat body takes a dimmed version
of that pad's red, orange, green, blue or purple accent. `showTouchyMode()` owns this
choice and LED flush; the sprite function draws pixels without flushing. Encoder
range and ring-color definitions are part of the app's `touchyMode`.

## Lifecycle and dependencies

`touchyApp` uses `PAUSE_SEQUENCER`, `STAY_HOME`, `OWN_TOUCH_PADS`,
`ALLOW_CHILD_SCREENS` and `SHOW_IN_APPS_MENU`. The home-app flag lets shared
sample/filter screens return to the instrument. The app has no background callback
or dedicated audio stream; it uses the framework's existing sample voices.

All instrument graphics live in this folder. The framework's DEMO scene has its
own renderer and does not provide Touchy's instrument artwork. Dependencies
outside the app are the public API, Arduino timing/math and FastLED color types.

## Framework APIs used

The following lists direct calls in this folder, excluding API names mentioned
only in comments. Public interfaces are [the app API](../../toern_app_api.h),
[performance API](../../toern_app_performance.h),
[generation API](../../toern_app_generation.h) and
[controller API](../../toern_app_controller.h), as applicable.

| API group | Calls | Purpose in this app |
| --- | --- | --- |
| Registry/home ownership | `TOERN_REGISTER_APP()`, `toernHomeApp()`, `toernSetHomeApp()` | Publish the app and, where used, retain/return from child screens. |
| Input | `appButtonHeld()`, `appButtonWas()`, `appReadTouch()`, `appSetEncoder()`, `appSyncTouch()` | Read controls, set counters/ranges and synchronize touch/entry state. |
| Transport/availability | `appCancelTransportStart()`, `appIsPlaying()`, `appPause()` | Read/control playback and check shared performance constraints. |
| Drawing | `appClearLeds()`, `appMatrixWidth()`, `appSetPixel()`, `appShowLeds()` | Use shared pixels, glyphs, colors, indicators and display geometry; layout remains app-owned. |
| Voices/recording | `appGetVoiceFilter()`, `appGetVoiceVolume()`, `appPlayVoice()`, `appSelectVoice()`, `appSetVoiceFilter()`, `appSetVoiceVolume()`, `appStartFastRecord()`, `appStopFastRecord()`, `appVoicePitchRow()` | Read/change voice parameters and levels, manage live triggers/recording or query pitch/mute/fader state. |
| Navigation/feedback | `appNoteActivity()`, `appOpenFilterScreen()`, `appExitToApps()`, `appOpenSampleBrowser()` | Open shared screens, return to APPS or report activity/status. |

## Build and verification

```sh
pio run -d platformio -e teensy41-app-touchy
```

`TOERN_APP_TCHY=0` excludes this app. The profile above builds the base framework
plus this app only. See [the app overview](../README.md) for registry/build isolation
and `test_app_builds.py`.

Relevant host checks under [`_debug/tests`](../../../_debug/tests): `test_touchy_controls.py`, `test_touchy_inputs.py`.

Host/build checks do not verify physical LEDs, encoder feel or audio on a device.

## Saved preferences

The enabled home-app state, last pad/voice and all five pad velocities survive reboot and ETC → SETS preset/backup restore. When enabled, the original five voice levels are also retained so leaving TOUCHY still restores them after reboot. Restoring an enabled app enters TOUCHY after kit/audio initialization, without starting playback. Shared pitch/filter/effect patches remain in the existing kit/pattern sound settings. Payload: twelve bytes, version 1.

The app registers app-owned serialization, load and optional post-initialization callbacks through `TOERN_APP_PREFERENCES`. The framework owns versioned storage, write deferral, CRC checks and SETS integration. Changes become durable once audio is idle; stop playback and allow settings to settle before removing power.

TOUCHY sets `APP_FLAG_CUSTOM_TOUCH1` because touch 1 is its first voice pad. This overrides the framework's normal touch-1 exit gesture.

Displayed app names are independent of stable firmware IDs, source folders and build flags; those remain unchanged so existing preferences and build profiles keep working.
