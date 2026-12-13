# LOOPER

In the firmware customizer, choose Beta, enable LOOPER under Apps, then build. On the instrument, open MENU → APPS → LOOPER. Use a writable SD card and a Teensy with 16 MB of PSRAM.

## Record a first phrase

1. Turn encoder 1 to an empty track. Turn encoder 4 to **1B** for one bar or **2B** for two. The default launch boundary is the next bar.
2. Tap **Touch 4** to arm. If the sequencer is stopped, press encoder 1 or start the external MIDI transport. Play when **ARM** changes to **REC**. At the end of the chosen length the take closes and starts playing.
3. Tap **Touch 4** on the playing track to overdub. It waits for the track's next wrap, records for one circuit and automatically returns to playback. Set transpose to zero and choose Tape before overdubbing.
4. Hold **Touch 4 and 5 together** to undo. Another chord redoes the last pass. During recording the chord cancels the unfinished pass. Each track keeps one level of history.
5. Turn encoder 1 to layer another track. Touch 5 mutes or resumes the selected track on the next launch boundary. During a pass it requests a finish and mute.

## Navigation and controls

| From | Gesture | Result |
| --- | --- | --- |
| LOOPER performance | Touch 2 | Opens DRAW while recording and playback continue. |
| DRAW opened from LOOPER | Touch 2 | Returns to the same Looper track. |
| LOOPER performance | Press encoder 2 | Opens the selected track's normal voice FX. Touch 1 returns. |
| LOOPER performance | Press encoder 4 | Opens settings. Turn encoder 4 to browse and press it to apply. Touch 1 or BACK returns. |
| LOOPER performance | Touch 1 | Returns to APPS. During capture, Touch 4 finishes at the boundary and exits, Touch 5 discards and exits, and Touch 2 stays. |
| APPS | Select LOOPER and press encoder 4 | Reopens the session. |

Encoder 1 selects tracks 1–5 and starts/stops the transport when pressed. Encoder 2 sets track volume. Encoder 3 transposes by up to 12 semitones in either direction. Press it to alternate Tape and Stretch. Tape changes playback speed with pitch. Stretch follows the musical length. Encoder 4 selects 1, 2, 4 or 8 bars, Open, or Free. For Open, tap Touch 4 again to close on a launch boundary. Free starts and ends a first take on the two taps. A take can use up to 12 seconds. Five tracks share about 53 seconds of mono PCM, including overdub and undo buffers.

Settings include bar/beat launch, one-bar count-in, GRID, STOP and BACK. GRID places launch notes on the selected track's voice from the current edit page, repeating wherever the whole phrase fits. Move the notes in DRAW to arrange entrances. The same setting returns the track to live repetition. DRAW alone keeps the existing playback mode. MIDI foot controls use DIN channel 16, values 64–127, with CC80 for record, 81 for undo, 82 for mute/resume and 83 for transport stop. On MODULR, the third panel button substitutes for Touch 4.

## Reading the matrix

The five pairs of lights are the tracks. A white mark points to the selected track. Dark means empty, yellow means armed, red means recording, green means a saved or playable take, orange means muted, and blue means grid playback. The bottom light follows the transport through the bar. A yellow light at the far right means a background save is running. Wait for it to clear before powering down.

LOOPER reserves an unused numbered kit and saves its takes, undo history and backing pattern to SD. It reopens that kit on later visits. A full buffer displays FULL. An SD write failure displays SD ERR and retries automatically. Keep power on and leave the card inserted during retries. A completed take remains in RAM until it can be saved.
