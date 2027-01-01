---
sidebar_position: 2
title: Data model
description: Note grid, Device (SMP), GlobalVars (GLOB), and song arrangement.
---

# Data model

Music and session state live in a few global structures. UI and MIDI are views/controllers over this data.

## `Note` — one grid cell

```cpp
struct Note {
  uint8_t channel;      // 0 = empty; else voice/channel id
  uint8_t velocity;     // 0–127 internally
  uint8_t probability;  // 0–100
  uint8_t condition;    // conditional trigger encoding
  uint8_t midiPitch;    // 0–127 preserved MIDI pitch; 255 = derive from Y
} __attribute__((packed));
```

Each pattern keeps only the notes that are set, at most **512 notes**. Eight A–H resident banks plus one unpublished staging bank live in RAM2. The live grid is a view of the active bank:

```cpp
DMAMEM NoteBank noteBanks[9];
NoteGridView note = &noteBanks[0];
```

Each stored note records its step, row, and the five-byte `Note`. Different voices may share the same step and row. The same voice still has at most one note on that cell. A new note is refused when the bank already holds 512 notes; editing an existing note still works. Copy, undo, and page scratch banks use the same 512-note store.

- **X** is step (across pages × matrix width).
- **Y** is row / pitch lane on the matrix.
- Empty cells use `channel == 0`.
- The grid shows the focused voice when that voice is on the cell, otherwise one of the stored voices. Simple notes view draws each voice on its home row, so shared voices stay visible there.
- `midiPitch == 255` keeps the historical row-derived pitch. With
  `MIDI > FOLD` off, recorded SEL/MIDI notes store their absolute incoming
  pitch here while Y remains a folded display/edit position.
- Condition bytes `1,2,4,8,16,17–20` encode loop conditions, `21` is F/F
  fill, and `22` is G/L destination-note glide/legato. Unknown values should
  fall back to always-trigger behavior rather than becoming sparse implicitly.

UI often maps displayed velocity (1–16 rows) to MIDI-ish 1–127 with `mapf`.

## `Device SMP` — pattern / project bag

`EXTMEM Device SMP` holds the loaded project’s non-grid settings, including:

| Field area | Meaning |
|------------|---------|
| `bpm`, `file`, `pack` | Tempo, pattern id, samplepack id |
| `wav[]`, `samplePathRel[][]` | Sample browser selection + custom paths |
| `param_settings` / `filter_settings` / `synth_settings` | Per-channel parameter tables |
| `mute[]`, `channelVol[]` | Mutes and live voice levels. P-MODE PAGE recalls tagged levels from `param_settings[ch][6..9]`; GLOB uses live levels and `globalMutes[]` across all pages. |
| `globalMutes` / `pageMutes` | Mute behavior depending on pattern mode |
| `sp0Active[]` | Samplepack-0 (per-voice custom sample) flags |
| `songArrangement[64]` | Song mode: page number per arrangement slot |

Placing `SMP` in **EXTMEM** (PSRAM) keeps DTCM (RAM1) free for hot code/data.

## `GlobalVars GLOB` — cursor & edit context

`GLOB` tracks ephemeral editor state: current channel, page, cursor `(x,y)`, velocity, copy/paste, seek/trim positions, note-shift amounts, subpattern index, etc.

Playback page vs edit page can diverge (e.g. FLOW mode follows `beatForUI` for the visible page while playback owns `GLOB.page` carefully — see comments in `loop()`).

Voice mode (`voiceMode`, MODES → VMOD) gives each channel its own loop length: the highest page that contains any cell of that channel. The transport cycle is the longest voice. At global page G, voice C reads page `((G − 1 + offset) mod len) + 1` in the same column. The offset is set when the page encoder cues that voice: encoder 3 by default. Notes are matched by `note.channel`, so pitches on other rows stay with the voice. While it is on, FLOW and pattern-mode page lock do not steer playback or the page dots. LOOP is ignored for voice lengths except in **SINGLE**: with VMOD on and LOOP > 0, the focused voice’s cycle follows LOOP so live record / input / play have a fixed page span before notes fill those pages. Song mode is left alone. The page encoder steps only pages that contain the current voice (full range if the voice is empty). Changing voice snaps the edit page to that voice. Encoder 4 does not change pages while voice mode is playing. Condition repeats count that voice’s wraps (`voiceLoopCount`).

## Song mode

- `songModeActive` — follow arrangement instead of a single pattern loop.
- `SMP.songArrangement[i]` — page number in the current pattern at song position `i` (0 = empty).
- `currentSongPosition` — arrangement cursor.

## Persistence

Patterns and settings are written through file-operation helpers (`toern_fileoperations.ino`) and autosave paths triggered from UI/transport (often deferred so SD I/O doesn’t land inside an ISR). EEPROM is used for a smaller set of device preferences (menu address constant `EEPROM_MENU_ADDR`, pulse-clock settings, etc.).

Pattern files retain the legacy `4096 × 4-byte Note` prefix, `FF FE` marker,
and raw `SMP` payload. New saves append an optional `TPIT` version-1 extension
containing one `midiPitch` byte per grid cell. The first note of each cell, the
lowest channel, stays in that prefix. Every further note on the same cell is
appended after the existing `TPIT` and `TSUB` tails as `TNOT` version 1.
Older firmware ignores that extra tail. Old files still load: each occupied
grid cell becomes one stored note. A file with more than 512 notes is rejected.
New firmware treats files without the pitch extension as row-derived.

## Invariants worth preserving

- Treat `channel == 0` as empty; reset its probability/condition and
  `midiPitch` metadata rather than leaving orphan state.
- Prefer updating `note`/`SMP` first, then redraw — LEDs should mirror state, not invent it.
- Large buffers belong in `EXTMEM` / `DMAMEM`, not as function-local `static` arrays (those land in RAM1).

Saves use destination-specific `patterns/<n>/<n>.txt.tmp` / `.bak` (or `patterns/autosaved.txt.tmp` / `.bak`). A valid destination wins; recovery otherwise validates a complete temporary file or the previous generation. Shared `pattern.tmp` is not promoted. A manual save of an empty grid writes a valid empty numbered pattern. Deletion is a separate confirmed action that removes the selected family and its temporary/backup generations. Autosave still stores an empty session. Loading stages the full note/settings payload before replacing live state.

## Recall and boundaries

PATT uses slots **1–999** as `patterns/<n>/<n>.txt` (+ B–H companions); slot **0/A** loads `patterns/autosaved.txt` and is load-only. KIT uses `kits/<n>/` folders **1–999**, with **0** as the scratch/custom-sample kit. A pattern stores notes, sound settings, mutes and the 64-slot page arrangement, but not sample PCM. Loading it does not reload sample buffers: load its matching KIT separately.

Encoder 3 on PATT toggles applying loaded sound settings to audio objects. Sideload preserves the live sound settings in memory and in the audio engine while notes, BPM, mutes and arrangement load. It resets OFF on each browser visit/file selection; normal loads apply saved sounds. There are no `.dat` files or sidecars.

Pausing playback and successful sample loads request a foreground autosave with a five-second cooldown after success. The optional [playback checkpoint](../subsystems/sd-storage) is disabled by default to avoid SD stalls. The physical power switch does not save. Pattern loading stages the complete base payload before changing live state; legacy files without `TPIT` remain readable.

SONG holds **64 page assignments within the current pattern**, not saved pattern IDs. Clearing an assignment leaves later slots in place. Standard sequencing holds 256 steps: eight pages × 32 columns on the current panel (16 pages × 16 columns on legacy panels). PMD OFF advances pages, ON loops the selected edit page; SONG and NEXT select their existing alternate playback paths.
