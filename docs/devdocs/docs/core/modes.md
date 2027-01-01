---
sidebar_position: 1
title: Modes
description: How Mode structs drive encoder ranges and UI behavior.
---

# Modes

Almost every screen is a `Mode` instance. The global `Mode *currentMode` tells the rest of the firmware what the four encoders mean and which drawing path to take.

## `Mode` shape

Defined in `toern.ino`:

```cpp
struct Mode {
  String name;
  unsigned int minValues[4];
  unsigned int maxValues[4];
  unsigned int pos[4];       // current encoder positions
  uint32_t knobcolor[4];
};
```

When `switchMode(newMode)` runs, it stores `oldMode`, updates `currentMode`, and rewrites each encoder’s min/max/counter/RGB from the mode’s fields.

## Named modes (non-exhaustive)

| Mode variable | Name string | Typical job |
|---------------|-------------|-------------|
| `draw` | `DRAW` | Paint notes on the grid |
| `backingTrackMode` | `BACK` | Exclusive stereo WAV playback from SD |
| `touchyMode` | `TCHY` | Five-pad sample performance with existing voice players |
| `singleMode` | `SINGLE` | Single-voice / focused editing |
| `filterMode` | `FILTERMODE` | Per-channel FX / synth params (sliders) |
| `velocity` | `VELOCITY` | Note detail: velocity / probability / condition / voice volume |
| `noteShift` | `NOTE_SHIFT` | Transpose / shift notes |
| `set_Wav` | `SET_WAV` | SMP: sample browser / assign |
| `recordMode` | `RECORD_MODE` | Record into a sample slot |
| `set_SamplePack` | `SET_SAMPLEPACK` | KIT: sample-kit selection |
| `loadSaveTrack` | `LOADSAVE_TRACK` | PATT: pattern load/save |
| `menu` | `MENU` | Top-level menu shell |
| `songMode` | `SONGMODE` | Song arrangement |
| `subpatternMode` | `SUBPATTERN` | Subpattern / mute-related UI |
| `bpmMode` | `BPM` | Tempo / clock source / brightness |
| `newFileMode` | `NEW_FILE` | Genre generator after loading an empty numbered slot |

## How input finds the right handler

1. Hardware callbacks / polling update encoder counters.
2. `checkMode` / button chord logic decides whether to `switchMode`.
3. Mode-specific branches in `toern.ino` (and UI files) read `currentMode->pos[i]` and mutate `note` / `GLOB` / `SMP`.
4. Draw code compares `currentMode == &draw` (pointer equality) to pick the correct LED rendering.

Pointer comparison against the global mode objects is the canonical check — don’t compare `name` strings in hot paths.

## Adding a mode

1. Declare a `Mode myMode = { ... }` next to the others.
2. Wire an entry gesture (button combo, menu item, encoder hold).
3. Handle encoder deltas while `currentMode == &myMode`.
4. Add drawing in `toern_ui.ino` (or a dedicated helper).
5. On exit, restore encoder config for the destination mode (`switchMode` already rebinds ranges).

## Operator labels and gestures

Menu labels are **PATTERN, KIT, SAMPLE, BPM, VOLUME, SETTINGS, REC, MIDI, MODES, ETC, APPS**. The BPM screen uses internal mode `bpmMode` with the name `BPM`; output volume is handled separately by VOL. Tap touch 1 to toggle DRAW/SINGLE on a sound voice; tap touch 2 to open the menu. The short touch-1 chord grace period lets the second pad join a sample-browser/filter gesture; it is not a hold requirement. Note detail maps encoders 1–4 to velocity, probability, condition/ratchet and whole-voice volume.

In DRAW or SINGLE, FN + encoder 2 long press generates a companion part. This does not require PREFS → SUB-PATT and is not limited to the page row. SINGLE regenerates the selected channel on the current page while preserving other channels. DRAW preserves every populated channel on the current page, including note metadata, and generates only selected empty channels. Existing notes inform harmonic and groove analysis; other pages remain unchanged. Another voice on the chosen row stays, and the generated note is added beside it. The same voice still cannot share a cell: that note moves within four rows, or it is skipped when none of those rows is free of this voice. AGENT performance pages still keep one note per cell. FN + encoder 2 short press undoes the last generation on that page (one level), restoring the pre-generate notes. SUBP still uses FN + encoder 2 *turn* in DRAW to pick A–H.

Every playable voice uses matrix home row `channel + 1`, and that row sounds C4 (MIDI 60) with a neutral octave register. Native CH11 notes previously used row 12 as home and sounded one octave higher; native CH13/14 homes were rows 2/3 at C3. Keyboard C4 with FOLD off matches the painted home on all voices. FOLD still maps into the 15-row window while keeping pitch class.

See the [handbook controls](https://handbook.toern.live/controls.html) and [note detail](https://handbook.toern.live/note-detail.html) for complete gestures.

TOUCHY is launched with MENU → APPS → TCHY, is OFF after reboot, and stops sequencer playback. Touch 1–5 trigger voices 1–5 without writing notes. Encoders 1–4 edit the last pad-triggered voice’s pitch, velocity, reverb (where available), and highpass. Channel volumes stay full while enabled and are restored on disable. Short presses open SMP for voices 1–4. Hold encoder 1 to fast-record into the last pad-triggered voice and release to stop; recording does not change pattern notes. Hold encoder 3 for the last pad-triggered voice’s FILTER, and encoder 4 for the main menu. Existing browser/filter exits return to TOUCHY while it is the enabled home app.

## Performance-fill arbitration

With DRAW stopped, pressing Touch 4 auditions the voice and toggles the note at
the cursor once. Holding the pad does not repeat the edit. The transport and copy
rows stay protected. During DRAW playback Touch 4 auditions without editing.
SINGLE keeps its pitched audition when stopped and its live base-pitch hit when playing.

`pollTouchFillChord()` selects capacitive **touch 4+5** when `exttouch=false`, or external **C+D** when `exttouch=true`. It runs before REC/button handling and FN dispatch. `handleTouchFillChord()` accepts only during playback, outside TOUCHY and sample capture. It consumes the remaining held input until both release, preventing FN/audition or REC fallthrough. Requests capture the selected voice, not the future cursor selection.

`touchFillPendingMask` accumulates voices. `servicePendingTouchFill()` starts them together on the next page downbeat. `touchFills[ch]` owns independent timing, so re-requesting a voice does not reset others. Duration is `2 * maxX` sequencer steps, with the five-section `fillHitDue()` cadence. `currentFillStepStart()` rounds forward to the step boundary to avoid callback-order offsets.

`serviceFillStepBoundaries()` owns completion; the fill subtick timer must not clear the state early. At the exact following downbeat it queues one velocity-127 drop per voice. `triggerPendingFillDrops()` runs after normal grid/synth finishing work so a lower-velocity grid hit cannot replace the drop. Grid F/F demotes its trigger condition to normal on completion; requested fills never write the grid. Pause/start calls `resetTouchFills()` to cancel queued fills and drops.

The centered FILL overlay stores the requesting voice and expires after 1000 ms. `FastLEDshow()` composes it at presentation time; it must not alter the retained menu/grid framebuffer.

## Synth preset mode

`loadSavePreset` / `LOADSAVE_PRESET` is reached through SMP on ch11/13/14, displayed as **PSET**. Encoder 4 selects 1–99, encoder 1 loads, encoder 2 saves, encoder 4 short exits. Sample voices still enter `set_Wav`. Presets are scoped to each synth voice; see [SD storage](../subsystems/sd-storage).

## BACK: exclusive SD backing-track player

`MENU → APPS → BACK` (encoder 4 click) enters the standalone player in
`toern_backing.ino`. Entry pauses the sequencer, stops preview/voices and mutes
all instrument buses. A dedicated early branch in `loop()` polls only BACK
controls and its browser/display. MIDI input is discarded; MIDI clock output
and analog input callbacks are suppressed. Touch 1 stops the track and returns
to DRAW. Other instrument functions, remote control and SDTool are unavailable
until exit; the sequencer does not restart automatically.

Touch 3 opens the folder picker, temporarily pausing playback. Turn encoder 4
to choose a subfolder, click it to enter, click encoder 1 to go up, and click
encoder 3 to use the current folder and start its first WAV. Touch 3 cancels the
picker and resumes a previously playing track. Touch 1 exits BACK even from the
picker. Lists are case-insensitively sorted, non-recursive and limited to 128
entries with names shorter than 128 bytes; overflow reports `FULL!` / `NAME!`
instead of silently using a partial playlist. Empty track folders report `EMPTY`.

| Control | Player action |
| --- | --- |
| Encoder 1 click | Previous track (first track restarts at the beginning) |
| Encoder 2 click | Toggle elapsed / remaining time |
| Encoder 3 click | Play / pause; restart after EOF |
| Encoder 4 click | Next track (last track restarts at the beginning) |
| FN rising edge | Toggle repeat of the current track |
| Touch 4 rising edge | Toggle Auto Next |

Loop takes priority over Auto Next. With Loop off, Auto Next stops after the
last track. Neither setting is saved to EEPROM. On the 32×16 display, track
names bounce within columns 1–16 at 50 ms/pixel, pausing at each end; the last
glyph reaches the edge before the scroll reverses. White time stays fixed within
columns 17–32. Directory names are yellow; the browser’s USE action is green.
The previous, play/pause and next icons sit above encoders 1, 3 and 4 in the bottom band; Loop and
Auto Next indicators use the middle band.

`AudioPlayBackingTrack` is a small transport adapter around the existing
`AudioPlaySdWavPreview` (derived from Teensy's `AudioPlaySdWav`). The existing
audio ISR decodes/reads the WAV; there is no second decoder or whole-file sample
load. Supported input is PCM 44.1 kHz, 16-bit mono/stereo WAV. Encoder 2 rotation is unused; its click still toggles elapsed/remaining time.
The fixed clock compacts the colon spacing to fit MM:SS; a minus marker below
indicates remaining time. Values beyond 99 minutes use H:MM with an H marker. Browser
SD operations use `toern_audio::StateGuard` to prevent concurrent ISR SD reads.
Input 3 on the headphone/USB mixers carries the stereo player at MAIN/DRV gain,
independently of the normal channel-split routing.

Run `python3 _debug/tests/test_backing_track.py` for sanitizer-backed tests of the
actual WAV engine, mono/stereo output, malformed files, browser controls,
bounded filename scrolling, fixed time, directory/action colors,
Loop priority, Auto Next and Touch 1 exit. Physical SD latency and audible
transition quality still need hardware listening checks; looping is not
specified as gapless.
