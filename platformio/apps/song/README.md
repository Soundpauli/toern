# SONG — Pattern-chain arranger

SONG edits a 64-position arrangement of pattern numbers and controls its playback.
Each position stores 0 (empty) or a pattern from 1–16. The arrangement data and
transport are framework services; this app owns selection, editing gestures and
all arranger-specific rendering.

Encoder and touch numbers below are physical, starting at **1**. API indices
start at **0**. Matrix coordinates start at **1**. The app compiles independently
through [app.cpp](app.cpp) and registers with `TOERN_REGISTER_APP`.

## Behavior and controls

| Control | Action |
| --- | --- |
| Turn encoder 2 | Select pattern 1–16. |
| Turn encoder 3 | Select arrangement position 1–64 (cyan). |
| Press encoder 1 | Clear the selected position to 0. |
| Press encoder 2 or 3 | Store the selected pattern at the selected position. |
| Hold encoder 3 | If playing: pause and disable song mode. Otherwise: enable song mode and play from the start. |
| Press/hold encoder 4 or touch 1 | Return to APPS. Encoder 4 is blue. |

Entry consumes held buttons before edits are accepted. Exiting the screen does
not itself pause transport. Pattern/position selection is stored in the app's
`songMode`; arrangement reads/writes go through the framework's bounds-checked
0-based song-step API. File persistence is handled by the framework, not by this
screen.

## Files and app-owned functions

The complete implementation is in [toern_app_song.ino](toern_app_song.ino).

| Function | Responsibility |
| --- | --- |
| `songAppEnter()` | Enable the entry-button release guard. |
| `handleSongAppButtons()` | Clear/assign a position or toggle arrangement playback. |
| `showSongApp()` | Render selected pattern, arrangement position, stored pattern, overview and transport markers at roughly 30 FPS. |

## Graphics introduced by this app

- Selected pattern as two digits at `(1,11)`, colored by pattern number using HSV.
- Selected arrangement position as cyan two-digit text at `(10,11)`.
- Stored pattern as `>NN` at `(1,5)`, when the selected position is populated.
- A row-3 overview of one display-width block of the 64 positions: yellow selected
  position, dim pattern-colored populated positions and near-black empty positions.
- Dark green marquee on row 1 while song mode is active; a white row-2 playback
  marker when the playing position falls inside the visible block.
- Magenta encoder-2 pattern selection, cyan encoder-3 position selection, and blue encoder-4 exit indicators.

These are app-owned drawing decisions. Text glyphs, indicators, HSV/RGB color
conversion and LED output are reused primitives; there are no external images.

## Lifecycle and dependencies

`songApp` uses `SHOW_IN_APPS_MENU` and `OWN_TOUCH_PADS`. It supplies enter, draw,
button callbacks and the framework default touch-1 exit, with no background service or audio source. It shares
the existing sequencer's song-mode transport instead of implementing another clock
or pattern loader. Only the public app API and Arduino/FastLED utilities are used.

## Framework APIs used

The following lists direct calls in this folder, excluding API names mentioned
only in comments. Public interfaces are [the app API](../../toern_app_api.h),
[performance API](../../toern_app_performance.h),
[generation API](../../toern_app_generation.h) and
[controller API](../../toern_app_controller.h), as applicable.

| API group | Calls | Purpose in this app |
| --- | --- | --- |
| Registry/home ownership | `TOERN_REGISTER_APP()` | Publish the app and, where used, retain/return from child screens. |
| Input | `appButtonHeld()`, `appButtonWas()`, `appButtonsMatch()`, `appSetEncoder()` | Read controls, set counters/ranges and synchronize touch/entry state. |
| Drawing | `appDrawIndicator()`, `appDrawText()`, `appMatrixHeight()`, `appMatrixWidth()`, `appSetPixel()`, `appShowLeds()` | Use shared pixels, glyphs, colors, indicators and display geometry; layout remains app-owned. |
| Navigation/feedback | `appExitToApps()` | Open shared screens, return to APPS or report activity/status. |
| Arrangement | `appGetSongStep()`, `appMarqueePosition()`, `appSetSongMode()`, `appSetSongStep()`, `appSongModeActive()`, `appSongPosition()` | Read/write arrangement slots, enable song transport and read playback markers. |
| Transport/availability | `appIsPlaying()`, `appPause()`, `appPlay()` | Read/control playback and check shared performance constraints. |

## Build and verification

```sh
pio run -d platformio -e teensy41-app-song
```

`TOERN_APP_SONG=0` excludes this app. The profile above builds the base framework
plus this app only. See [the app overview](../README.md) for registry/build isolation
and `test_app_builds.py`.

`test_app_builds.py` verifies linked module isolation. `test_song_lpad_controls.py` exercises slot editing, encoder assignment, hold transport, blue exits, saved-position compatibility and both display widths. Touch-1 exit is supplied by the framework and covered in `test_apps_navigation.py`.

Host/build checks do not verify physical LEDs, encoder feel or audio on a device.

## Saved preferences

Selected pattern and arrangement cursor survive reboot and ETC → SETS preset/backup restore (two-byte version-1 payload). SONG enablement already uses the shared P-MODE setting and is included in SETS. Arrangement contents stay in the existing kit/pattern files; they are musical content, not copied into global settings presets. Loading settings does not start playback.

The app registers app-owned serialization, load and optional post-initialization callbacks through `TOERN_APP_PREFERENCES`. The framework owns versioned storage, write deferral, CRC checks and SETS integration. Changes become durable once audio is idle; stop playback and allow settings to settle before removing power.
