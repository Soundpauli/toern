# LOOPER · four recording voices

Looper uses sample voices 5–8. Voices 1–4 remain available for backing notes and can be edited in DRAW with Touch 2. LOOPER is included in the default Beta firmware for Normal and Modular. On the instrument, open MENU → APPS → LOOPER.

1. Turn encoder 4 to select a voice. A frame in the voice color marks the selected tile. Press encoder 2 to open that voice’s filters and Touch 1 to return.
2. Turn encoder 1 to choose 1, 2, 4 or 8 bars for that voice. Press encoder 3 to hear the beat.
3. Tap Touch 4 ahead of the downbeat. A red number counts the beats left before the take starts. Arming with transport stopped holds the number until the clock starts. Red REC appears in that tile during capture. At the end of the phrase the bar label returns and playback starts on dot 1.
4. Choose another voice to layer another part. Recording again on an occupied voice replaces that voice's take. Touch 4+5 restores the preceding take. Repeat the chord to redo.

## The display

Four tiles fill the 32×16 matrix. Each shows the voice number and loop length in bars. Encoder 4 directly selects 1B, 2B, 4B or 8B for the next recording on that voice. Changing it leaves the existing audio playing at its recorded length. The steady tile label shows your selection. The moving dot follows the recording being captured, or the actual playback period on an occupied voice.

Each label and its 16-dot line use the same voice color as DRAW. The moving dot starts at the left edge on the first recorded step. For one bar, beats 1, 2, 3 and 4 land on dots 1, 5, 9 and 13. Longer takes spread evenly across the same line. The selected tile has a frame in its voice color, with the 16-dot progress line as its bottom edge. A black column on each side separates the text from the frame. Other tiles are 30% dimmer and tinted toward white. Four separated dots mark an empty voice. A continuous 16-dot line marks a voice with a take, including while its playback is stopped. A muted take’s voice number blinks orange. The upper-right light follows the metronome. A yellow light on the right indicates a save in progress. Wait for it to clear before powering down.

## Controls

| Control | Turn | Press |
| --- | --- | --- |
| Encoder 1 | Set this voice’s next length. Hold FN and turn to rotate the recorded sample by one sixteenth per detent. | — on the five-pad instrument |
| Encoder 2 | Voice volume, four percentage points per count. The tile briefly shows the percentage as playback continues. | Open voice FX. Touch 1 returns. |
| Encoder 3 | Transpose ±12 semitones. The tile briefly shows the signed amount, e.g. +2T. | Play/pause the transport |
| Encoder 4 | Select voice 1–4 | Click to mute or unmute on the next BAR or BEAT boundary, or immediately with transport stopped. Hold to clear the selected voice. White CLR appears briefly in its tile. Touch 4+5 restores the cleared take. |
| Touch 1 | | Exit to the generated DRAW pattern. During recording choose Touch 4 to finish and exit, Touch 5 to discard and exit, or Touch 2 to stay. |
| Touch 2 | | Visit DRAW while the session continues. Touch 2 returns to LOOPER. |
| Touch 3 | | Open/close options. Touch 1 also closes options. |
| Touch 4 | | Arm recording. Tap again while queued to cancel. A started take ends after the chosen length. |
| Touch 5 (FN) | | Hold while turning encoder 1 to shift the selected take. |
| Touch 4+5 | | Cancel the selected voice's queued or unfinished pass, or undo/redo one completed recording. |

On MODULR, the third panel button opens options. Press encoder 1 to record or accept Finish in the exit prompt. A long encoder 1 press invokes undo. The fourth panel button supplies Touch 5.

## Options · Touch 3

Each of the four display tiles matches an encoder ring. Turn that encoder to choose either setting, or press it to toggle. Touch 3 brings back the performance controls.

| Encoder | Color | Options |
| --- | --- | --- |
| 1 | Green | TSR / TAPE sets pitch processing on the current voice. TSR shifts pitch and preserves the musical duration. TAPE changes pitch and speed together. |
| 2 | Orange | IN+ / IN− turns count-in on or off. On adds four bars before recording at the selected boundary. |
| 3 | Blue | CLK+ / CLK− turns the metronome on or off. It follows the transport on empty voices and accents the first beat. |
| 4 | Magenta | BAR / BEAT sets the next recording and playback launch boundary. |

With FN held, turning encoder 1 clockwise starts the sample one sixteenth later. Counterclockwise moves it earlier. The skipped audio wraps around to the other end. The tile briefly shows the new starting sixteenth, counting from 1. This also works during playback. Stop saves the rotated audio in the private kit WAV. After reload, step 1 is the saved start.

The default is next bar, four-bar count-in on, click on, and two bars with TSR per new voice. Length selection applies to the next take. On reopening after a reboot, supported recorded lengths initialize the voice selectors. Timing and click options reset at boot. Level, pitch, pitch mode, stopped state, current recording and undo take are saved per voice.

## Clock, pattern and storage

Internal clock follows project BPM. External mode follows the selected MIDI or analog clock. Arm before transport Start to record on the scheduled downbeat. Stop or external clock loss discards an unfinished take. After clock recovery, arm again. Eight bars at 120 BPM uses 16 seconds. All four voices, the incoming recording and their undo buffers share roughly 53 seconds of mono audio. NO ROOM / BUSY when arming means another voice is recording or the selected length needs more memory than is free. One voice records at a time.

The dry mono input is captured. Playback and monitoring pass through the voice effects. Recording, undo/redo and voice stop/resume regenerate the dedicated pattern. Each voice gets triggers at its own interval. Unused Looper voices are muted in that pattern. Backing notes and mutes on other voices are preserved. Touch 1 exits into DRAW. Moving notes in DRAW survives the return gesture. Save a separate pattern copy to keep a hand-edited arrangement independently of regeneration.

New sessions use kit **99** and pattern **99**. LOOPER checks that both are free before creating the session. Cards with an existing Looper session reopen the slot recorded in `looper.id`. Older sessions remap their recorded takes to voices 5–8 and save that mapping on Stop. The original numbered WAVs on voices 1–4 stay on the card.

LOOPER keeps new takes, undo audio, FX and arrangement edits in RAM during performance. Stopping transport writes the changed voices and pattern to the private numbered kit. Returning from FX or DRAW does not start a save. If you edit while stopped, play and stop once to commit those changes. Wait for the save light to finish before powering down. First-time kit creation performs an initial SD write. A save already in progress may finish if playback resumes. When upgrading an existing five-voice session, the recorder reopens voices 1–4. The former fifth voice's files remain on SD and its triggers are omitted from the regenerated pattern.

DIN MIDI channel 16 accepts CC80 to arm, CC81 to undo, CC82 to stop/resume the selected voice and CC83 to stop transport. Values 64–127 activate a command. LOOPER uses the standard KIT progress and result animation when restoring takes or saving on Stop. SAVING means a write is pending, FULL indicates capacity, INPUT? means input blocks were unavailable, CLOCK? means external clock loss and SD ERR means the save failed. Keep the instrument powered to retain the take in RAM. The next transport stop retries the save.

If LOOPER displays **SD READ**, it recovered a take from the numbered WAV after the private take failed validation. You can listen to the session. LOOPER suspends recording and saves to protect the other voices. Restore a verified kit backup to a healthy card before recording again.
