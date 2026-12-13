# LOOPER playing guide

LOOPER records up to five mono audio tracks against TOERN's transport clock. Each completed take is automatically written to its own kit and placed as sample triggers in a dedicated pattern. Open Beta → Customize firmware → Apps → LOOPER to include it in a build.

## Starting a session

Open MENU → APPS → LOOPER. The session uses an automatically allocated kit, displayed in the normal KIT browser. The arrangement starts empty and contains the Looper tracks only. Voices with completed, unmuted takes are enabled. All other voices are muted in this session. Existing numbered patterns and kits keep their own files.

The current session reopens on later visits and after a reboot. Opening this version for an older Looper session rebuilds its arrangement from the saved takes. Saved takes and their undo history are retained. The session pattern replaces earlier backing notes in the Looper pattern.

Choose an empty track with encoder 1, choose a length with encoder 4, then tap Touch 4. With transport stopped, the track waits in ARM. Press encoder 3 to start transport. Play when ARM changes to REC. Recording ends automatically after the selected number of bars, and the take starts looping. The click sounds on every beat, even with no recorded tracks. The first beat of each bar has a higher click.

## Encoders

| Control | Turn | Short press |
| --- | --- | --- |
| Encoder 1 | Select track 1–5. Direction is reversed compared with the earlier Looper version. | Switch the capture choice between RECORD and OVERDUB. |
| Encoder 2 | Change selected-track volume from 0–100%. Each encoder count changes it by four percentage points. | Open that track's normal voice FX screen. Touch 1 returns to LOOPER. |
| Encoder 3 | Transpose selected track from −12 to +12 semitones. | Play/pause the transport, including while settings are open. |
| Encoder 4 | Choose 1, 2, 4 or 8 bars, Open, or Free. | Open settings. Inside settings, turn to browse and press to change the displayed setting. |

A long press on encoder 4 also opens/closes settings. Transpose and level changes display their numeric values briefly. Keep the selected track at zero transpose in Tape mode before overdubbing.

## Touch controls and navigation

| Gesture | Result |
| --- | --- |
| Touch 4 | Arm the selected recording operation. Tap again while armed to cancel. In Open or Free capture, tap again to finish. |
| Touch 5 | Mute/resume the selected track at the next launch boundary. During recording, finish the pass at its end and mute the track. |
| Touch 4+5 | Cancel an unfinished pass, or undo the selected track's last completed recording operation. Repeat to redo. |
| Touch 2 in LOOPER | Open DRAW with transport and recording continuing. |
| Touch 2 in DRAW opened this way | Return to the same Looper track. |
| Touch 1 in settings | Return to the performance screen. |
| Touch 1 in FX | Return to LOOPER using the standard Back gesture. |
| Touch 1 in LOOPER | Exit into the session's DRAW pattern. Touch 2 then opens the normal menu. |
| Touch 1 during capture | Show the exit choice. Touch 4 finishes at the scheduled boundary and exits, Touch 5 discards the unfinished pass and exits, Touch 2 stays. |

On MODULR, the third panel button substitutes for Touch 4.

## Record and Overdub

**RECORD** records a fresh take. On an occupied track it replaces the previous audio at completion. The previous take remains available through undo.

**OVERDUB** adds the incoming audio to the existing take, records for one complete loop cycle and replaces the playing take with the combined audio at the wrap. On an empty track, it records a first take. The length selector applies to fresh recordings. An overdub always uses the existing take's length.

“Dub” is the abbreviated display label for Overdub. There are two capture choices, Record and Overdub. Press encoder 1 to choose before arming with Touch 4. The choice remains selected until changed or rebooted.

Undo is one level per track. Undoing a first take returns that track to empty. Undoing an overdub or replacement restores the preceding take. Redo restores the operation you just undid. An unfinished pass can be cancelled without replacing the saved take.

Recording uses the dry mono input. Monitoring and playback use the track's voice effects. Delay, reverb, other tracks and the generated metronome stay out of the captured PCM. Audio summed during overdub is limited to the 16-bit range.

## Lengths

- **1B, 2B, 4B, 8B** record that many bars of 4/4. The default is two bars. The take opens on the selected launch boundary and closes after the chosen musical length.
- **Open** starts on the selected boundary and keeps recording until you tap Touch 4 again. That second tap requests a close on the next launch boundary.
- **Free** starts a fresh recording immediately on Touch 4, including with transport stopped, and closes immediately on the next tap. The stored musical length is estimated from the current BPM. Free playback can repeat while transport is stopped until you stop the session transport or mute it.

Each take has a 12-second maximum. Five tracks share approximately 53 seconds of mono PCM, including previous takes and an in-progress overdub. Long phrases at slow tempos may exceed that capacity. FULL means the buffer limit was reached. A failed or interrupted synchronized take does not replace the preceding committed take.

## Settings

Press encoder 4, turn it to browse the following five entries, and press it to change the displayed option.

| Display | Meaning |
| --- | --- |
| NEXT BAR / NEXT BEAT | Choose whether recording and mute launches wait for a bar or beat. Bar is the default. Overdub starts on the selected track's wrap. |
| COUNT OFF / COUNT 1 BAR | Enable a one-bar count-in before a scheduled recording can begin. This was previously abbreviated CNT. |
| CLICK ON / CLICK OFF | Enable/disable the metronome. Click is enabled by default and follows the transport through empty passages. It stops sounding on exit from LOOPER. |
| TAPE / STRETCH | Choose the selected track's pitch/playback algorithm. This was previously abbreviated STR. |
| BACK | Close settings and return to the performance screen. Touch 1 does the same. |

Boundary, count-in and click choices last for the running session and return to defaults after reboot. Track pitch, volume and Tape/Stretch mode are saved with the track.

**Tape** changes playback speed with pitch, like changing a tape machine's speed. An octave up plays twice as fast. An octave down plays at half speed. The transport still schedules each phrase entrance.

**Stretch** changes pitch while targeting the take's original number of beats at the current BPM. It uses WSOLA processing and can introduce audible artifacts. Wide shifts and several simultaneous stretched tracks need performance testing. Use Tape at zero semitones to make another overdub.

## Automatic pattern and kit

Each take creates a trigger at step 1 and repeats at its own musical period through the arrangement. The arrangement length accommodates the recorded tracks up to the framework's 256-step limit. Muting a track also mutes its assigned sample voice. Empty and unused voices remain muted.

DRAW opens the same arrangement. Move or delete triggers to arrange entrances. A later recording, undo/redo or mute change rebuilds the generated arrangement from the current takes. Pitch, volume and opening DRAW alone preserve note positions. Save a separate copy of the pattern to keep a manually edited arrangement independently.

Inside LOOPER the live engine owns repetition. In DRAW after exit the pattern owns triggering, using the same loop audio and voice effects. Touch 1 exits into that pattern. Reopen through MENU → APPS → LOOPER.

The kit holds standard voice WAVs, immutable take WAVs and alternating metadata files with checksums. The previous take stays on the card while undo is available. The backing pattern and voice settings are also saved automatically. Wait for the save indicator to clear before powering down.

## Display

The layout uses the available 32×16 matrix. The top line shows the selected track and status. The next line shows the chosen recording length and REC/DUB choice. Five horizontal lanes below it show track state and musical progress. A white mark points to the selected lane.

Dark means empty, yellow armed, red recording, green a playable take, and orange muted. The far-right yellow save light means background SD writing is running. The upper-right beat light marks the metronome. Long setting labels scroll across the display.

ARM waits for the scheduled start. REC captures a fresh take. OVERDUB captures additional audio. PLAY means playback is active and RDY means a completed take is stopped. SAVING asks you to let the current write complete before starting another pass. DUB AT 0 asks for Tape at zero transpose. NO VOICE means no sample voice is assigned. NO ROOM / BUSY means another pass owns capture or the selected duration cannot fit. INPUT? reports missing input blocks. CLOCK LOST reports loss of the selected external clock. SD ERR means an SD operation failed and will be retried.

## Clock and foot controls

Internal mode follows project BPM. External mode follows the firmware's selected MIDI or analog clock. Arm before MIDI Start to capture on the subsequent downbeat. MIDI Stop or detected clock loss cancels unfinished capture and preserves the preceding take. Re-arm after clock lock returns.

DIN MIDI channel 16 supports CC80 for record, CC81 for undo, CC82 for mute/resume and CC83 for transport stop. Values 64–127 activate the command. Recording uses the current Record/Overdub choice.

## Verification limits

The recording engine is tested with deterministic PCM for clock boundaries, additive overdub, undo/redo, Open, Free, capacity and interrupted takes. Physical tests cover SD save/reload and screen navigation. Sustained five-track Stretch processing, external DIN clock timing and stage-volume monitoring require a musical hardware test.
