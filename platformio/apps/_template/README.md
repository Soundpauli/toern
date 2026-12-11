# App template — MYAP example

[toern_app_template.ino.example](toern_app_template.ino.example) is a starting point
for an independent app. It is not compiled or registered in its current location.
It demonstrates five pad-triggered sample voices, a velocity encoder, shared child
screens and a minimal app-owned LED display.

## Create an app

1. Copy the example to `apps/<name>/toern_app_<name>.ino`.
2. Rename `myAppMode`, `myApp`, all `myApp*` callbacks and the MYAP ID/label to
   avoid collisions. The example's internal mode name is DEMO.
3. Add `apps/<name>/app.cpp` containing `#include "toern_app_<name>.ino"`.
4. Add a compile flag around the complete app implementation and a build profile
   if it should be independently selectable. The example has no selection flag yet.
5. Build with PlatformIO and open the registered app through MENU → APPS. Core
   files do not need an app-source include. Add an apps-manifest entry if the app
   should also appear in the firmware app-selection tooling.

## Example behavior and controls

Physical encoder/touch numbers start at 1; API indices start at 0.

| Control | Example action |
| --- | --- |
| Touch 1–5 | Trigger sample voice 1–5 on a fresh press, with pitch argument 60. |
| Turn encoder 2 | Change trigger velocity from 1–127 and the displayed bar width. |
| Short-press encoder 1 | Open the sample browser for the most recently touched voice. |
| Hold encoder 3 | Open that voice's shared filter screen. |
| Hold encoder 4 | Exit to the APPS list. |

This is starter code, not a complete instrument policy: it has no volume snapshot/
restore, custom recording gesture, child-screen hold-release guard or persistence.
Its home/pause/own-touch flags demonstrate host integration. Choose lifecycle and
input handling deliberately when extending it; Touchy provides a fuller example.

## Graphics and functions introduced

| Symbol | Responsibility |
| --- | --- |
| `myAppMode` | Four encoder ranges/defaults and red/green/blue/white ring colors. Only encoder 2 rotation is used by the example. |
| `myAppOnEnter()` | Snapshot held touches to prevent an entry-held pad from playing immediately. |
| `myAppOnTouches()` | Detect new pad presses, remember the last pad, set its voice level and trigger audio. |
| `myAppOnButtons()` | Dispatch sample/filter/menu gestures. |
| `myAppOnDraw()` | Draw a cyan APP label at `(2,10)` and green velocity bar on row 2; flush at about 30 FPS. |
| `myApp` | Register callbacks with `PAUSE_SEQUENCER`, `STAY_HOME`, `OWN_TOUCH_PADS` and `SHOW_IN_APPS_MENU`. |

The graphics are code-generated text and pixels; there are no sprites or external
image assets. The framework provides font glyphs, LED output, sample playback and
the child screens. New graphics, behavior and helper functions should stay inside
the new app folder.

## Framework APIs used

The following lists direct calls in this folder, excluding API names mentioned
only in comments. Public interfaces are [the app API](../../toern_app_api.h),
[performance API](../../toern_app_performance.h),
[generation API](../../toern_app_generation.h) and
[controller API](../../toern_app_controller.h), as applicable.

| API group | Calls | Purpose in this app |
| --- | --- | --- |
| Registry/home ownership | `TOERN_REGISTER_APP()` | Publish the app and, where used, retain/return from child screens. |
| Drawing | `appClearLeds()`, `appDrawText()`, `appMatrixWidth()`, `appSetPixel()`, `appShowLeds()` | Use shared pixels, glyphs, colors, indicators and display geometry; layout remains app-owned. |
| Navigation/feedback | `appExitToApps()`, `appOpenFilterScreen()`, `appOpenSampleBrowser()` | Open shared screens, return to APPS or report activity/status. |
| Input | `appGetEncoder()`, `appReadTouch()` | Read controls, set counters/ranges and synchronize touch/entry state. |
| Voices/recording | `appPlayVoice()`, `appSetVoiceVolume()` | Read/change voice parameters and levels, manage live triggers/recording or query pitch/mute/fader state. |

Only the direct-call inventory above is used by the example. The extra API names
in its introductory source comments are suggestions, not implemented features.
Arduino `elapsedMillis`/`map`, the public `Mode`/`ToernApp` types and FastLED `CRGB`
are also used. The shared [overview](../README.md) explains build and API boundaries.

The template maps touch 1 to voice 1 and explicitly sets `APP_FLAG_CUSTOM_TOUCH1`. Other apps get touch-1 exit to APPS automatically; `OWN_TOUCH_PADS` alone keeps that default.
