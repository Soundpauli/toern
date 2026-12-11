# AGENT — Live Autogen

AGENT turns the current motif into a continuously evolving performance. It keeps
an editable RAM copy of the pattern and two alternating output pages. The original
bank stays intact and is restored when the performance stops.

Encoder and touch numbers below are physical, starting at **1**. API indices
start at **0**. Matrix coordinates start at **1**. The app compiles independently
through [app.cpp](app.cpp) and registers with `TOERN_REGISTER_APP`.

## Behavior and controls

| Control | Action |
| --- | --- |
| Turn encoders 1 / 2 / 3 | Set scale / density / motion in the settings view. |
| Press encoder 3 | Switch between settings and channel-role assignments. |
| Assignment view: turn encoder 1 / 2 | Select ALL or a voice / choose its musical role. |
| Press encoder 4 | Start or stop the performance. |
| Press encoder 1 or touch 1 | Return to the pattern editor; an active performance can continue there. |
| FN tap in the shared pattern editor | Framework dispatches `autogenToggleView()` to switch performance/motif views. |

Scale labels are AUTO, MAJ, MIN, HRM, DOR, PEN and BLU; density is LOW through MAX;
motion is HOLD, SOFT, LONG, LIVE or DEEP. Role assignments cover OFF, KICK, SNAR,
HAT, CLAP, TOM, BASS, KEYS, VOIC and LEAD for sample voices 1–8 and synths 11/13/14.

The background builder processes at most one voice per service call, then publishes
a complete page for a sequencer-boundary swap. Late generation repeats the current
complete page. Motif edits invalidate pending output. The app develops harmony,
registers, probability, section structure and volume motion while respecting
manual mute/volume choices. It restores saved voice levels and releases its
on-demand external-RAM workspace (bounded to 32 KiB) on stop. Pattern storage must
be idle before starting; incompatible recording/locked/image modes reject or stop
performance. Temporary output is not saved into the original bank.

## Files and ownership

| File | Responsibility |
| --- | --- |
| [toern_app_agen.ino](toern_app_agen.ino) | Mode, settings/assignment UI, controls, registration and performance-provider bindings. |
| [agen_engine.ino.h](agen_engine.ino.h) | Workspace, lifecycle, motif tracking, incremental generation, voice automation and callbacks. |
| [agen_display.ino.h](agen_display.ino.h) | App-owned page/status overlays. |
| [toern_autogen.h](toern_autogen.h) | `ToernAutogen` boundary/repeat scheduler and probability/status helpers. |
| [toern_autogen_music.h](toern_autogen_music.h) | Scale, form, rhythm, voicing, guest/vocal, accent and volume policies. |
| [toern_autogen_register.h](toern_autogen_register.h) | Sample pitch domain, near-source register fitting and multi-page mono phrases. |
| [toern_autogen_roles.h](toern_autogen_roles.h) | Assignment tables and the `Assignments` role map. |

## Graphics introduced by this app

| Graphic / renderer | Contents |
| --- | --- |
| `drawAgenSettings()` | SCAL/DENS/MOVE title and value, motion colors, CHn/ALL role display, four encoder indicators and green/red run state. About 30 FPS. |
| `drawAutogenPageState()`, `drawAutogenPages()` | Top-row source-page dots, pink motif marker, white playing slot and yellow-ready/red-pending output slot. Output slots are displayed as 10/11. |
| `drawAutogenActivity()` | Blue performance or pink motif progress strip; a 32-column panel also gets an eight-pixel red/orange form/fill cue. |
| `drawAutogenStatus()` | Combines page and activity overlays while the shared pattern editor is visible. |
| `ToernAutogen::statusInk()` | App-owned 5×5 clock/spinner/check ink helper retained for status/parity tests; the current LED overlay uses progress strips instead. |

The framework's generic pattern renderer displays the grid returned by the
performance provider. The app supplies its output/edit grids and all AGENT-specific
overlays. Text glyphs and indicator primitives come from the framework; there are
no external image assets.

## App-owned functions

| Function group | What it introduces |
| --- | --- |
| `enterAgenSettings()`, `handleAgenButtons()`, `checkAgenTouches()` | Encoder ranges, entry-release guard, assignment switching, run toggle and exit gestures. |
| `toggleAutogen()`, `stopAutogen()`, `serviceAutogen()` | Workspace allocation, snapshot/restore and cooperative builder lifecycle. |
| `autogenPlaybackGrid()`, `autogenEditableGrid()`, `autogenPrepareStep()`, `autogenAdvanceStep()`, `autogenRecordStep()` | Separate output/motif grids and timer/recording integration through `ToernPerformance`. |
| `autogenFocusMotif()`, `autogenClearMotif()`, `autogenMotifFingerprint()`, `refreshAutogenMotif()`, `serviceAutogenMotif()`, `invalidateAutogenPage()` | Detect edits, page changes and removed parts; invalidate/rebuild pending output. |
| `arrangeAutogenChannel()`, `copyAutogenVoice()`, `thinAutogenVoice()`, `applyAutogenProbabilities()` | Construct and shape each generated voice without exposing unfinished pages. |
| `placeAutogenVocal()`, `placeAutogenSampleBass()`, `placeAutogenDeepChords()`, `placeAutogenDeepMelody()`, `mirrorAutogenKick()`, `duckAutogenBeat()`, `readAutogenProgression()` | App-specific vocal, bass, DEEP, kick/ducking and held-chord development rules. |
| `autogenReferenceMidi()`, `autogenSourceRegister()` | Resolve source pitches and registers before arrangement. |
| `serviceAutogenPerformance()`, `autogenControlVolume()`, `autogenManualVolume()`, `autogenMuted()`, `autogenSetMute()` | Section volume motion and manual override/mute bookkeeping. |
| `setAutogenMotion()`, `setAutogenScaleChoice()`, `setAutogenDensity()`, `setAutogenAssignment()` | Change app settings and invalidate generated output when needed. |
| `autogenUiSnapshot()`, `autogenFormCue()`, `autogenStatusVisible()` | Supply consistent page/progress/form data for the app's renderers. |
| `agenGenerationRole()` | Adapt app role assignments to shared companion generation. |
| `remotePrintAutogenState()` | Read-only diagnostic JSON when `TOERN_REMOTE_CONTROL` is enabled. |

`ToernAutogen::start()/publish()/advance()/stop()` own buffer scheduling. The
`toern_autogen_music` and `toern_autogen_register` namespaces own the musical
policies; they are app code, not framework API extensions.

## Lifecycle and dependencies

`agenApp` uses `SHOW_IN_APPS_MENU`, `OWN_TOUCH_PADS`, `BACKGROUND_SERVICE` and
`KEEP_PERFORMANCE`. Its `ToernPerformance` provider supplies grids, timing, voice
state, diagnostics and drawing callbacks; the framework dispatches these without
knowing AGENT's algorithm. Settings-screen exit does not itself stop performance.

In addition to the APIs below, the app uses `toern_audio::StateGuard` from
[the audio runtime](../../src/toern_audio_runtime.h), `ToernNoteScope` from
[the grid scope helper](../../src/toern_note_scope.h), Arduino timing/randomness,
`extmem_malloc`/`extmem_free`, and FastLED color types. It owns no audio decoder.

## Framework APIs used

The following lists direct calls in this folder, excluding API names mentioned
only in comments. Public interfaces are [the app API](../../toern_app_api.h),
[performance API](../../toern_app_performance.h),
[generation API](../../toern_app_generation.h) and
[controller API](../../toern_app_controller.h), as applicable.

| API group | Calls | Purpose in this app |
| --- | --- | --- |
| Registry/home ownership | `TOERN_REGISTER_APP()` | Publish the app and, where used, retain/return from child screens. |
| Shared generation | `analyzeCompanionContext()`, `clearCompanionPage()`, `companionChannelSupported()`, `companionEffectivePages()`, `companionMakeGroove()`, `companionMakeHarmony()`, `companionPitchClassForRow()`, `companionPlaceCellLimited()`, `evolveCompanionChannelFromBase()`, `generateCompanionChannelPage()` | Analyze source context/harmony/groove, place notes, clear pages and generate/evolve parts. |
| Pattern/performance primitives | `appBpm()`, `appCancelFills()`, `appClearPaint()`, `appInvalidateGenerationUndo()`, `appPattern()`, `appPatternStorageReady()`, `appPatternWidth()`, `appSyncEditorCursor()`, `appUpdatePatternLength()` | Access the shared pattern view, timing, edit guards, mutes, restoration or performance stop hooks. |
| Input | `appButtonHeld()`, `appButtonWas()`, `appGetEncoder()`, `appReadTouch()`, `appSetEncoder()`, `appSetEncoderRange()`, `appSyncTouch()` | Read controls, set counters/ranges and synchronize touch/entry state. |
| Transport/availability | `appCanPerform()`, `appIsPlaying()`, `appPlay()` | Read/control playback and check shared performance constraints. |
| Drawing | `appClearLeds()`, `appDrawIndicator()`, `appDrawText()`, `appSetPixel()`, `appShowLeds()`, `appVoiceColor()` | Use shared pixels, glyphs, colors, indicators and display geometry; layout remains app-owned. |
| Navigation/feedback | `appExitToApps()`, `appInPatternEditor()`, `appNoteActivity()`, `appRequestRedraw()`, `appShowFailure()` | Open shared screens, return to APPS or report activity/status. |
| Voices/recording | `appGetVoiceLevel()`, `appMuteNext()`, `appRestoreVoiceLevel()`, `appSetControlVolume()`, `appStopVoiceAudio()`, `appSynthTranspose()`, `appVoiceDisabled()`, `appVoiceFaderMuted()`, `appVoiceMuted()` | Read/change voice parameters and levels, manage live triggers/recording or query pitch/mute/fader state. |
| Performance provider | `appRegisterPerformance()` | Register app-owned grids, timer/state callbacks and overlays. |

## Build and verification

```sh
pio run -d platformio -e teensy41-app-agen
```

`TOERN_APP_AGEN=0` excludes this app. The profile above builds the base framework
plus this app only. See [the app overview](../README.md) for registry/build isolation
and `test_app_builds.py`.

Relevant host checks under [`_debug/tests`](../../../_debug/tests): `test_autogen.py`, `test_autogen_menu.py`, `test_autogen_register.py`, `test_autogen_visual_music.py`, `test_autogen_status_parity.py`.

Host/build checks do not verify physical LEDs, encoder feel or audio on a device.

## Saved preferences

Scale, density, motion and all automatic/manual role assignments survive reboot and ETC → SETS preset/backup restore. A saved enabled performance is restored armed (green indicator), without starting playback; it starts on the next stock Play. Pausing keeps AGENT armed; encoder 4 turns it OFF. Generated playback buffers and the current musical phase are transient. Payload: twenty bytes, version 1.

The app registers app-owned serialization, load and optional post-initialization callbacks through `TOERN_APP_PREFERENCES`. The framework owns versioned storage, write deferral, CRC checks and SETS integration. Changes become durable once audio is idle; stop playback and allow settings to settle before removing power.

Displayed app names are independent of stable firmware IDs, source folders and build flags; those remain unchanged so existing preferences and build profiles keep working.
