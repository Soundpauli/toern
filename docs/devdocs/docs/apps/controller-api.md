---
title: Controller API
description: Complete external-controller voice, transport, grid, subpattern, notification, and overlay functions.
---

# Controller API

Include `toern_app_controller.h` alongside `toern_app_api.h`. These operations let an app implement an external controller without reaching into sketch globals. The app owns its protocol, device discovery, mappings, LED feedback, enable screen, and background polling. There is no device-independent MIDI/USB receive callback in `ToernApp`.

The functions below are all declarations in the controller header. Ordinary operation functions can be used without registering a notification provider. Use valid voices and [one-based grid/page coordinates](./api-reference#data-and-indexing); these are low-level services, and not every function checks every lock or upper bound.

## Voices, volume, and mutes

| Signature | Behavior |
| --- | --- |
| `bool appControllerGetChildLock()` | Current child-lock state |
| `unsigned appControllerGetCurrentChannel()` | Currently selected voice |
| `void appControllerSelectVoice(unsigned ch)` | Select sample voice `1..8` and its home cursor row |
| `void appControllerNudgeVoice(int dy)` | Move through supported sample/synth voices without wrapping; respect disabled voices, child lock, and app pause requirements |
| `unsigned appControllerGetChannelVolume(unsigned ch)` | Effective `0..16` level, including external-fader live state where applicable |
| `void appControllerSetChannelVolume(unsigned ch, int vol)` | Set sample voice `1..8`, clamped `0..16`; physical fader ownership can block the write |
| `bool appControllerGetMuted(unsigned ch)` | Editor/UI mute state |
| `void appControllerSetMuted(unsigned ch, bool muted)` | Apply shared mute behavior, including page mutes and fader ownership; use supported voice IDs |
| `void appControllerApplySoloMute(unsigned ch, bool muted)` | Apply a temporary solo gate without clobbering controller/fader override levels |
| `bool appControllerSliderOwnsChannel(unsigned ch)` | True when a physical fader owns the channel away from its bottom mute stop |
| `uint32_t appControllerGetVoiceColor(unsigned ch)` | Active sample-voice color in `0xRRGGBB` for `1..8`; zero otherwise |

On external-touch/fader hardware, a fader in mid-travel owns its live level; a parked fader can allow controller takeover. In page-pattern mode, a page mute is a note gate rather than a write to shared live gain. Use these functions rather than combining raw channel-level and fader writes yourself.

## Transport and screen context

| Signature | Behavior |
| --- | --- |
| `void appControllerTogglePlayPause()` | Start playback from the start, or pause once the playback debounce interval has passed; blocked by apps that pause sequencing |
| `bool appControllerIsPlaying()` | Current play state |
| `void appControllerToggleMuteAll()` | Toggle a temporary global gate independent of stored page/letter mutes; blocked by child lock |
| `bool appControllerMuteAllActive()` | Current temporary global mute gate |
| `bool appControllerInDrawMode()` | Current mode is DRAW or SINGLE |
| `bool appControllerIsSingleMode()` | Current mode/state indicates SINGLE |
| `void appControllerEnterDrawMode()` | Enter DRAW unless already in DRAW/SINGLE or blocked by an app pause requirement |
| `void appControllerToggleSingleMode()` | Toggle DRAW/SINGLE, respecting child lock and app pause requirements |

## Cursor, pages, and notes

| Signature | Behavior |
| --- | --- |
| `void appControllerNudgeCursor(int dx, int dy)` | Move/clamp the cursor, enter the editor as needed, and synchronize edit page/encoders; blocked by child lock/app pause requirements |
| `unsigned appControllerPageStepCount()` | Steps per page, normally 32 or legacy 16 |
| `unsigned appControllerEditPage()` | One-based selected edit page |
| `unsigned appControllerPageCount()` | Currently reachable edit-page count |
| `void appControllerSetEditPage(unsigned page)` | Clamp/select a page and synchronize cursor, encoders, voice/page cue state as appropriate |
| `void appControllerFocusGridCell(unsigned step, unsigned row)` | Set cursor and relevant editor encoders; caller must validate upper bounds |
| `unsigned appControllerCursorStep()` | Global cursor step |
| `unsigned appControllerCursorRow()` | Cursor row |
| `unsigned appControllerPlayheadStep()` | Display playback step, or zero when stopped |
| `unsigned appControllerPlayheadPage()` | Page of playback step, or edit page when stopped |
| `uint8_t appControllerNoteChannelAt(unsigned step, unsigned row)` | Channel at a working-grid cell; zero for an empty/invalid cell |
| `void appControllerToggleNoteAt(unsigned step, unsigned row)` | Apply DRAW/SINGLE paint/unpaint behavior, synchronizing cursor/page. Editable rows are `1..15`; blocked in output-performance view, image mode, child lock, or an app pause context |

The general note-grid allocation has 16 rows, while this controller toggle helper intentionally supports rows `1..15`. It follows current DRAW/SINGLE brush rules, not an arbitrary supplied channel. In DRAW, sample home rows select their corresponding voice; in SINGLE, it toggles the selected voice.

## Subpattern / keys cells

Slots use the framework's zero-based subpattern letter index, `0..7` for A–H; pages remain one-based. Letter mask bit `slot` represents that letter, and page mask bit `page - 1` represents that page. These functions work with the existing file family and its storage workflow, not an arbitrary file path.

| Signature | Behavior |
| --- | --- |
| `uint8_t appControllerCurrentSubpatternSlot()` | Current subpattern slot |
| `uint8_t appControllerCurrentFileLetterMask()` | Bitmask of letters present in the current file family |
| `uint16_t appControllerSubpatternPageMask(uint8_t slot)` | Page-content bitmask for a slot |
| `unsigned appControllerKeysPageCount()` | Reachable keys pages in the current file; one under child lock |
| `bool appControllerCuedKeysCell(uint8_t &slot, unsigned &page)` | Whether a cell is cued; supplies slot/page through references |
| `void appControllerSelectKeysCell(uint8_t slot, unsigned page)` | Select/cue a cell through the shared subpattern workflow |
| `bool appControllerCopyKeysCell(uint8_t slot, unsigned page)` | Request copying the active page into a destination cell without activating it. Success means request acceptance, not completed durable storage |

## Notification and overlay provider

An optional static `ToernController` can receive framework notifications. There is one provider slot; `appRegisterController` accepts the same pointer again, rejects null or a different provider, and has no unregister/replacement operation. NOVATION occupies the slot in builds that include it. Poll your backend from an app background callback; `begin` alone does not provide a recurring event pump.

| `ToernController` callback | Responsibility |
| --- | --- |
| `void (*begin)()` | Initialize the controller backend when the host starts it |
| `void (*noteFlash)(unsigned channel)` | Record note activity for later feedback. This can run from a playback timer; only bounded state updates here |
| `void (*stateChanged)()` | Mark controller feedback/state for refresh |
| `void (*pageCopied)(uint8_t sourceSlot, unsigned sourcePage, uint8_t targetSlot, unsigned targetPage)` | Receive page-copy notification with source/destination coordinates |
| `bool (*keysViewActive)()` | Report whether the controller keys view is active |
| `void (*drawOverlay)()` | Render the controller's matrix overlay from UI context |

All six callbacks may be null. Defer USB/I²C transfers, SD access, allocation, and LED flushing from timer-reachable callbacks to background work.

| Signature | Behavior |
| --- | --- |
| `bool appRegisterController(const ToernController *controller)` | Register the single notification/overlay provider |
| `void appControllerBegin()` | **Host dispatcher:** invoke `begin` when present |
| `void appControllerNoteFlash(unsigned channel)` | **Host dispatcher:** report a voice trigger |
| `void appControllerStateChanged()` | **Host dispatcher:** report state/feedback invalidation |
| `void appControllerPageCopied(uint8_t sourceSlot, unsigned sourcePage, uint8_t targetSlot, unsigned targetPage)` | **Host dispatcher:** notify the provider about a copied page |
| `bool appControllerKeysViewActive()` | Query provider view state; false when absent |
| `void appDrawControllerOverlay()` | **Host UI dispatcher:** invoke the overlay renderer when present |

Do not invoke the host initialization/event/render dispatchers every app loop. Register callbacks once and let the framework dispatch them. [NOVATION's README](https://github.com/Soundpauli/toern/blob/main/platformio/apps/launchpad/README.md) shows the separation between shared controller operations and app-owned USB protocol/UI.
