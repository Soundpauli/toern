# AUTOGEN — One-shot song continuation

AUTOGEN develops a selected range of base pages into additional pattern pages. It
writes a continuation once, then returns to the APPS list. It does not keep a live
performance running or replace the 64-position SONG arranger.

Encoder and touch numbers below are physical, starting at **1**. API indices
start at **0**. Matrix coordinates start at **1**. The app compiles independently
through [app.cpp](app.cpp) and registers with `TOERN_REGISTER_APP`.

## Behavior and controls

| Control | Action |
| --- | --- |
| Turn encoder 1 | Choose the number of additional pages. |
| Turn encoder 2 / 3 | Choose the first / last base page. The endpoints stay ordered. |
| Press encoder 1 | Stop any active performance and generate the continuation. |
| Press encoder 4 or touch 1 | Return to the pattern editor. |

Output starts immediately after the final base page and is capped at the
framework's effective page limit. Selecting a base ending at that limit reports
failure because no destination remains. On an empty base, the app creates a starter
groove before developing the continuation. Existing parts retain their tuned rows,
MIDI pitches and pocket, with response, lift and turnaround variations. PMOD page
mutes are copied from source pages when enabled. Generation changes the working
pattern; it does not save files itself.

## Files and app-owned functions

| File / functions | Responsibility |
| --- | --- |
| [toern_app_auto.ino](toern_app_auto.ino): `enterAutoSettings()` | Set page-dependent ranges and latch held inputs. |
| `syncAutoSettings()` | Read page count/base endpoints and keep start ≤ end. |
| `drawAutoSettings()` | Render the AUTOGEN title, range preview, additional-page count and indicators. |
| `handleAutoButtons()`, `checkAutoTouches()` | Release guard, generation action, no-room error and exit. |
| [auto_engine.ino.h](auto_engine.ino.h): `generateSong()` | Detect source voices, seed an empty base, select source pages and arc roles, evolve/generate each destination, copy mutes and update pattern length. |

Despite the function name, `generateSong()` is AUTOGEN's page-continuation policy;
SONG's arrangement list is not populated by this app.

## Graphics introduced by this app

- Orange `AUTOGEN` title and orange base-range pixels on row 8.
- Green pixels preview additional destination pages, limited to reachable pages.
- Green `+N` count and encoder indicators for generate/base-start/base-end;
  a blue encoder-4 indicator marks the return action. Ring colors match the bars.
- A roughly 30 FPS app renderer, using framework text/LED/indicator primitives.
  There are no bitmap or image assets.

## Lifecycle and dependencies

`autoApp` uses `SHOW_IN_APPS_MENU` and `OWN_TOUCH_PADS`, with foreground enter,
draw, button and touch callbacks. It has no background service or audio source.
Its settings (`aiTargetPage`, `aiBaseStartPage`, `aiBaseEndPage`) are app-local.

The app combines shared companion operations with its own sequencing policy.
`appProtectPatternEdit()` brackets generation; `appUpdatePatternLength()` refreshes
page occupancy afterward. Arduino randomness and the framework's `Note`,
`CompanionContext`, `CompanionHarmony` and `CompanionGroove` types are reused.

## Framework APIs used

The following lists direct calls in this folder, excluding API names mentioned
only in comments. Public interfaces are [the app API](../../toern_app_api.h),
[performance API](../../toern_app_performance.h),
[generation API](../../toern_app_generation.h) and
[controller API](../../toern_app_controller.h), as applicable.

| API group | Calls | Purpose in this app |
| --- | --- | --- |
| Registry/home ownership | `TOERN_REGISTER_APP()` | Publish the app and, where used, retain/return from child screens. |
| Shared generation | `analyzeCompanionContext()`, `clearCompanionPage()`, `companionChannelSupported()`, `companionEffectivePages()`, `companionMakeGroove()`, `companionMakeHarmony()`, `evolveCompanionChannelFromBase()`, `generateCompanionChannelPage()` | Analyze source context/harmony/groove, place notes, clear pages and generate/evolve parts. |
| Input | `appButtonHeld()`, `appButtonWas()`, `appGetEncoder()`, `appReadTouch()`, `appSetEncoder()`, `appSetEncoderRange()`, `appSyncTouch()` | Read controls, set counters/ranges and synchronize touch/entry state. |
| Drawing | `appClearLeds()`, `appDrawIndicator()`, `appDrawText()`, `appSetPixel()`, `appShowLeds()` | Use shared pixels, glyphs, colors, indicators and display geometry; layout remains app-owned. |
| Pattern/performance primitives | `appCopyPageMutes()`, `appPageMutesEnabled()`, `appPattern()`, `appPatternWidth()`, `appProtectPatternEdit()`, `appStopPerformance()`, `appUpdatePatternLength()` | Access the shared pattern view, timing, edit guards, mutes, restoration or performance stop hooks. |
| Navigation/feedback | `appExitToApps()`, `appShowFailure()` | Open shared screens, return to APPS or report activity/status. |

## Build and verification

```sh
pio run -d platformio -e teensy41-app-auto
```

`TOERN_APP_AUTO=0` excludes this app. The profile above builds the base framework
plus this app only. See [the app overview](../README.md) for registry/build isolation
and `test_app_builds.py`.

Relevant host checks under [`_debug/tests`](../../../_debug/tests): `test_generation_preserves_notes.py`.
That generation regression covers shared primitives; it is not a dedicated AUTOGEN UI/end-to-end test.

Host/build checks do not verify physical LEDs, encoder feel or audio on a device.

## Saved preferences

Additional-page count and both base-range endpoints survive reboot and ETC → SETS preset/backup restore. Restoring preferences does not generate notes. Values are validated and clamped to the current panel's page capacity when opening the app. Payload: three bytes, version 1.

The app registers app-owned serialization, load and optional post-initialization callbacks through `TOERN_APP_PREFERENCES`. The framework owns versioned storage, write deferral, CRC checks and SETS integration. Changes become durable once audio is idle; stop playback and allow settings to settle before removing power.

Displayed app names are independent of stable firmware IDs, source folders and build flags; those remain unchanged so existing preferences and build profiles keep working.
