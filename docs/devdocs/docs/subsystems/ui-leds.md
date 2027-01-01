---
sidebar_position: 1
title: UI & LEDs
description: Matrix drawing and encoder RGB.
---

# UI & LEDs

The current 32×16 matrix (16×16 retained as a legacy layout) is both display and note grid. Drawing primitives live in `toern_ui.ino`.

**Y axis:** row 1 (`y == 1`) is lower than row 16. Down = toward row 1 (decrease `y`). Up = toward row 16 (increase `y`).

## Matrix primitives

| Function | Role |
|----------|------|
| `light(x, y, color)` | Set a logical grid pixel |
| `light_single(...)` | Address a specific module |
| `drawBase` / `drawCursor` / `drawPages` / `drawStatus` | Compose the main sequencer view. The grid cursor is omitted while the full-mute overlay is up. PREFS → CURSOR COLOR leaves the base wash dark except on the voice row the cursor rests on. In FULL, other voices’ notes draw in the muted base color, except on the selected voice row, which stays the base wash even where another voice’s note lies. In EASY, the focused voice’s notes stay on that voice’s home row in the voice colour, and the other voices’ notes draw in the muted base color. A home-row cell with no note of that voice keeps the base wash, even when another voice’s note is stored on that row. In SINGLE, COLOR shows only the current voice. A muted selected voice still shows that row lit. The COLOR wash and note focus redraw as soon as the cursor changes voice. |
| `drawIndicator` | Encoder-related on-matrix cues |
| `drawNumber` / overlays | Transient values (volume, channel, load %). `drawPageNrOverlay` flashes the page number on the right in NORM, CHNR, and COLOR cursor modes: digits on rows 11–15, no underline. The channel overlay stays on the left. |

Colors come from `colors.h` and mode `knobcolor[]` values.

## FastLED constraints

- `FASTLED_ALLOW_INTERRUPTS 0` — LED show must not nest badly with audio.
- Prefer **one** show per frame from the main loop path.
- WS2812 data pin and module count: `DATA_PIN`, `LED_MODULES`, runtime `maxX`.

### Recording display

Looper and SCRIBE receive blocks in their own audio callbacks. FastRec and REC mode
drain the shared audio queue in the main loop. During those takes, the normal
display path stays disabled. After draining the queue, the loop can send a matrix
frame over WS2812Serial DMA once every 100 ms. The strip stays unchanged.
FastRec shows buffer progress across the top border and playback position along
the bottom. REC mode shows elapsed time, input level and peak hold.

Check both line and mic recordings on hardware for clicks at the refresh cadence.
DMA keeps the CPU free during transmission, but LED current changes can still
couple into the analog input.

## Encoder RGB

`i2cEncoderLibV2` LEDs mirror mode colors and status (e.g. blink helpers `triggerExternalOneBlink`). I2C writes belong in `loop()`, not in the playback ISR.

## Fader I²C diagnostics

Fader ADC reads retain the upstream seesaw conversion wait of 500 µs. LED
feedback sends at most one slider update every 20 ms across the panel; failed
buffer/SHOW writes remain pending instead of marking the bar as displayed.
Historical diagnostic builds used `TOERN_FADER_LEDS=0` in `toern_hardware.h` for a comparison build that keeps
ADC/volume control active but skips NeoPixel setup and updates.
For further isolation, `TOERN_FADER_DIAGNOSTIC_MODE` is 0=normal, 1=no runtime
fader polling, 2=ADC reads only (no mute, amplitude, overlay or LED targets).
Modes 1/2 still initialize the faders, retain unity velocity scales, and leave
external buttons active. Use `TOERN_FADER_LEDS=0` with these comparison builds.
These diagnostic macros are not present in the current `toern_hardware.h`; do not assume defining them changes the current binary. Current panel speed is approximately 35 kHz with `exttouch=true`.

A Teensy fault report survives startup and is printed once when a serial monitor
is attached in `loop()`, without writing to SD. Breadcrumb 1 is `0xFAD0iiSS`:
`ii` is the zero-based fader index; `SS` is 0=idle, 1=ADC, 2=LED buffer,
3=SHOW, 4=amplitude update, 5=mute handling. This records main-loop context;
the report's fault address and program counter identify where the fault occurred.

The ramp mixers additionally validate pointers and block headers against the
configured AudioMemory pool before sample access or release. An invalid block
is discarded without dereferencing/releasing it, and the first incident is
reported on USB serial as `AUDIO BLOCK FAULT` with mixer type, delay index,
input and phase. The header diagnostic also prints the pool base, expected
block index, stored block index, reference count and a `reason` bit mask:
1=outside pool, 2=misaligned, 4=index mismatch, 8=zero reference count.
Header values are only read for an aligned pointer inside the pool; otherwise
index/reference fields use sentinel values 65535/255. Phase 1 is receipt from the input queue, 2 is rechecking after
output allocation, 3 is an invalid allocator result (input 255). Breadcrumbs
2/3/4 record bad pointer, mixer address, and `(phase << 8) | input` if a later
processor fault occurs. This contains a detected invalid pointer; it does not
repair or establish the source of memory corruption. Do not interpret these
fields using older diagnostic builds, which only wrote breadcrumb 1.

## Current display contract

PATT shows the slot number and load/save indicators. Occupied slots use green numbers; empty slots use blue. There is no USED/NEW text. `showSaveSuccessAnimation` draws a green checkmark; `showSaveFailureAnimation` draws a red cross. Both yield during animation to keep audio service running.

In note detail, the condition fraction belongs under encoder 3 and voice volume under encoder 4 in both panel layouts. The matrix is a display controlled by the encoders and touch pads, not a matrix of physical playable buttons.

## Fader authority and transient overlays

The external panel services the enabled positions among four NeoSliders (voices 1–4) round-robin, one ADC transaction per 2 ms moving / 4 ms idle tick. Menu, SMP browse, mute/solo and multiple moving sliders must not suppress polling; sample capture/active SD-preview bus guards still apply. Slow changes accumulate against the last accepted raw position; entering/leaving either stop bypasses quantization hysteresis. Failed ADC reads retain the previous position.

Faders set per-note amplitude/velocity scaling and mute at the bottom stop; they do not overwrite `SMP.channelVol`. `restoredMuteWithFaderPriority()` overrides stale temporary solo/full-mute snapshots with the initialized, present slider position. Unavailable or unread sliders retain the snapshot behavior. Separate matrix lanes animate concurrently and are composited temporarily in `FastLEDshow()`; the saved framebuffer is restored after presentation. The FILL confirmation is composed last and uses the captured request voice color.

CHNR includes sample voices 1–8 and synths 11/13/14. Sample helpers retain their upper position. Synth text uses y=3, border y=9 and background y=2…8. The page helper remains on the right.

## Current volume and hardware overlays

`drawCtrlVolumeOverlay()` maps rows 1–16 from HSV hue 96 to 0: green at low level, red at maximum. Zero retains the dim red mute dot. Coordinates come from `getIndicatorXPositions(2, ...)`; do not hard-code narrow-panel columns in ports. NeoSlider overlays are per-position, transient and composited at presentation time.

The main geometry is 32 columns × 16 rows, giving eight pages in 256 steps. Legacy 16-column devices still have 16 pages. Retain layout-aware primitives and tests while leading documentation/examples with 32 columns. [J9 matrix](https://inside.toern.live/#J9), [J11.5 strip](https://inside.toern.live/#J11.5) and the [explorer guide](../hardware/board-explorer) locate the physical outputs.

### SYNC indicators and analog offsets

MIDI → SYNC uses encoder 2 (yellow) for `SYC>`/`SYC<` and encoder 3 (white) for
the signed millisecond value. Matrix markers follow those same physical encoders;
encoder 1 is unlit. An inactive path renders red `0`, retaining its stored value.
Analog CLOCK-IN now uses the effective receive-side delay (positive `SYC<` plus
negative `SYC>`) through a fixed, allocation-free pulse queue and a PIT callback.
Measurement/holdoff use the original edge timestamps; delayed playback retains
each edge's period for 1/2-PPQN interpolation. All rates preserve zero-offset
behavior. Live offset edits slew at most an eighth of the incoming pulse period
per edge to avoid reordered/bunched steps. Stop, source/polarity/rate changes and
PQ-I OFF clear the queue. Timer exhaustion drops queued work rather than replaying
it later. Negative offsets retain the existing opposite-path convention; the
firmware cannot emit events ahead of an unknown external edge.

## LGHT strip controls

SETTINGS → ADVANCED → LGHT controls the separate 256-LED strip on J11.5-1. Encoder 1 sets the total pulse length (1–32 LEDs); 0 switches LGHT off. Encoder 2 sets the minimum clear gap between pulses (0–64 LEDs). Gap 0 allows immediate retriggers while earlier pulses travel. A positive gap ignores triggers too close to the latest pulse; simultaneous voices may share a pulse when MIX is on. Encoder 3 turns hue mixing ON/OFF; pressing encoder 3 also toggles MIX. With mixing off, overlapping pixels retain the strongest pulse’s original voice colour.

The default pulse length is 6 LEDs, gap 0, MIX ON. Full colour lasts through the first 90% of the strip, with a fade across the final 10%. On a 16×16 display, the last-adjusted control gets the value/title area; a 32×16 display shows all three values. Encoder 4 retains menu navigation. Settings persist to EEPROM and the SD settings backup; writes wait until audio is idle. Existing LGHT ON/OFF preferences survive the update.

Press encoder 1 in LGHT to cycle travelling ripples → whole-strip pulses → BOTH. BOTH overlays full-brightness travelling ripples on a dim (25% peak), voice-coloured whole-strip pulse that fades to black. In whole-strip mode, every LED pulses together in the triggering voice’s current colour and fades smoothly to black. Encoder 1 adjusts fade time (33–1056 ms, 0 = OFF); encoder 2 adjusts the additional gap in 33 ms steps. The display shows milliseconds. MIX ON combines same-beat voices and overlapping pulses by hue; MIX OFF retains individual voice colours. Mode is saved with the LGHT settings.
