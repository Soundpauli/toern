# SCRIBE

SCRIBE transcribes pitched input from the mic or line source selected in REC. It writes MIDI pitches to the selected voice in DRAW and SINGLE. The normal sequencer keeps playing while SCRIBE listens and records.

- Encoder 1 turns SCRIBE on or off.
- Encoder 2 sets Overwrite. When enabled, SCRIBE replaces the selected voice's notes at the recorded step. Other voices keep their cells.
- Encoder 3 enables chord detection for up to three notes. Leave it off for single-note input.
- Turn encoder 4 to select pitch quantization. Choose OFF, Major, Natural Minor, Harmonic Minor, Dorian, Minor Pentatonic, or Blues. Tap Touch 2 or 3 to move the root down or up by one semitone. The root starts at C.
- Touch 1 or press encoder 4 to return to the grid. A blue marquee means SCRIBE is listening.
- Tap FN to arm or disarm placement. The marquee turns green when armed. The SCR overlay is blue when armed and red when disarmed.
- Start playback and play or sing into the selected input. Recognized notes appear in yellow. Notes are placed once per attack and quantized to the nearest sequencer step.

Pitch quantization snaps to the nearest note in the selected scale. Ties go down and chord notes that land on the same pitch are recorded once. The yellow overlay shows the pitch that SCRIBE will write.

SCRIBE adds no input monitoring. Grid notes use the selected voice's existing sound and playback settings. Chord detection works best with a clean, sustained input.

Build SCRIBE with the factory apps and TUNE using `teensy41-scribe` for Normal or `teensy41-modulr-scribe` for Modular. Use `teensy41-app-scribe` for the standalone app profile.
