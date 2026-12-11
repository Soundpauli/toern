# MP3-PLAY — SD backing-track player

The MP3-PLAY name is a UI label. This module still decodes PCM WAV files; MP3 decoding is not implemented.

MP3-PLAY plays a folder of WAV files directly from SD with its own transport, browser,
playlist, display and audio source. It does not borrow a sample voice or a PSRAM
sample slot. Entry silences sequencer voices and connects the app's stereo stream
to the framework's headphone and USB output buses; exit stops and disconnects it.

Encoder and touch numbers below are physical, starting at **1**. API indices
start at **0**. Matrix coordinates start at **1**. The app compiles independently
through [app.cpp](app.cpp) and registers with `TOERN_REGISTER_APP`.

## Behavior and controls

| Control | Player | Folder browser |
| --- | --- | --- |
| Press encoder 1 | Previous track; clamps at the first track. | Parent folder. |
| Press encoder 2 | Toggle elapsed/remaining clock. | No action. |
| Press encoder 3 | Play/pause, or restart an unloaded/ended track. | Use the current folder and scan its WAV files. |
| Turn encoder 4 | No seek/scrub action. | Select a subfolder. |
| Press encoder 4 | Next track; clamps at the last track. | Enter the selected subfolder. |
| Touch 1 | Exit to the APPS list. | Exit to the APPS list. |
| Touch 2 | Reserved. | Reserved. |
| Touch 3 | Open folder browser and pause audio. | Close browser; resume if it was playing when opened. |
| Touch 4 / 5 | Toggle auto-next / current-track loop. | Same toggles. |

The menu-opening button must be released before transport actions are accepted.
Scanning processes one directory entry per service call, ignores hidden names,
and sorts names case-insensitively. A completed track scan starts the first track.
Loop takes priority over auto-next; auto-next stops at the last track instead of
wrapping the folder. Browser cancellation also cancels an unfinished scan.

The player requests the shared decoder's native 16-bit, 44.1 kHz PCM WAV path
(mono or stereo). Parsing is asynchronous; invalid/unsupported files report errors.
Lists hold at most 128 entries with names shorter than 128 bytes; overflowing the
limit clears the partial list rather than silently playing a truncated playlist.
The two filename arrays reserve 32 KiB of DMA RAM while this app is compiled in.

## Files and app-owned functions

| File / functions | Responsibility |
| --- | --- |
| [toern_app_backing.ino](toern_app_backing.ino): `onBackingTrackEnter()`, `onBackingTrackExit()` | Audio connection lifecycle, touch/button latching and scan cleanup. |
| `serviceBackingTrack()` | Service decoder state, incrementally build sorted lists and apply loop/auto-next policy. |
| `backingJoin()`, `backingStartScan()`, `backingUpFolder()` | Bounded paths, directory access and parent navigation. |
| `backingPlay()` | Select a playlist entry, form its path and open it on the app's player. |
| `handleBackingTrackButtons()`, `checkBackingTrackTouches()` | App-owned transport, browser and mode toggles. |
| `showBackingTrackMode()` | Render player/browser layouts and apply folder-selector movement. |
| `backingText()`, `backingIcon()` | Clipped/bouncing text and encoder-aligned bitmap icons. |
| [play_backing_track.h](play_backing_track.h), [play_backing_track.cpp](play_backing_track.cpp): `AudioPlayBackingTrack` | App-owned transport wrapper around the shared `AudioPlaySdWavPreview` decoder. |

`AudioPlayBackingTrack::open()/stop()/pause()/service()` manage loading, requested
pause state and asynchronous decode failures. `loaded()/paused()/ended()/error()`
and `positionMillis()/lengthMillis()` expose transport metadata, including EOF.
The shared decoder performs WAV decoding and SD audio reads; this app introduces
the transport bookkeeping and playback policy, not a second WAV decoder.

## Graphics introduced by this app

| Graphic | Implementation |
| --- | --- |
| Previous / next | White 7×5 bitmaps above encoders 1 / 4. |
| Play / pause | Green 5×5 transport bitmap above encoder 3. |
| Up / use / folder | 5×5 parent-arrow, check and folder bitmaps for browser actions. |
| Track/path/entry text | `backingText()` clips to each region and bounces overflowing text: 300 ms initial hold, 50 ms/pixel, 500 ms at each end. Three independent scrolling slots. |
| Clock | Fixed compact right-aligned MM:SS on panels wider than 16 columns; H:MM with H label for long tracks, minus marker for remaining time. No scrolling. |
| Loop / auto-next | Green loop arrow and a separate white next-arrow indicator in the middle band. |
| Status | SCAN, EMPTY, SD?, WAV?, PATH!, FULL!, NAME! and BUS! messages, with error/status colors; initial T3:SD browser hint. |

`showBackingTrackMode()` owns these layouts and flushes at roughly 30 FPS. Browser
paths/entries are yellow and USE is green. The player intentionally has no scrub
icon over encoder 2. Glyph bitmaps/encoder positions are framework primitives;
all transport icon rows and scrolling policy are in this folder.

## Lifecycle and dependencies

`backingApp` uses `EXCLUSIVE_LOOP`, `OWN_TOUCH_PADS`, `MUTE_MAIN_BUS` and
`SHOW_IN_APPS_MENU`. Its foreground loop services playback/scans; it is not a
background music service after leaving MP3-PLAY. The exclusive flag suspends normal
sequencer/MIDI-clock/SD-server foreground work.

Additional dependencies are Arduino `SD`/`File`, FastLED color types,
[toern_audio::StateGuard](../../src/toern_audio_runtime.h), and the shared
[AudioPlaySdWavPreview](../../src/play_sd_wav_preview.h) audio stream. The framework
owns output connections/mixers; `backingTrackAudio` and transport state belong here.

## Framework APIs used

The following lists direct calls in this folder, excluding API names mentioned
only in comments. Public interfaces are [the app API](../../toern_app_api.h),
[performance API](../../toern_app_performance.h),
[generation API](../../toern_app_generation.h) and
[controller API](../../toern_app_controller.h), as applicable.

| API group | Calls | Purpose in this app |
| --- | --- | --- |
| Registry/home ownership | `TOERN_REGISTER_APP()` | Publish the app and, where used, retain/return from child screens. |
| Input | `appButtonHeld()`, `appButtonWas()`, `appGetEncoder()`, `appReadTouch()`, `appSyncTouch()` | Read controls, set counters/ranges and synchronize touch/entry state. |
| Drawing | `appClearLeds()`, `appGlyphColumn()`, `appGlyphWidth()`, `appIndicatorPositions()`, `appMatrixWidth()`, `appSetPixel()`, `appShowLeds()` | Use shared pixels, glyphs, colors, indicators and display geometry; layout remains app-owned. |
| Stereo audio | `appConnectStereoOutput()`, `appDisconnectStereoOutput()`, `appPrepareStandaloneAudio()` | Prepare exclusive playback and reserve/release headphone/USB output connections. |
| Navigation/feedback | `appExitToApps()`, `appNoteActivity()` | Open shared screens, return to APPS or report activity/status. |

## Build and verification

```sh
pio run -d platformio -e teensy41-app-backing
```

`TOERN_APP_BACK=0` excludes this app. The profile above builds the base framework
plus this app only. See [the app overview](../README.md) for registry/build isolation
and `test_app_builds.py`.

Relevant host checks under [`_debug/tests`](../../../_debug/tests): `test_backing_track.py`.

Host/build checks do not verify physical LEDs, encoder feel or audio on a device.

## Saved preferences

Folder path, selected track name, loop, auto-next and elapsed/remaining clock preference survive reboot and ETC → SETS preset/backup restore. Opening a restored folder rescans it and reselects the filename without starting audio. Missing folders/files produce the ordinary browser fallback/error. Audio playback position and playing/paused transport are transient. The app marks scanning and active WAV output busy so shared EEPROM/SD writes wait. Payload: 385 bytes, version 1.

The app registers app-owned serialization, load and optional post-initialization callbacks through `TOERN_APP_PREFERENCES`. The framework owns versioned storage, write deferral, CRC checks and SETS integration. Changes become durable once audio is idle; stop playback and allow settings to settle before removing power.

Displayed app names are independent of stable firmware IDs, source folders and build flags; those remain unchanged so existing preferences and build profiles keep working.
