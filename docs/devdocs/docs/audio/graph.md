---
sidebar_position: 1
title: Audio graph
description: How audioinit.h wires samples, synths, FX, and the codec.
---

# Audio graph

The Teensy Audio design lives in [`audioinit.h`](https://github.com/Soundpauli/toern/blob/main/platformio/audioinit.h): object declarations plus `AudioConnection` patch cords. Open it like a schematic.

## High-level signal flow

```mermaid
flowchart LR
  S[Samples 1-8] --> ENV[Envelopes] --> BIT[Bitcrushers] --> FIL[Filters]
  FIL -->|1, 2, 4, 6-8| VERB[Treeverb sends]
  FIL -->|dry| DLY[Per-voice delay mix]
  VERB --> DLY
  DLY --> V[Sample V gain: 0x to 2x]
  V --> BANK[Sample buses]
  POLY[Poly 11: oscillators / ladders / envelopes] --> PFX[Shared crush / filter / reverb]
  MONO[Mono 13-14: oscillators / envelopes] --> MFX[Crush / filter: no reverb]
  BANK --> END[Final mix]
  PFX --> PD[Poly delay] --> END
  MFX --> MD[Mono delays] --> END
  END --> ROUTE[Output routing: ADV 2-CH]
  BANK -->|Split-bank mode| ROUTE
  PREV[Sample preview] --> ROUTE
  ROUTE --> PHANTOM[Phantom bass while the speaker amp is on]
  PHANTOM --> CODEC[SGTL5000: headphone / line out / speaker]
  ROUTE --> USB[Two-channel USB audio out, dry]
```

Exact node names differ per channel (`sound1`, `envelope1`, `bitcrusher1`, … and synth-side `Swaveform*`, `Senvelope*`, `Sladder*`).

## USB audio output

The build enables `USB_MIDI_AUDIO_SERIAL`. `usbMixR` and `usbMixL` copy the headphone buses into `AudioOutputUSB usb1` before the phantom-bass streams. USB audio therefore follows `SETTINGS → ADVANCED → 2-CH`, including the main/preview and split-bank modes, and stays dry when the speaker amp turns phantom bass on. I2S reaches the SGTL5000 through `phantomBassR` and `phantomBassL`. Connect USB-C to a computer and select the device as a two-channel recording input. No USB audio input is connected to the sampler.

## Mix gain and peak protection

Sample banks (`mixer1/2`), the synth bus, `mixer_end` and the headphone/USB route mixers use `AudioMixer4Limited`. Four float inputs are summed before conversion to 16-bit PCM; a 16-sample lookahead limiter keeps peaks at or below 32700, with 50 ms recovery. Input gains are not clipped separately, so signed cancellation remains valid. Default sample-bank and final sample gains are now 1.0 instead of 1/3 and 1/2. A lone sample therefore retains its level through these stages; velocity, channel volume, sample V gain and effects still apply. Synth final gain changes from 0.6 to 3.6, retaining the sample/synth balance below limiting.

Each limited mixer adds 16 samples (0.36 ms at 44.1 kHz). The normal bank → main → route path adds three windows, about 1.09 ms; split-bank output adds two, about 0.73 ms. Limiting can change the balance when a bank or final sum overloads. It cannot undo clipping already produced inside a voice or an effect before these mixers. `_debug/tests/test_audio_gain.py` exercises the actual mixer, four hits per bank, both banks plus synths/monitor/preview, gain boosts, polarity cancellation, recovery and dry/filter transitions.

## Why some objects are `EXTMEM`

Large sample PCM, delay storage, copy/original 512-note banks and `SMP` remain in PSRAM; the nine resident/staging `noteBanks` are in RAM2. Hot DSP state, small mixers, routing objects, sampler controllers and reverb tanks use internal memory to avoid per-sample PSRAM latency. The balanced reverb's denser tanks consume additional RAM1 — see [Memory](../contributing/memory).

## Custom nodes in `platformio/src/`

| Component | Why it exists |
|-----------|----------------|
| `resamplerReader.h` | Variable-rate / interpolated playback; TIME stretch control into WSOLA |
| `toern_wsola.h` | RAM-source WSOLA for independent time-stretch (filter page 1 TIME) |
| `effect_treeverb` | Full-rate balanced reverb: six combs and four diffusers per object, buffers in RAM1 |

`toern.ino` includes `platformio/src/effect_treeverb.h` and sets `FASTLED_ALLOW_INTERRUPTS 0` so LED updates don’t fight the audio ISR world.

## Changing the graph

1. Edit objects/connections in `audioinit.h` (Arduino Audio System Design Tool exports are a common starting point).
2. Update any pointers/arrays in filter/synth code that assume channel → object mapping.
3. Revisit mixer gain constants (`GAIN_*`, `MIX_*`) so summed voices don’t clip.
4. Test with multiple simultaneous sample hits + synths — headroom bugs show up under load, not silence.

## MAIN, PREV and output drive

`headphoneVolumeLinear()` maps MAIN 0–100 using the codec-style taper in the digital path (0 is silence), with the headphone amp full. `previewVolumeGain()` supplies an independent PREV 0–100 taper; the RAM preview mixer input is 1.25× the SD input to match audition levels. Do not replace these with linear sliders in ports.

DRV 0–6 dB (default 0) uses `outputDriveGain()` on the main route before the route limiter. It does not redefine preview volume. LOUT displays 1–19, mapped in reverse to codec settings 31–13. `applyStereoChannelRouting()` owns OFF, M+P and L+R. The `mixer_stereoL/R` buses feed `phantomBassL/R` and then I2S. USB is mixed separately and does not pass through those streams. `SETTINGS → ADVANCED → USBP` gates sample-browser audition to USB. Phantom bass follows the running speaker amp, the same condition as `applySpkrHardware()`: SPEAKER on, and not recording, fast record, FIREWORK scratch, or TUNE monitor. It keeps the dry signal and adds harmonics around 700–2800 Hz. Headphones and line out share that codec path, so they hear the same processing. The speaker is an analog tap of the right headphone output through the PAM8403. VOLUME → BASS enables SGTL5000 `enhanceBass` only while that amp is off. Use [J1](https://inside.toern.live/#J1), [J5](https://inside.toern.live/#J5), [U3](https://inside.toern.live/#U3) and [J4](https://inside.toern.live/#J4) to locate the hardware endpoints.

## BACK stereo SD output

`MODES → BACK` uses a separate `AudioPlayBackingTrack` instance wrapping the
existing `AudioPlaySdWavPreview` engine. Its stereo outputs connect to input 3 of
both the I2S route mixers and the USB mix copies. MAIN/DRV controls this path;
normal main, preview and split-bank inputs are muted while BACK is active.
BACK is exclusive: its early loop branch suspends other foreground functions,
and Touch 1 stops the stream and restores the normal routing. See
[Modes → BACK](../core/modes.md#back-exclusive-sd-backing-track-player) for its
controls, WAV limits and ISR/SD coordination. New transport/UI handlers live in
flash (`FLASHMEM`); the existing audio ISR remains in fast memory.

### Independent channel routing (2-CH → CH)

Mode 3 adds per-voice physical Left/Right/Both assignments for 1–8, 11, 13 and 14.
Encoder 1 selects a voice, encoder 2 changes its destination, encoder 3 selects
OFF/M+P/L+R/CH. The default CH map is 1–3 left, all remaining voices right.
The sample taps are `sampleFilterGain[0..7]`; synth taps are `voiceDelayMix[8..10]`,
so each voice's filter/reverb/delay follows its assignment. Two limited 11-input
mixers retain the 1–4/5–8/SYN/ALL gain scales and feed stereo/USB input 2 in CH.
They drain without allocating output blocks outside CH. Fixed `splitSelectLeft/Right`
mixers select the custom or legacy split using gains; mode changes never disconnect
or reconnect audio/USB inputs. Mixer updates use the audio/PIT state guard.
The physical left output is I2S/USB channel 0 (`mixer_stereoR` / `usbMixR` despite
the historical name); physical right is channel 1 (`mixer_stereoL` / `usbMixL`).

Input monitor stays excluded in CH. While the sample browser is open, preview is
routed to both physical outputs in L+R and CH; leaving the browser mutes that
preview again. USB sample-browser audition still follows USBP. BACK keeps its
dedicated stereo route. The on-card Device/pattern
layout and 60-byte USB configuration block stay unchanged. Routing uses the
separate settings extension described in [firmware edits](../contributing/firmware-edits).

The current MIDI → TRIG voice additionally offers **SC** (sidechain only) in CH
routing. Sequencer/fill notes emit J27 pulses, then skip the selected voice's audio
trigger. Both custom output gains for this voice are also zero, silencing existing
effects tails. Other voices retain their gains, routes and audio triggers; no mute
state is changed. `setSidechainVoice()` and EEPROM load reapply channel output gains.
If the TRIG selection changes or is disabled, the previous voice resumes its base
L/R/Both route. Other voices cannot select SC. The CH screen uses a `CH01`-style
header and a separate L/R/LR/SC value. Previously saved silent OFF assignments load
as SC with the same storage encoding.
