# SCRIBE

SCRIBE transcribes pitched input from the mic or line source selected in REC. It writes MIDI pitches to the selected voice in DRAW and SINGLE. The normal sequencer keeps playing while SCRIBE listens and records.

Turn encoder 4 to browse settings. Turn encoder 3 to change a value or press it to cycle choices. Tap Touch 1 or press encoder 4 to return to the grid.

| Setting | Function |
| --- | --- |
| SCR | Turn listening on or off. |
| TYPE | VOX waits for a steadier sung pitch. INST responds faster to single-note attacks. |
| OVWR | Replace the selected voice’s notes at the recorded step. Other voices keep their cells. |
| CHRD | Detect up to three notes together. Both profiles use the same chord detector. |
| QNT | Choose OFF, Major, Natural Minor, Harmonic Minor, Dorian, Minor Pentatonic, or Blues. |
| ROOT | Set the root of the scale. The default is C. |

A blue marquee on the grid indicates listening.

- Tap FN to arm or disarm placement. The marquee turns green when armed. The SCR overlay is blue when armed and red when disarmed.
- Start playback and play or sing into the selected input. Recognized notes appear in yellow. Notes are placed once per attack and quantized to the nearest sequencer step.

New notes first sound on the next pass through the recorded step. On synth voices 11, 13 and 14, sustained pitches extend across steps as MIDI-style glide cells when the arpeggiator is off. Sample voices record attacks only.

VOX smooths vibrato and waits about 90 ms before accepting an adjacent pitch change during a sustained note. INST analyzes single pitches every 5.8 ms and releases sooner between repeated notes.

Pitch quantization snaps to the nearest note in the selected scale. Ties go down and chord notes that land on the same pitch are recorded once. The yellow overlay shows the pitch that SCRIBE will write.

SCRIBE adds no input monitoring. Grid notes use the selected voice's existing sound and playback settings. Chord detection works best with a clean, sustained input.

SCRIBE is opt-in. Use `teensy41-app-scribe` for the standalone app profile, or `teensy41-scribe` / `teensy41-modulr-scribe` to combine it with TUNE. Default `teensy41` and `teensy41-modulr` builds leave SCRIBE uncompiled.
