# LOOPER for TŒRN

## The first minute on stage

Start a drum pattern, open LOOPER and tap pad 1 just before the downbeat. The pad flashes until recording opens. Play a two-bar bass line and tap again during bar two. At the next downbeat the take closes and its first sample plays. Tap pad 2 for a guitar part. Overdub a harmony on the guitar, undo it while the bass keeps running, then open DRAW and move the guitar entrance to the second bar. Reopen the session tomorrow and hear the same arrangement, including the sounds and FX.

Use the RC-1 as the reference for a predictable record/play/overdub cycle and visible loop position. Take independent track controls and hands-free operation from the RC-505 family. Five mono tracks, one per touch pad, are the TŒRN design target. Start with one track on hardware. [BOSS RC-1](https://www.boss.info/global/products/rc-1/) · [BOSS RC-505mkII](https://www.boss.info/global/products/rc-505mk2/)

## Performance controls

| Gesture | Proposed behavior |
| --- | --- |
| Tap an empty pad | Select that track and arm recording. Tap again before the start boundary to cancel. |
| Tap the recording pad | Close the first take at the chosen boundary and start playback there. |
| Tap a playing pad | Arm additive overdub. The next tap closes the pass and returns to playback. |
| Press encoder 1 | Stop or resume the selected track. Turning it selects a track without recording. |
| Turn encoder 2 | Adjust the selected track’s level. Press for its shared sound/FX screen. |
| Turn encoder 3 | Transpose in semitones. Press to choose Tape or Stretch. Show the resulting duration. |
| Press encoder 4 | Switch between LOOPER and DRAW while audio continues. Hold for session settings, including quantization and Stop All. |
| Undo / redo | Hold encoder 1 for the last completed pass on the selected track. Keep clearing a track in its own confirmed action. |
| MIDI foot controller | Map record/play/overdub, undo and stop-all to separate commands using the same state transitions as the panel. |

Show one lane per track, a moving playhead and a distinct visual rhythm for armed, recording, playing and overdubbing. Flash the queued action until it actually happens. An immediate Stop All command should always be available to a mapped foot controller.

## Two ways to start

- **With a background pattern.** Inherit TŒRN’s transport, BPM and bar phase, including external MIDI clock. Default to next-bar capture and launch. Offer beat quantization and fixed lengths. Opening DRAW or a filter screen leaves the loop engine running. While DRAW has focus, its pads use the usual editor controls.
- **With an empty session.** Offer Free or counted recording. In Free, the first closing tap defines the exact phrase duration. Let the player identify the bar count before deriving BPM, or keep the loop free-running. With external clock, retain the external tempo and offer alignment to its next bar. Store both captured sample frames and musical length.

## Audio, grid and effects

Keep each original take as dry PCM. Mix incoming dry audio and the previous pass once when overdubbing, with headroom, latency compensation and a short seam crossfade. Build the new pass separately, swap it at a wrap, and retain the prior pass for one-level undo/redo. Monitor through the track effects so delay repeats, reverb tails and backing drums stay out of subsequent overdubs. Apply overdub first at native speed and pitch; enable it on transformed tracks once the timing and inverse mapping have been tested.

In **Live**, the loop engine owns repetition. In **Grid**, a launch event on a sample voice starts the phrase and DRAW edits its placement. The transition hands that track to the sequencer at a boundary so the same note never fires twice. Put one trigger at the phrase start and repeats at its musical period across the arrangement. Preserve existing notes and support moving, deleting and retriggering that note. Opening DRAW alone changes only the screen. Free-running or longer phrases need an explicit fit/trim or a longer arrangement before committing to the grid.

Keep a stable track-to-voice map in the session. For an empty kit, try voices 1, 2, 4, 6 and 7 first because all five have existing reverb paths. When copying a backing pattern, retain its kit and allocate unused voices first. If it already needs the available voices, show the conflict before arming and offer fewer loop tracks or an explicit reassignment in the session copy. Keep the existing per-voice delay and reverb settings editable. [Audio routing](../devdocs/docs/audio/effects.md)

**Tape** changes pitch and duration together. **Stretch** targets the selected semitone offset and the original number of beats independently. For example, a two-bar loop shifted up three semitones should still land on the downbeat two bars later with Stretch enabled. Keep the original take available for either mode. The existing WSOLA TIME control covers roughly ±10%; wider shifts and tempo changes require bench tests. If a target is too expensive live, offer to render a playback copy while the original continues, then swap on a boundary. [Sampler and WSOLA](../devdocs/docs/audio/samples.md)

## A kit that follows the session

On first use, allocate a free Looper-owned KIT and companion PATT slot, record their IDs in a session manifest, and seed them from the chosen backing setup or a blank template. Preserve unsaved backing sounds and edits before switching kits. Subsequent takes reuse the same session and voice assignments. Reopening it loads the kit first, verifies the expected audio, then restores the pattern, FX, tempo, pitch, stretch mode and track state with transport stopped.

Queue background saves after completed takes and edits. Give capture and playback priority over SD writes. Write changed audio and pattern data to a new generation, validate them, then publish the manifest last. Keep the last complete generation for recovery. Show **Saving**, **Saved** or **Card full**; keep the in-memory take available for retry on failure. On leaving the session, offer to return to the prior kit and pattern. Existing PATT saves omit sample audio, and ordinary KIT/PATT loads are independent, so this pairing and recovery need a session service. [SD storage](../devdocs/docs/subsystems/sd-storage.md)

## Implementation and release gates

1. **One playable loop.** Create the selectable app and its pad state machine. Add a bounded firmware capture/playback service with sample-frame start, stop and wrap, plus a dry input tap. Use the existing mono 44.1 kHz, 16-bit path. At 120 BPM in 4/4, two bars are 4 seconds or 176,400 frames. Record a click on each beat and check the recorded spacing, boundary click and accumulated drift over 100 wraps.
2. **Overdub and recovery.** Preallocate the working buffers; establish measured input-to-playback latency on hardware. Prove immediate monitoring, one-level undo/redo, and restore of both sound and settings after restart. Interrupt a save and fill the SD card during playback. Recovery must select a complete generation.
3. **Five tracks, backing pattern and DRAW.** Add voice allocation, quantized launches and a background service that survives view changes. Commit real trigger notes through the pattern API. Test drums plus two loop lengths, an occupied grid cell, a return from DRAW, MIDI clock start/stop and a reload with FX tails. Confirm exactly one trigger per intended launch.
4. **Pitch, stretch and stage endurance.** Ship Tape transpose first. Benchmark Stretch on one through five tracks with delay, reverb, backing voices and concurrent saving. Publish the tested tempo range, transpose range, duration and simultaneous stretched-track count. Test foot control and a full set on both hardware variants. Increase recording length only when storage throughput and dropout measurements support it.

The documented sample-voice limit is around 12 seconds. Four bars of 4/4 at 60 BPM take 16 seconds, so the UI must calculate and display what fits before arming. Longer phrases call for a separate buffered SD-streaming milestone. Fast-record, DRAW navigation, pattern access and voice controls already exist; sample-accurate overdub, session-owned kit transactions and sustained multitrack stretch are firmware work. Keep Looper’s controls, track policy and session UI inside the app. [Public app API](../../platformio/toern_app_api.h) · [Sample format and limits](../devdocs/docs/audio/samples.md)
