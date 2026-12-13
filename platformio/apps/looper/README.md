# LOOPER · four recording voices

Choose Beta → Customize firmware → Apps → LOOPER. On the instrument, open MENU → APPS → LOOPER.

1. Turn encoder 1 to select a voice. Its tile has a white underline.
2. Turn encoder 4 to choose 1, 2, 4 or 8 bars for that voice. Press encoder 3 to hear the beat.
3. Tap Touch 4 ahead of the downbeat. Yellow means armed. Red means recording. At the end of the phrase, the voice turns green and plays the new take.
4. Choose another voice to layer another part. Recording again on an occupied voice replaces that voice's take. Touch 4+5 restores the preceding take. Repeat the chord to redo.

## The display

Four tiles fill the 32×16 matrix. Each shows the voice number and loop length in bars. An empty voice shows its next recording length. Changing the length of an occupied voice leaves its audio intact. Its tile alternates between the recorded length and the next length, marked with an arrow. Older takes with fractional bar lengths show their length in sixteenth-note steps (S).

Dim means empty, green means a take is loaded, orange means playback of that voice is stopped. A moving dot shows position. The upper-right light follows the metronome. A yellow light on the right indicates a save in progress. Wait for it to clear before powering down.

## Controls

| Control | Turn | Press |
| --- | --- | --- |
| Encoder 1 | Select voice 1–4 | — |
| Encoder 2 | Voice volume, four percentage points per count | Open voice FX. Touch 1 returns. |
| Encoder 3 | Transpose ±12 semitones | Play/pause the transport |
| Encoder 4 | Set this voice's next length | — on the five-pad instrument |
| Touch 1 | | Exit to the generated DRAW pattern. During recording choose Touch 4 to finish and exit, Touch 5 to discard and exit, or Touch 2 to stay. |
| Touch 2 | | Visit DRAW while the session continues. Touch 2 returns to LOOPER. |
| Touch 3 | | Open/close options. Touch 1 also closes options. |
| Touch 4 | | Arm recording. Tap again while queued to cancel. A started take ends after the chosen length. |
| Touch 5 | | Stop or resume playback of the selected recorded voice at the next launch boundary. With transport stopped the choice takes effect immediately. Empty voices and active recording passes ignore this pad. |
| Touch 4+5 | | Cancel the selected voice's queued or unfinished pass, or undo/redo one completed recording. |

On MODULR, the third panel button opens options. Press encoder 4 to record or accept Finish in the exit prompt. A long encoder 4 press invokes undo. The fourth panel button supplies Touch 5.

## Options · Touch 3

Each of the four display tiles matches an encoder ring. Turn that encoder to choose either setting, or press it to toggle. Touch 3 brings back the performance controls.

| Encoder | Color | Options |
| --- | --- | --- |
| 1 | Green | BAR / BEAT sets the next recording and playback launch boundary. |
| 2 | Orange | IN 0 / IN 1 selects zero or one bar of count-in before recording. |
| 3 | Blue | CLK+ / CLK− turns the metronome on or off. It follows the transport on empty voices and accents the first beat. |
| 4 | Magenta | TAPE / STR selects pitch processing on the current voice. Tape changes pitch and speed together. Stretch (STR) shifts pitch and follows the original musical duration. |

The default is next bar, no count-in, click on, and two bars per new voice. Length selection applies to the next take. On reopening after a reboot, supported recorded lengths initialize the voice selectors. Timing and click options reset at boot. Level, pitch, pitch mode, stopped state, current recording and undo take are saved per voice.

## Clock, pattern and storage

Internal clock follows project BPM. External mode follows the selected MIDI or analog clock. Arm before transport Start to record on the scheduled downbeat. Stop or external clock loss discards an unfinished take. After clock recovery, arm again. The 12-second maximum means the longest settings only fit at sufficiently fast tempos. All four voices and their undo buffers share roughly 53 seconds of mono PCM. One voice records at a time.

The dry mono input is captured. Playback and monitoring pass through the voice effects. Recording, undo/redo and voice stop/resume regenerate the dedicated pattern. Each voice gets triggers at its own interval. Unused voices are muted in that pattern. Touch 1 exits into DRAW. Moving notes in DRAW survives the return gesture. Save a separate pattern copy to keep a hand-edited arrangement independently of regeneration.

LOOPER automatically saves the current take, previous take, standard sample WAVs and backing pattern to a private numbered kit. When upgrading an existing five-voice session, the recorder reopens voices 1–4. The former fifth voice's files remain on SD and its triggers are omitted from the regenerated pattern.

DIN MIDI channel 16 accepts CC80 to arm, CC81 to undo, CC82 to stop/resume the selected voice and CC83 to stop transport. Values 64–127 activate a command. SAVING means a write is pending, FULL indicates capacity, INPUT? means input blocks were unavailable, CLOCK? means external clock loss and SD ERR indicates a write that will be retried.
