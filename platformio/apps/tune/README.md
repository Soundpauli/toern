# TUNE

TUNE corrects a single live microphone signal while the pattern keeps playing.
Use headphones or LINE OUT. The built-in speaker is muted while the mic
monitor is on. Touch 2 enables monitoring and temporarily selects MIC on the
codec. Leaving TUNE restores the input and monitoring settings. TUNE does not
change the grid, kit, or recording settings.

Set mic gain in REC first. Use the normal main-output routing or M+P to hear
the monitor. The voice-split output modes exclude the input monitor.

## Controls

| Control | Action |
| --- | --- |
| Encoder 1 | Guide voice 1–8, 11, 13, or 14. TUNE starts with the note under the grid cursor or the selected voice. |
| Encoder 2 | Shift the target by −2 to +2 octaves. 0 follows the guide register. |
| Encoder 3 turn | Glide speed between pitches. Default 100 for the strongest effect. |
| Encoder 3 press | Play or pause the pattern. |
| Encoder 4 | Correction amount. 0 passes the delayed mic through. 100 applies the full pitch correction. |
| Touch 1 | Exit to APPS and stop mic monitoring. |
| Touch 2 | Turn live mic monitoring on or off. |
| Touch 3 | Toggle between the guide/target display and the detected/target display. |
| Touch 5 | Play or pause the pattern. |

The guide voice sets the exact pitch, including the octave. For example, with
C4 and G4 on alternating steps, you can sing one steady note and TUNE will move
the vocal between C4 and G4. With the sequencer stopped, TUNE seeds the target
from the note under the cursor or the first guide note on the visible page.
When the transport runs, rests hold the previous target. The first guide row
on a step wins. A muted guide still controls pitch, and sequencer probability
and trigger conditions only affect the sound of the guide voice itself.
Until there is a guide note, TUNE shows `--` and passes the delayed mic through.

The audio processor uses a downsampled YIN-style pitch estimate and
pitch-synchronous crossfading delay taps. It keeps short tracking gaps on the
last stable pitch. Longer unvoiced passages crossfade to the delayed microphone
signal. During stable voiced audio the monitor sends the corrected signal
alone. Shifts are limited to three octaves in either direction. The nominal
dry tap is 1,024 samples (about 23 ms at 44.1 kHz). To judge
the effect separately from the voice you hear acoustically as you sing, listen
back to a USB recording of the TŒRN mix.

## Build

- `pio run -d platformio -e teensy41-tune` builds Normal with the usual apps plus TUNE.
- `pio run -d platformio -e teensy41-modulr-tune` builds MODULR with the usual apps plus TUNE.
- `pio run -d platformio -e teensy41-app-tune` builds with TUNE as the only optional app.
