---
sidebar_position: 4
title: SD & storage
description: Pattern files, samplepacks, and the serial SD server.
---

# SD & storage

The Micro SD card holds samples, patterns, and settings. Firmware never exposes USB mass storage; file transfer uses a **serial protocol** from any screen after a host opens the serial port.

## Firmware pieces

| File | Role |
|------|------|
| `toern_fileoperations.ino` | Pattern/project load & save, autosave integration |
| `toern_sample.ino` | Sample file reads, preview, audio-safe yields |
| `toern_sd_serial.ino` | USB serial file server (`list` / `put` / `get` / …) |
| `toern_helpers.ino` | Browse list building, path helpers |

## Host tools

- Browser: [sdtool.tyng.app](https://sdtool.tyng.app) (Web Serial)
- CLI and local browser server: `tools/sdtool/toern_sd.py`

Protocol details belong with those tools; the device side is `sdSerialServerPollNeedSdHint()` whenever a host program has the port open.

## Rules of thumb

- Don’t mount/unmount the card while powered if the firmware assumes a stable volume — users are told to insert/eject powered off.
- Autosave and settings backup should stay in `loop()`, often deferred after UI.
- During SD I/O with audio running, use the `sdIo*` helpers so the codec keeps ticking.

## Card layout and save semantics

Current on-card layout (one folder per pattern number — not a flat `patterns/` dump):

- `patterns/<n>/<n>.txt`: binary patterns (notes + sound settings + mutes + page arrangement). Companions are `patterns/<n>/<n>-B.txt` … `patterns/<n>/<n>-H.txt` (A is the unnamed primary file). `patterns/<n>/<n>.sub` stores saved letter and page occupancy only.
- `patterns/autosaved.txt`: session recovery, independent of the last numbered slot (stays at the `patterns/` root, not inside a number folder).
- `kits/0/`: scratch/custom samples; `kits/1/` … `kits/999/`: kits, each with `1.wav` … `8.wav`.
- `samples/`: browser library; it is not embedded in a pattern.
- `presets/<ch>/<nnn>.pset`: synth filter presets (ch 11/13/14).
- `settings.txt`: device-preference backup; the filename does not make a binary pattern editable text.
- Migrations still present (kept until explicitly removed): read fallbacks + wipe targets for flat `patterns/<n>.txt`, root `N.txt`, and root kit folders `N/`. Boot only ensures `patterns/` + `kits/` and moves root `autosaved.txt` into `patterns/`; it does not bulk-rename every legacy pattern.

Pattern saves validate `<destination>.tmp`, keep the previous generation as `<destination>.bak`, then install the new file. Recovery prefers a valid destination, otherwise a valid destination-specific temporary file or backup. The old shared `pattern.tmp` is not promoted because it has no slot identity. Loading stages the complete payload before changing notes/settings.

Saving an empty grid manually writes a valid empty numbered pattern; deletion is an explicit confirmed action. Autosave preserves an empty session. The five-second foreground cooldown starts after a successful foreground autosave. The power switch simply cuts power; it does not trigger saving.

With the optional build flag `-D TOERN_PLAYBACK_CHECKPOINTS=1` (off by default to avoid SD stalls) during DRAW or SINGLE playback, the firmware checks the grid, settings, slot and
deletion mask every 30 seconds. The first eligible check saves a session snapshot.
Subsequent checks skip unchanged snapshots. The writer processes one filesystem
step or up to 512 bytes per loop pass and validates the temporary and installed
files. Edits during a write enter the next snapshot. Playback saves are silent
and independent of the pause acknowledgement. Recording, SD preview, kit saves,
host transfers, performance mode and bank transitions take priority. A card with
long write or rename latency can still delay a loop iteration.

KIT saving runs cooperatively **during playback**. Overwrite discovery, file
open/close/rename and data transfer happen in separate loop passes. Each transfer
is at most **2 KB**, using an internal-RAM transfer buffer with interrupts enabled.
RAM copying and its corresponding write share a pass; there is no artificial
inter-operation delay. MIDI and
controls run between passes. PATT and KIT transfers share the renderer in
`platformio/src/toern_storage_visual.h`, including KIT loading at boot. It shows the menu
icon, a green outward load arrow or red inward save arrow, percentage and progress
bar. Completion reveals a green check or red X without text or blocking delays.
Pause-triggered autosave reveals a white check over the current screen only after
an actual successful write; its result does not clear the frame or paint a black
background. Cooldown skips show no check. The 32×16 (`led == 2`) and 16×16 (`led == 1`)
layouts have separate spacing. Background KIT progress leaves DRAW usable, and
resumes after any pause-autosave acknowledgement.
`_debug/tests/test_storage_visual.py` checks real icon/font pixels, bounds and animation
colors on both sizes; `_debug/tests/test_storage_feedback.py` checks progress and
autosave feedback timing.
Only the raw aligned transfer buffer is `DMAMEM`; the writer state and `File`
objects live in normally initialized RAM. Teensy's DMA section is `NOLOAD` and
cannot hold a statically initialized writer object. The compiled placement is
checked by `_debug/tests/test_audio_graph_memory.py`.

The writer stages all eight WAVs as `<voice>.wav.kit-tmp` and checks their full
read-back CRC before installing any of them. It exports current loaded PCM,
including custom samples whose deferred SP0 copy is still pending; KIT 0 cannot
delete its own input. Existing primaries move to `.kit-bak` during installation.
Write/validation failures leave the old kit intact; failed installs and
cancellation attempt rollback. Navigation and sound-control edits can continue;
recording or replacing a sample cancels an in-progress save. A committed save
does not relabel newly loaded samples. Kit-ID/SP0 EEPROM persistence waits for
stopped, settled audio; disk saving itself continues during play.

Each newly saved non-empty KIT WAV can include an optional `tsrc` RIFF chunk
after its PCM data: a 128-byte, null-terminated path relative to `samples/`.
The writer snapshots the loaded voice's source, not the browser/preview row.
Metadata is staged, CRC-verified and rolled back with the audio in the same WAV;
there is no separate source-map file that could get out of sync. PCM stays at
offset 44, and the data-chunk size excludes metadata. KIT loading restores that
path and its loaded identity; entering SMP selects the original directory/file
when available, with the white `>` mark. Returning after previewing a neighbour
selects the loaded source again. Missing sources fall back to ordinary browsing;
the KIT's own PCM remains playable. Legacy KITs without metadata cannot reveal
their original source filenames; load the original WAVs and resave the KIT to
add that information. Recorded/unknown sources are left without a browser origin.

A card operation can still take longer than its usual latency; a sector budget
is not a hard real-time guarantee. Power loss across the eight renames is **not
atomic**. A subsequent save can recover a missing primary from its `.kit-bak`;
ordinary kit loading does not perform a whole-kit transaction recovery.
Regression: `python3 _debug/tests/test_kit_save_audio.py`. PATT save does not save sample
audio, and PATT load does not reload the matching KIT.

Hardware validation of the 2 KB writer saved KIT 500 twice while the current
339-note pattern continued playing: approximately 11.5 seconds to the OK display
and 12.7 seconds including that display on the repeat. Both USB recordings had
no capture errors; peak measured audio CPU was about 32%. These timings depend
on sample lengths and the SD card, and do not establish identical load/save
speed or an exhaustive audio-quality result.

## Synth filter presets

`toern_fileoperations.ino` owns PSET files: `presets/<ch>/<nnn>.pset`, ch=11/13/14 and nnn=001…099. `saveVoicePreset()` and `loadVoicePreset()` handle that voice's filter/synth/parameter settings. Saving uses the pattern transaction helper with temporary/backup files and validation. Presets are separate from numbered patterns, sample kits and global preferences. Keep each voice's selected slot independent.

Sample V gain remains part of the existing binary pattern layout; its tagged spare-slot representation does not change `sizeof(Device)`. See [firmware edits](../contributing/firmware-edits#sample-voice-gain).

### Sound settings and sideload

PATT entry and each file-selection change default to loading saved sound settings (`SMP_LOAD_SETTINGS=true`, sideload encoder position 0). Turning encoder 3 clockwise enables sideload for that selection (position 1, red triangle), retaining current samples, effects, envelopes, synth settings and volumes in RAM and live audio. Counterclockwise disables sideload. Saving always captures current sound settings. Renderer-cache invalidation does not itself clear sideload.

### Browser confirmations

`toern_pattern_slots.ino` renders PATT/KIT overwrite and PATT/KIT/SMP delete confirmations; `toern_pattern_slots.ino` schedules the cooperative family jobs; `toern_fileoperations.ino` retains ordinary load/autosave and sample/KIT actions. NO is the initial choice; only encoder 4 accepts. Touch 2 cancels with a blue neutral-face animation. The action snapshots the destination and browser positions before the confirmation encoder is reused. SMP captures a bounded WAV path and rejects directories or traversal; KIT checks all eight WAV slots for occupancy. PATT deletion removes the entire A–H family and its `.tmp`/`.bak` generations, clearing live notes only if that family was loaded. A is removed last so failed companion cleanup retains the base file. Browser selection and SMP Seek End are restored after cancellation/deletion. The sample browser's physical encoder 2 maps to logical slot 2 when FN counters are restored.

AUTOSAVE is shown in full (AUTO/SAVE on 16 columns) and remains load-only in PATT. Recording and fast capture block confirmation actions. The simulator models deletion of bundled read-only assets for its current session; it does not modify the packaged files.

### Loaded file and browser selection

PATT selection lives in `loadSaveTrack.pos[3]`; browsing never changes `SMP.file`.
Load and Save As receive explicit destinations. Successful numbered loads use the
selected number even if the file contains an older embedded identity. Save As
serializes the destination identity and adopts it only after the transaction
commits; failed writes leave the live identity unchanged. Autosave retains the
live identity. Selecting an empty destination defers its identity until NEW is
actually generated.

The PATT browser indexes canonical A–H family filenames one directory entry per loop, once per visit
or storage revision. Rendering only consults the cache. AUTOSAVE availability is checked separately. Slot turns and slow SD/display frames reuse that index.
Saves, deletes and host SD mutations invalidate it; elapsed time does not.

### A–H file subpatterns

Enable `SETTINGS → SUBP` with encoder 3 (persistent, OFF by default) and load a numbered family. FN is capacitive T5 or external button D. Selection is independent of cursor row (`y == 16` is not required). In DRAW, FN + encoder 2
selects A–H without wrapping; FN + encoder 3 previews the populated pages of
the selected letter. Sounds and settings stay live. The centered letter/page
label is green for existing data and blue for an empty slot; another slot's
preview uses a yellow playhead.

Releasing FN requests the selection. Once validation and metadata preparation
finish, stopped playback installs it; playing playback waits for the PMOD:NEXT
boundary. Missing a boundary defers the switch. While stopped, the pending
letter/page overlay remains visible while waiting. While playing, that centered
label stays off and the committed letter/page is shown in the top-right.
FN + encoder 2 can retarget a switch that is still waiting. The displayed page,
cursor, and note edits stay on the selected page, including when that letter
has notes on a later page and page 1 is empty. VMOD previews use the selected
bank rather than the live voice-grid mapping, including correct shadowed-note
dimming.

Nine fixed RAM2 banks (`DMAMEM NoteBank noteBanks[9]`) hold one bank per letter A–H and one blank bank for family delete. Each bank stores at most 512 set notes.
Letter A owns bank 0, B owns bank 1, and so on. The active `note` grid points at the active letter's bank.
Loading or clearing a letter touches only that letter's bank. The playing bank is never cleared, borrowed, or reused as staging.
An empty letter is cleared in its own bank and stays empty when no saved file exists.
The active `note` grid is a pointer. The timing interrupt publishes a bank
pointer and small precomputed metadata; it never copies/scans the whole grid or
touches SD. `playNote` and the grid renderer redirect `note` through
`ToernNoteScope`, and that scope leaves a bank published during the callback in
place. Fixed-size grid initialization/metadata work runs in the main loop
with interrupts enabled. Returning to a resident letter does no SD reads.
Live edits remain in their resident bank when switching during playback.
Selecting the letter that is already playing shows that same bank and does not reload A.
While another letter is selected or queued, the grid draws that letter only.
Until its bank is ready the cells stay blank instead of showing the still-playing source.

When a numbered pattern is loaded and SUB-PATT is on, the active letter loads as usual and `patterns/<n>/<n>.sub` is read once into a RAM helper.
A second RAM copy keeps the last saved helper. Occupancy reads for the loaded family use that RAM helper.
Edits, copies, deletes, and newly loaded letters update the RAM helper immediately. PATTERN save and autosave write the helper, then replace the saved snapshot.
If the helper is missing, the RAM helper is built once from the family files and written on the next save or autosave.
PATT browsing of another number reads that number's helper file.

`platformio/src/toern_pattern_io.h` validates/serializes incrementally. Each job tick does
at most one 512-byte read or write, or one filesystem transition, then returns
to the application loop. MIDI, encoders and display can run between blocks.
A single SD operation still depends on card latency; this is a work budget,
not a hard real-time guarantee. Temporary writers use Teensy's
`FILE_WRITE_BEGIN` followed by an explicit truncate step; SdFat's `O_TRUNC` flag
must not be passed through the 8-bit `SD.open()` mode argument. Manual loads and foreground autosaves use the same compatible identity extension.

Automatic dirty-bank writes run only when stopped. New selection/transport
requests preempt those writes, retaining RAM data and cleaning incomplete owned
temporaries. Failures keep the dirty bank for a throttled retry. A staged slot
uses the same marker/size/pitch validation as ordinary patterns and tries its
primary, temporary, and backup generations. A valid backup is never mistaken
for a new blank slot; corrupt/unreadable data never replaces the live bank.

A uses `patterns/<n>/<n>.txt`; B–H use `patterns/<n>/<n>-B.txt` through `patterns/<n>/<n>-H.txt`. `…-A.txt` is ignored.
Family Save As and deletion are cooperative jobs too. Save As uses all resident
RAM letters (including live edits), copies uncached siblings with recovery,
and stages/validates all incoming files before installation. A failed rename
rolls back installed primaries. The target identity is adopted only after
successful installation/cleanup. Recovery-only destinations still require NO/YES
overwrite confirmation. Save As uses the shared progress and animated result
screen; deletion retains its wait indicator and animated result. Deleted blank letters
stay deleted until explicitly saved or edited. Autosave appends the eight-byte
`TSUB` identity extension after the pitch extension, preserving the family,
active letter, and deleted-letter mask without changing `sizeof(Device)`.
Shared-cell notes after the first note of each cell follow as a `TNOT` version-1
tail. Legacy autosaves without the identity extension restore A.

PATT dots extend through the last letter containing notes, with a minimum of A.
The loaded numbered family has a blue `>` beside its number, independent of
edits. Other destinations, NEW and AUTOSAVE have no marker; no dirty comparison
or additional storage reads run for this indicator.
For A/C with notes and B/D/E empty, the display shows three dots. Trailing empty
letters do not extend the count; internal empty letters remain included. Empty
files stay available for editing, loading, overwrite protection, and deletion.
The loaded family's current RAM contents override older disk contents, so an
empty active E does not force five dots. Other families' content summaries are
validated and cached in bounded read jobs, separate from the file-presence index.
An empty destination shows the loaded family's content extent in red.
The 32-column folder display leaves room for all eight A–H dots. These file
subpatterns are independent of the existing page/mute SUBPATTERN mode.

KIT browsing updates the selected number immediately. `platformio/src/toern_kit_browser.h`
waits 35 ms after the last turn, then probes at most one voice WAV per loop.
Availability (including empty slots and kits without voice 1) is cached for the
browser visit. Mode entry and save feedback invalidate the cache explicitly;
slow frames do not. `_debug/tests/test_kit_browser.py` covers this behavior.

With MCP compiled in, passive main-loop timing remains available through `PERF`
even after an idle run without a connected client. `loop_stalls` counts sections
over 50 ms; `last_stall_stage`, `last_stall_us`, `loop_max_us`, `stage_max_us` and
`temp_centi` help distinguish serial, background, render, storage and input work
from audio DSP usage. Explicit transfers and flashing/restoration can also
produce long sections: compare the counters before and after an idle test.
The counters perform no serial output, allocation or interrupt masking; replies
are sent only on request. They are omitted in the no-MCP build.

### Subpattern occupancy, explicit saves and Launchpad

Resident page occupancy is read from the actual note bank and current panel
width, using channels 1–16 as placed notes. Cached playback metadata does not
supply Launchpad/FN occupancy; it may describe an earlier width or edit.
Selector paint, the overlay label, and Launchpad SESSION read the RAM helper
and do not walk the grid or open sibling pattern files. A background scan
advances at most 256 cells per loop and performs no SD I/O. A missing helper
is filled cooperatively from family files, one reader tick at a time. A stopped
letter change also finishes clear, metadata, and the bank switch in that
background service. A pattern load finishes a pending background letter save
instead of treating that pending save as a storage failure.
Outgoing playback metadata is refreshed before publishing an ISR bank switch.
With SUBP enabled, the encoder page ceiling includes empty pages, so selecting
one from Launchpad does not snap back to the last occupied page.

An explicit same-number Save now uses the family transaction, just like Save
As: it includes dirty inactive banks, stages every source slot, installs them
only after validation, and rolls back originals if an install fails. A running
background slot write is safely abandoned first, retaining its dirty RAM bank,
rather than ignoring the Save request. Deleted blank inactive slots stay deleted.

Launchpad SESSION keeps every in-range cell visible/selectable. Notes use full-scale 7-bit RGB; empty pages use the lowest nonzero RGB values
that preserve their letter hue (components 1–3 versus full-scale 127). Current white and
queued blue blink phases alternate with that cell's normal background, including
the dim background for empty pages. See `test_file_subpatterns.py` and
`test_launchpad_subpatterns.py` under `_debug/tests` for occupancy, panel-width,
empty-selection, save/reload, rollback and LED regressions.

The 32×16 device selector also draws an eight-row/eight-page overview beside its
left-aligned letter/page label. A is the top row; H is the bottom. A saved page
with notes keeps its letter hue through `src/toern_subpattern_visual.h`; a saved
empty page is a dark blue `0x000023` dot. Every overview blink uses one 200 ms
phase. A page that has notes in the RAM helper but not in the saved snapshot
blinks red on that phase, and letter D returns to dark red `0x400000` while off.
The current cell blinks white, then its letter color, or red when that cell
is unsaved. The preview cell blinks blue, then its letter color, or red when
that cell is unsaved. When the cursor is on the current cell, that cell cycles
white, blue, then the letter color every 200 ms, or red while unsaved. Empty
current or preview cells return to the dark blue `0x000023` dot. Unsaved
letter D uses dark red `0x400000` on that rest phase. While the selector is open,
the chosen A–H row has a dim white `0x787878` frame and the cursor cell has a red
`0xff0000` square. The overview is inset one pixel from the right edge so those
frames can close; row H sits on `y=1`, so its lower edge is the panel boundary.
The grid remains an overlay: `FastLEDshow` restores the
underlying note matrix afterward. The 16×16 layout retains its compact centered
label.

Bank clear, metadata, page-copy metadata, and resident occupancy scans run in
256-cell slices on the main loop, including while playback continues. FN +
encoder 3 can change the preview page before that letter's bank is ready. The
loaded family paints occupancy from the RAM helper. A missing helper, or PATT
browsing of another number without a helper, still uses cooperative reads.
While selecting locally, a cold letter load finishes before any remaining helper
fill, preserving the one-read-per-loop budget. Returning to a resident letter
keeps that letter's bank and page mask. Rendering performs no filesystem
operations. Page copy and paste stay blocked while the subpattern
selector or preview is open, so an encoder push cannot write the live page.

Launchpad letter/page selection cancels old letter and page cues and compares
against the actual active bank inside one short audio/PIT guard. File cleanup
and encoder I/O run outside that guard. The requested page is frozen alongside
the pending slot before publishing `subpatternReady`; PIT, the Launchpad cue and
the device label use that frozen page. The committed page/cursor are also kept
until foreground encoder synchronization, so a stale hardware-counter read
cannot overwrite the just-committed selection. Regression tests inject a bank
commit immediately before the input guard and cover both A1/B4 race directions.

### Launchpad Stop/Solo/Mute page copy

In SESSION, holding Stop/Solo/Mute and pressing a pad snapshots the
currently playing page into that letter/page destination; stopped playback uses
the edit page. The source bank and page notes are captured under one short PIT/
audio guard before file cleanup. Cold destination banks load cooperatively, then
only the destination page is replaced. Other pages and note metadata survive.
No activation is queued; pending activation is canceled so the source keeps
playing. Copies enter the normal dirty-bank save path, including explicit family
Save. A transient COPY overlay covers cold-load preparation. After completion,
both source and destination cells briefly blink yellow. A standalone Stop/Solo/Mute
tap toggles mute-all on release; releasing after a copy does not mute. The right
arrow remains ordinary page navigation. Disconnect
clears modifier state. MIDI RGB LED messages keep every component within 0–127.

### PMOD live gain and per-letter page mutes

P-MODE encoder 2 selects PAGE or GLOB. GLOB uses the live levels in
`SMP.channelVol` and the same `globalMutes` as OFF, even across A–H switches.
Mute edits in GLOB affect playback and the editor together, including a queued
NEXT page. Switching back to PAGE restores the saved page levels and mutes. PAGE stores four groups of four
5-bit voice levels (0–16) in the existing sound slots `param_settings[ch][6..9]`.
Each group is an exact integer float tagged with `0xA00000`. Untagged/invalid
values inherit the live level. The first edit seeds the other pages for that
voice. Page levels are shared across A–H letters, like the sound settings.
The edit knob follows the visible page; NEXT and SONG apply the playing page
before its first note. External-fader velocity gain remains live. Turning a
voice fully down sets its mute, matching P-MODE OFF; raising the level unmutes
it. A button mute at an audible level remains a note gate until encoder 2 turns
that voice. The turn unmutes as soon as the level is above zero, including a
turn that cannot raise a level already at 16.
Launchpad page changes no longer
copy the destination/playing page's mute map into the outgoing edit page. PMOD
mute controls do not zero the shared live fader level; stationary bottom-fader
polls do not overwrite newly selected pages. A real fader movement still takes
physical control. Global-mode fader ownership is unchanged.

Each resident A–H metadata bank keeps its own 16×16 mute map. Cold reads copy
only the boolean page-mute settings window, not saved volume or DSP settings.
The generic reader normalizes those bytes to booleans. ISR publication restores
the bank's small mute map alongside its note metadata; foreground changes update
the active bank under the same guard, including while a switch is queued. Dirty
bank writes and family saves serialize each letter's own map. Page copy includes
the source page's mute flags and preserves all other destination pages.

Launchpad mute-all is a temporary global playback gate. It does not rewrite
stored page maps and therefore stays muted across letter changes without
permanently changing those letters' mutes. Regression coverage is in
`test_launchpad_pmod.py`, `test_fader_controls.py`, `test_mute_controls.py` and
`test_file_subpatterns.py`.
