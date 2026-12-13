# LOOPER for TŒRN

## The first minute on stage

Choose **Next bar · 2 bars**, select track 1 with encoder 1, and tap Touch 4 during the drummer’s lead-in. The matrix counts down. Recording opens on the downbeat, closes exactly two bars later and plays from the beginning. Both hands can stay on the instrument for the entire phrase. Select track 2 and repeat. If the guitar harmony is wrong, Touch 4+5 undoes that pass while the bass keeps running. Touch 2 opens DRAW to move the guitar entrance; Touch 2 brings you back.

Use the RC-1 as the reference for a predictable record/play/overdub cycle and visible loop position. Take independent track controls and hands-free operation from the RC-505 family. Five mono tracks are the design target; the encoders select tracks and the touch controls keep the same meanings across all five. [BOSS RC-1](https://www.boss.info/global/products/rc-1/) · [BOSS RC-505mkII](https://www.boss.info/global/products/rc-505mk2/)

## Performance controls

| Control in LOOPER | Proposed behavior |
| --- | --- |
| Touch 1 | Exit to APPS. Keep completed audio and the backing transport playing. Cancel an unstarted arm. If capturing, show Finish & exit / Cancel pass & exit / Stay; keep serving audio while the choice is open. Reopen LOOPER from APPS to resume the same session. |
| Touch 2 | Toggle LOOPER ↔ DRAW. Preserve transport, capture schedule, selected track and editor position. |
| Touch 4 | On an empty track, arm the first take; on a playing track, arm overdub. Tap again while queued to disarm. In Open length, tap during capture to request the end. |
| Touch 5 | Stop/resume the selected track on the next launch boundary. During a pass, finish the pass at its boundary and stop that track. |
| Touch 4+5 | Cancel an armed or in-progress pass, or undo the selected track’s last completed take. Repeat after an undo to redo. |
| Encoder 1 | Turn to select track 1–5 without firing it. Show track number and state immediately. |
| Encoder 2 | Turn for track level; press for its shared sound/FX screen. |
| Encoder 3 | Turn to transpose; press to choose Tape or Stretch. |
| Encoder 4 | Turn to choose take length. Press for session settings including launch boundary, count-in and Stop All. |
| MIDI foot controller | Map arm, undo and stop-all to the same commands as the panel. MIDI transport and clock govern timing independently of foot control. |

In DRAW entered via Touch 2, reserve only Touch 2 while this session owns the return gesture. Show a short “T2 LOOPER” cue. DRAW keeps its ordinary Touch 1 DRAW/SINGLE gesture and editing controls. To reach the APPS menu, tap Touch 2 to return, then Touch 1 to exit. Normal DRAW entered elsewhere keeps its usual Touch 2 menu shortcut. Release the reservation on exit and wait for pad release when changing screens to prevent an immediate bounce back. A shared FX child screen returns to its Looper track through the normal Back action. Touch 1+2 is unassigned in LOOPER.

Resolve Touch 4+5 in the foreground with a short chord grace period, accepting either press order. Emit exactly one action; suppress individual record and stop actions until both pads release. Timestamp the first edge so chord disambiguation can still target the intended downbeat; bench-test near-boundary presses and define a scheduling deadline. If the boundary cannot be met, show the next eligible boundary before starting. Show a lane per track, selected track, arm countdown and loop playhead.

## Clocked recording

Use the sequencer transport as the single source of phase. Internal mode follows project BPM; external mode follows TŒRN’s selected MIDI or analog clock path. Schedule sample-frame capture boundaries from transport ticks, including configured sync offsets. Tempo changes during a take move the musical end boundary. Measure and store actual frames as well as musical length. [Firmware transport behavior](../devdocs/docs/subsystems/midi-clock.md)

- **Default:** next bar, two bars, 4/4. Offer next beat or bar, optional count-in, and fixed lengths of 1, 2, 4 or 8 bars when they fit. In 4/4 a two-bar take spans eight beats, or 192 MIDI clocks. Display remaining bars/beats and reject lengths beyond the available recording buffer before arming.
- **Pre-arm before the song.** With transport stopped, arm and wait for Play or MIDI Start. At zero count-in, open on the first transport downbeat. MIDI Start uses the framework’s first subsequent clock; Continue retains its position and waits for the selected boundary. Clock pulses alone while MIDI transport is stopped leave the track armed. Analog sync uses the existing pulse-start policy.
- **With transport running.** Arm once, wait for the boundary, record the fixed length and enter playback automatically. A normal overdub starts at the selected track’s next wrap, runs one whole cycle and closes automatically. Open length keeps a manually requested, quantized end. Free remains available for an unclocked first phrase.
- **Stop or clock loss.** MIDI Stop cancels pending arms, stops synchronized playback and discards an unfinished pass, preserving the previous committed take. On detected external clock loss, show CLOCK LOST, cancel outstanding capture and require fresh lock and re-arming. Never publish a partial pass as a complete synced loop.

## Undo a first take or an overdub

Undo belongs to the selected track and covers one completed recording operation. Undoing the first recording returns the track to Empty. Undoing an overdub restores its previous audio. While transport runs, swap on that track’s wrap; while stopped, swap immediately. Restore or remove Looper-created grid triggers associated with that take without overwriting subsequent DRAW edits. The private kit autosave must retain the previous audio while undo is available and save the resulting session after undo or redo. A fresh committed take replaces the redo history. During recording the chord cancels only the open pass; it leaves the previous committed audio and undo history intact.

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
3. **Five tracks, backing pattern and DRAW.** Add voice allocation, quantized launches and a background service that survives view changes. Commit real trigger notes through the pattern API. Test drums plus two loop lengths, an occupied grid cell, a return from DRAW, internal and MIDI fixed-length capture, Start/Continue/Stop and clock loss, both chord press orders around a downbeat, first-take undo/redo across autosave, DRAW return while recording, and a reload with FX tails. Confirm exactly one trigger per intended launch.
4. **Pitch, stretch and stage endurance.** Ship Tape transpose first. Benchmark Stretch on one through five tracks with delay, reverb, backing voices and concurrent saving. Publish the tested tempo range, transpose range, duration and simultaneous stretched-track count. Test foot control and a full set on both hardware variants. Increase recording length only when storage throughput and dropout measurements support it.

The documented sample-voice limit is around 12 seconds. Four bars of 4/4 at 60 BPM take 16 seconds, so the UI must calculate and display what fits before arming. Longer phrases call for a separate buffered SD-streaming milestone. Fast-record, DRAW navigation, pattern access and voice controls already exist; sample-accurate overdub, session-owned kit transactions and sustained multitrack stretch are firmware work. Keep Looper’s controls, track policy and session UI inside the app. [Public app API](../../platformio/toern_app_api.h) · [Sample format and limits](../devdocs/docs/audio/samples.md)
