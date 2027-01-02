# LOOPER · four recording voices

Looper uses sample voices 5–8. Voices 1–4 remain available for backing notes and can be edited in DRAW with Touch 2. LOOPER is included in the default Beta firmware for Normal and Modular. On the instrument, open MENU → APPS → LOOPER.

When LOOPER opens, select YES or NO with encoder 4 and click it to confirm. LOAD? restores just the saved Looper takes. NO keeps your current RAM session or starts an empty one.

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
| Encoder 1 | Set this voice’s next length. Hold FN and turn to rotate the recorded sample by one sixteenth per detent. | On the external-touch panel, click to arm the selected voice. Click again during count-in or REC to discard the unfinished take. Hold to clear the selected voice. Touch 4+5 restores the cleared take. |
| Encoder 2 | Channel volume, the same 0–16 level as the grid and the voice sliders. The tile briefly shows that level as playback continues. | Open voice FX. Touch 1 returns. |
| Encoder 3 | Transpose ±12 semitones. The tile briefly shows the signed amount, e.g. +2T. | Play/pause the transport |
| Encoder 4 | Select voice 1–4 | Click to mute or unmute on the next BAR or BEAT boundary, or immediately with transport stopped. |
| Touch 1 | | Exit to DRAW after the SAVE? prompt. During recording, Touch 4 finishes the take and Touch 5 discards the take before the save prompt. Touch 2 returns to the recording screen. |
| Touch 2 | | Visit DRAW while the session continues. Touch 2 returns to LOOPER. |
| Touch 3 | | Open/close options. Touch 1 also closes options. |
| Touch 4 | | Arm recording. Tap again while queued to cancel. A started take ends after the chosen length. |
| Touch 5 (FN) | | Hold while turning encoder 1 to shift the selected take. |
| Touch 4+5 | | Cancel the selected voice's queued or unfinished pass, or undo/redo one completed recording. |

On MODULR, the third panel button opens options. Press encoder 1 to record . Hold encoder 1 to clear or encoder 4 to undo. The fourth panel button supplies Touch 5.

## Options · Touch 3

Each of the four display tiles matches an encoder ring. Turn that encoder to choose either setting, or press it to toggle. Touch 3 brings back the performance controls.

| Encoder | Color | Options |
| --- | --- | --- |
| 1 | Green | TSR / TAPE sets pitch processing on the current voice. TSR shifts pitch and preserves the musical duration. TAPE changes pitch and speed together. |
| 2 | Orange | IN+ / IN− turns count-in on or off. On adds four beats before recording at the selected boundary. |
| 3 | Blue | CLK+ / CLK− turns the metronome on or off. It follows the transport on empty voices and accents the first beat. |
| 4 | Magenta | BAR / BEAT sets the next recording and playback launch boundary. |

With FN held, turning encoder 1 clockwise starts the sample one sixteenth later. Counterclockwise moves it earlier. The skipped audio wraps around to the other end. The tile shows an offset from −15 to +15 sixteenths, with 0 at the original start. This also works during playback. Saving the kit on exit writes the rotated audio. After reload, 0 is the saved start.

The default is next bar, four-beat count-in on, click on, and two bars with TSR per new voice. Length selection applies to the next take. On reopening after a reboot, supported recorded lengths initialize the voice selectors. Timing and click options reset at boot. Pitch, pitch mode, stopped state, current recording and undo take are saved per voice. Volume stays with the voice’s channel level.

## Clock, pattern and storage

Internal clock follows project BPM. External mode follows the selected MIDI or analog clock. Arm before transport Start to record on the scheduled downbeat. Stop or external clock loss discards an unfinished take. After clock recovery, arm again. Eight bars at 120 BPM uses 16 seconds. All four voices, the incoming recording and their undo buffers share roughly 53 seconds of mono audio. NO ROOM / BUSY when arming means another voice is recording or the selected length needs more memory than is free. One voice records at a time.

The dry mono input is captured. Playback and monitoring pass through the voice effects. Recording, undo/redo and voice stop/resume regenerate the dedicated pattern. Each voice gets triggers at its own interval. Unused Looper voices are muted in that pattern. Backing notes and mutes on other voices are preserved. Touch 1 exits into DRAW. Moving notes in DRAW survives the return gesture. Save a separate pattern copy to keep a hand-edited arrangement independently of regeneration.

Recording, playback, undo and a visit to DRAW use RAM. Stopping transport
does not save the Looper kit. Touch 1 asks SAVE? when leaving the session.
Turn encoder 4 to CANCEL, NO or YES and click it. CANCEL returns to LOOPER.
NO leaves the SD kit alone and keeps the session in RAM until it is replaced
or the instrument is restarted. On either completed exit, active takes are
copied into the ordinary grid sample voices, where pitch, OCT and DETUNE work
again. A take longer than the standard sampler slot is trimmed only in that
copy. Touch 2 keeps the Looper player active for its temporary visit to DRAW.

YES saves changed takes and undo audio to the Looper-owned kit while the
transport continues playing. The app writes and verifies recoverable takes
and the numbered WAVs in background chunks. On exit, the regular sampler
takes over on each voice’s next grid trigger. New kits use
slot **99**. Cards with an existing Looper kit use the slot recorded in
`looper.id`. Looper reads and writes its own takes plus numbered WAVs on
voices **5–8**. The backing kit and numbered WAVs on voices 1–4 are preserved.
After saving the kit, LOOPER saves the current DRAW grid as pattern A in the
same numbered slot. This does not change the active pattern during playback.
PATT ERR means the kit was saved but the pattern write failed.

DIN MIDI channel 16 accepts CC80 to arm, CC81 to undo, CC82 to stop/resume the selected voice and CC83 to stop transport. Values 64–127 activate a command. LOOPER uses the standard KIT progress and result animation when restoring takes or saving on exit. SAVING means a write is pending, FULL indicates capacity, INPUT? means a recording lost the input stream and the unfinished take was discarded, CLOCK? means external clock loss and SD ERR means the save failed. INPUT? clears when input blocks return. Keep the instrument powered to retain the take in RAM. Confirm SAVE? again to retry.

If LOOPER displays **SD READ**, it recovered a take from the numbered WAV after the private take failed validation. You can listen to the session. LOOPER suspends recording and saves to protect the other voices. Restore a verified kit backup to a healthy card before recording again.
