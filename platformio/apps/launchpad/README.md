# NOVATION — Launchpad USB-host controller

NOVATION connects a Novation Launchpad over the instrument's Teensy USB-host port. It
runs as a background controller for mixing, note-grid editing and selecting/copying
page/subpattern cells, with LED feedback on both devices. The app also owns a local
enable/disable screen. The targeted device is the Launchpad Mini MK3; host discovery
and model/protocol handling are in the app's USB implementation.

Encoder and touch numbers below are physical, starting at **1**. API indices
start at **0**. Matrix coordinates start at **1**. The app compiles independently
through [app.cpp](app.cpp) and registers with `TOERN_REGISTER_APP`.

## Behavior and controls

On the instrument, press encoder 1 to toggle background servicing; press/hold the blue encoder 4
or touch 1 to return to the APPS list. Entry waits for held buttons to release.
The local screen does not need to remain open for the enabled service to run.

| Launchpad view / control | Behavior |
| --- | --- |
| Mixer columns 1–8 | Sample voices 1–8. Bottom row toggles mute; rows 2–6 set volumes 4/8/11/14/16; row 7 solos; row 8 selects a voice. |
| SESSION | Toggle mixer / page-by-subpattern selector and leave the note grid. |
| DRUMS | Open the note grid; once open, switch DRAW/SINGLE. Pads toggle mapped grid cells. |
| USER | Toggle sequencer play/pause. |
| KEYS | Toggle playhead following; it is not the page-selector button. |
| Arrows in mixer | Nudge the device cursor. |
| Arrows in note grid | Up/down select voice; left/right navigate page/step banks without wrapping. |
| Arrows in page selector | Move the page/letter selection. |
| Page selector pad | Select page (column) and subpattern A–H (top-to-bottom rows). |
| Stop/Solo/Mute + selector pad | Copy the active page into the target cell. A plain release without copying toggles mute-all. |
| Note-grid right-side scene buttons | Toggle corresponding sample-voice mutes. |

The framework enforces physical-fader ownership, child lock, mute/transport rules
and safe subpattern transactions. NOVATION supplies the USB mappings and feedback
policy. Host startup is delayed for eight seconds; the background service manages
connection setup, incoming MIDI, view changes and refresh work cooperatively.

## Files and app-owned functions

| File | Responsibility |
| --- | --- |
| [toern_app_launchpad.ino](toern_app_launchpad.ino) | Local mode/UI, enable state, callbacks and `ToernController` registration. |
| [toern_launchpad.cpp](toern_launchpad.cpp) | USB host objects, discovery, programmer-mode protocol, mappings, solo state, viewport and Launchpad LED output. |
| [toern_launchpad.h](toern_launchpad.h) | App-local hardware-service and feedback entry points. |
| [launchpad_display.ino.h](launchpad_display.ino.h) | Blue viewport overlay on the instrument matrix. |

| Function group | What it introduces |
| --- | --- |
| `launchpadAppEnter()`, `launchpadAppButtons()`, `launchpadAppDraw()` | Entry latch, enable/exit gestures and local ON/OFF screen. |
| `launchpadAppBackgroundTick()`, `launchpadDrawOverlay()` | Gate USB servicing and local overlay drawing on app enable state. |
| `launchpadHostBegin()`, `launchpadHostService()` | App connection state and background work; `appUsbMidiHostService()` / `appUsbMidiHostPort()` supply the shared framework-owned USB host and MIDI driver. |
| `lpMidiLooksLikeLaunchpad()`, `lpModelFor()`, `lpSendSysEx()`, `lpSendStandalone()`, `lpSendProgrammer()`, `lpSendProgLayout()` | Identify a device and configure its supported layout/protocol. |
| `lpNoteToCell()`, `lpCellToNote()`, `lpGridMap()`, `lpSceneCcToVoice()` | Translate USB notes/CCs into grid cells or voice controls. |
| `lpHandleControl()`, `lpHandlePad()`, `lpHandleCopyModifier()` | Dispatch view changes, edits, transport, selection and copy gestures. |
| `lpSetVolume()`, `lpToggleMute()`, `lpSoloToggle()`, `lpSelectVoice()` | Controller policy around the framework's voice/fader operations. |
| `lpClampViewport()`, `lpResetGridViewport()`, `lpInitViewportFromCursor()`, `lpNudgeGridPageX()`, `lpNudgeKeys()`, `lpKeysEnsurePageBase()`, `lpSyncFollowPlayhead()` | Viewport navigation, page-window bounds and playhead following. |
| `lpPaintMixer()`, `lpPaintGrid()`, `lpPaintKeys()`, `lpPaintSideControls()`, `lpPaint()`, `lpStateChanged()` | Mode-specific feedback, change detection and repaint scheduling. |
| `lpLight()`, `lpLightVoice()`, `lpLightSubpattern()`, `lpVolumePadColor()` | Device palette/RGB messages and visual state colors. |
| `launchpadNoteFlash()`, `lpMuteFlashing()`, `launchpadNotifyStateChanged()`, `launchpadNotifyPageCopied()` | ISR-safe hit indication, invalidation and copy feedback callbacks. |
| `launchpadGridViewActive()`, `launchpadKeysViewActive()`, `launchpadGetGridBorder()`, `drawLaunchpadOverlay()` | Report app views and draw the instrument viewport rectangle. |
| `lpPrintPort()` | USB device diagnostics. |

## Graphics introduced by this app

| Surface | Graphics |
| --- | --- |
| Instrument setup screen | Green NOVATION title, green ON/red OFF value and encoder-1 enable indicator and blue encoder-4 exit indicator, about 30 FPS. |
| Instrument pattern editor | Blue `CRGB(0,40,255)` rectangle around the visible Launchpad grid window, clipped to matrix bounds. |
| Launchpad mixer | Voice-colored mute/select rows, green→yellow→orange→red volume meters, yellow solo markers and 220 ms mute-row hit flashes. |
| Launchpad note grid | Dim voice-color resting cells, bright painted notes, white notes under the playhead and a dim red playhead on empty cells. |
| Launchpad page selector | Per-letter A–H colors, occupancy/current/cued feedback, copy feedback and blinking state. |
| Launchpad side controls | Transport, active view, follow, mute and navigation-state colors. |

These are code-generated LED messages/pixels, not imported images. Some subpattern
ink calculations reuse [the shared visual helper](../../src/toern_subpattern_visual.h);
view layout, palette choices and device painting stay in NOVATION.

## Lifecycle and dependencies

`launchpadApp` uses `BACKGROUND_SERVICE`, `SHOW_IN_APPS_MENU` and `OWN_TOUCH_PADS`.
`ToernController` registers begin, hit, state-change, page-copy, view-query and overlay
callbacks. App-local `launchpad*` functions are callbacks into this module;
`appController*` functions are framework operations called by this module.

Additional dependencies are Arduino `USBHost_t36` (`USBHost`, `USBHub`,
`MIDIDevice_BigBuffer`), MIDI/SysEx and timing helpers, placement-new storage and
FastLED color types. Host objects/descriptors live in initialized RAM1, not cached
DMA RAM. `TOERN_APP_LAUNCHPAD` and the synchronized `TOERN_LAUNCHPAD_HOST` build flags
control inclusion; hardware service functions have no-op stubs when host support
is disabled. The app introduces no audio DSP or decoder.

## Framework APIs used

The following lists direct calls in this folder, excluding API names mentioned
only in comments. Public interfaces are [the app API](../../toern_app_api.h),
[performance API](../../toern_app_performance.h),
[generation API](../../toern_app_generation.h) and
[controller API](../../toern_app_controller.h), as applicable.

| API group | Calls | Purpose in this app |
| --- | --- | --- |
| Registry/home ownership | `TOERN_REGISTER_APP()` | Publish the app and, where used, retain/return from child screens. |
| Input | `appButtonHeld()`, `appButtonWas()` | Read controls, set counters/ranges and synchronize touch/entry state. |
| Drawing | `appClearLeds()`, `appDrawIndicator()`, `appDrawText()`, `appMatrixHeight()`, `appMatrixWidth()`, `appSetPixel()`, `appShowLeds()` | Use shared pixels, glyphs, colors, indicators and display geometry; layout remains app-owned. |
| Controller voices | `appControllerApplySoloMute()`, `appControllerGetChannelVolume()`, `appControllerGetChildLock()`, `appControllerGetMuted()`, `appControllerGetVoiceColor()`, `appControllerMuteAllActive()`, `appControllerNudgeVoice()`, `appControllerSelectVoice()`, `appControllerSetChannelVolume()`, `appControllerSetMuted()`, `appControllerSliderOwnsChannel()`, `appControllerToggleMuteAll()` | Read/change voice selection, volume and mute state while respecting shared restrictions. |
| Controller subpatterns | `appControllerCopyKeysCell()`, `appControllerCuedKeysCell()`, `appControllerCurrentFileLetterMask()`, `appControllerCurrentSubpatternSlot()`, `appControllerKeysPageCount()`, `appControllerSelectKeysCell()`, `appControllerSubpatternPageMask()` | Inspect, select, cue and copy page/letter cells. |
| Controller grid/editor | `appControllerCursorRow()`, `appControllerCursorStep()`, `appControllerEditPage()`, `appControllerEnterDrawMode()`, `appControllerFocusGridCell()`, `appControllerGetCurrentChannel()`, `appControllerInDrawMode()`, `appControllerIsSingleMode()`, `appControllerNoteChannelAt()`, `appControllerNudgeCursor()`, `appControllerPageCount()`, `appControllerPageStepCount()`, `appControllerPlayheadPage()`, `appControllerPlayheadStep()`, `appControllerSetEditPage()`, `appControllerToggleNoteAt()`, `appControllerToggleSingleMode()` | Read and move the cursor, pages, playhead and note-grid state. |
| Controller transport | `appControllerIsPlaying()`, `appControllerTogglePlayPause()` | Read/toggle sequencer playback. |
| Navigation/feedback | `appExitToApps()` | Open shared screens, return to APPS or report activity/status. |
| Controller provider | `appRegisterController()` | Register app-owned feedback and overlay callbacks. |

## Build and verification

```sh
pio run -d platformio -e teensy41-app-launchpad
```

`TOERN_APP_LAUNCHPAD=0` excludes this app. The profile above builds the base framework
plus this app only. See [the app overview](../README.md) for registry/build isolation
and `test_app_builds.py`.

Relevant host checks under [`_debug/tests`](../../../_debug/tests): `test_launchpad_pmod.py`, `test_launchpad_subpatterns.py`.

Host/build checks do not verify physical LEDs, encoder feel or audio on a device.

## Saved preferences

The enabled state survives reboot and ETC → SETS preset/backup restore; factory default is ON. Connection negotiation and held controller keys are transient. Payload: one byte, version 1.

The app registers app-owned serialization, load and optional post-initialization callbacks through `TOERN_APP_PREFERENCES`. The framework owns versioned storage, write deferral, CRC checks and SETS integration. Changes become durable once audio is idle; stop playback and allow settings to settle before removing power.

Touch 1 uses the framework's default exit to APPS; NOVATION needs no custom touch callback. `test_song_lpad_controls.py` covers the local blue exit indicator and button guards.

Displayed app names are independent of stable firmware IDs, source folders and build flags; those remain unchanged so existing preferences and build profiles keep working.
