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
| Encoder 1 | Guide voice 1–8, 11, 13, or 14. Default 11. |
| Encoder 2 | Chromatic, major, natural minor, major pentatonic, or minor pentatonic. Default minor. |
| Encoder 3 | Retune speed. Low settings preserve more slides and vibrato. High settings move to the target note faster. Default 90. |
| Encoder 4 | Correction amount. 0 passes the delayed mic through. 100 applies the full pitch correction. |
| Touch 1 | Exit to APPS and stop mic monitoring. |
| Touch 2 | Turn live mic monitoring on or off. |
| Touch 3 | Toggle between the grid key and the detected/target note display. |
| Touch 5 | Play or pause the pattern. |

Put notes on the selected guide voice to set the scale root. For example, put
A and F on different steps, set the scale to minor, and the vocal correction
will follow A minor and F minor. Use a tuned sample with a known root or a
synth voice if you also want to hear the guide. Muting the voice suppresses its
sound and MIDI while leaving its key changes active. Octave duplicates set
the same root. For a chord on the guide, the first row that passes its
sequencer condition and probability wins. Rests hold the previous root.
Until the first guide note, the app uses chromatic correction and shows
`KEY?`. On the monitor screen the cyan indicator means a pitch was detected
and green means a correction target was available.

The audio processor uses a downsampled YIN-style pitch estimate and
pitch-synchronous crossfading delay taps. It keeps short tracking gaps on the
last stable pitch. Longer unvoiced passages crossfade to the delayed microphone
signal. During stable voiced audio the monitor sends the corrected signal
alone. The nominal dry tap is 1,024 samples (about 23 ms at 44.1 kHz). To judge
the effect separately from the voice you hear acoustically as you sing, listen
back to a USB recording of the TŒRN mix.

## Build

- `pio run -d platformio -e teensy41-tune` builds Normal with the usual apps plus TUNE.
- `pio run -d platformio -e teensy41-modulr-tune` builds MODULR with the usual apps plus TUNE.
- `pio run -d platformio -e teensy41-app-tune` builds with TUNE as the only optional app.
