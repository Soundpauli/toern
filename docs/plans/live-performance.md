# Live performance and responsiveness

Status — firmware changes implemented for the ten audit findings. Hardware qualification and the wider delay audit remain open. Audit baseline 9f155621. Applies to standard TÖRN and MODULR.

## Firmware changes and remaining hardware checks

- ON1 latches the sample slot at arm time. The audio callback writes directly into that slot. At loop end the sequencer publishes the completed frames before triggering notes on the same downbeat. WAV persistence still runs in the foreground. Verify the first and last audio blocks with a repeated transient and change to a synth during count-in.
- On SMCMIX alternate R1 and R2 with different filter pages and parameter values. Verify that only intentional turns change settings.
- Exercise DIN clock at each J25 rate, with simultaneous sidechain pulses, Stop, Continue, transport offsets and saturation. Check physical edge intervals and the two TX rejection counters.
- Compare loaded page transitions with unchanged pages. Measure worst-case audio update duration, missed blocks and panel service gaps.
- Playback checkpoints default off. Save before powering down. Test preview truncation on a disposable card and verify fader recovery.

- Check an interrupted sample swap while a voice is sounding. Only the last output value is retained for a one-block release. Exercise fast browsing and immediate retriggering.
- Monitor encoder INT on pin 27. A low level, a mode change, FN change, bus recovery or synthetic turn requests a scan. A 16 ms fallback covers missed interrupts. Confirm long holds and FN release with all faders moving.
- Check SMCMIX reconnects with a busy USB input. Connection cleanup reads up to 16 messages per loop pass.

## Release priorities

1. Protect sample memory by latching and validating the recording voice through count-in, capture and stop. Refresh filter state on SMCMIX voice changes before processing turns. End failed previews and restore faders.
2. Measure loop, MIDI service and input gaps before and after each change. Remove blocking waits, starting with battery sampling and live UI feedback.
3. Measure four-fader latency with the new 50 kHz external panel setting. Compare against the previous 25 kHz baseline. Check bus errors and recovery with the longest supported panel cable.
4. Verify MIDI-to-analog pulse timing, ON1 capture alignment, MIDI overflow handling and playback SD stalls under simultaneous load. Measure audio and clock outputs externally.

## No blocking waits

Target zero blocking delay() calls in project-owned firmware, including setup, apps and error paths. Prevent new calls in CI and track remaining sites until zero. Distinguish the audio effect method voiceDelay[idx].delay() from a blocking wait. Audit delayMicroseconds(), busy loops, retries and library calls separately. Preserve electrical minimum timings and debounce intervals through scheduled state transitions. Never replace a delay with a spin loop.

### Battery first

- At the audit baseline in platformio/toern.ino, getBatteryPercent() took eight readings and waited 1 ms after each, including the last. The grid warning requests two batches at 55 and 60 seconds. In platformio/toern_menu.ino, BATT requests a batch on each render.
- Service one due ADC reading per foreground pass, at least 1 ms apart, using wrap-safe elapsed time. Never catch up in a burst. Publish only completed eight-reading averages. Keep integer averaging, calibration, rounding and the percentage curve unchanged.
- Start a batch early for the first display. Render the last complete value or a pending indicator until valid. Refresh while BATT is visible without restarting an active batch. Rendering must never call the ADC.
- Keep two distinct warning batches about five seconds apart. After stalls, require a fresh second reading at least five seconds after the first. Warn for five seconds only when the two percentages match in 1..BATT_WARN_PCT. Never count the same cached batch twice.
- Test with simulated time, slow loops, rollover, repeated renders, matching and mismatched low values, zero, threshold and warning expiry. On both boards trace at least two warning cycles and continuous BATT rendering under MIDI and panel load. Verify no eight-millisecond wait and log worst-case service gaps.

### Other paths

- NEW (300 ms) and cancel (one second) use timed overlays. Keep input, MIDI and playback serviced. Test dismissal and mode changes.
- SD retries run at most once per second. During startup, card-dependent initialization resumes on insertion. At runtime a failed action returns to the controls. Verify absent card, reinsertion and transport responsiveness.
- Convert boot pad checks, panel initialization, hardware settling and reset feedback to staged operations. Test cold starts, held pads, missing peripherals and reset ordering. Review I²C recovery pulses and SD serial pacing separately.
