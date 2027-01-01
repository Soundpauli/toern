---
sidebar_position: 2
title: Firmware edits
description: Where a new menu page and a new saved setting have to land.
---

# Firmware edits

The sketch is one program. A new on-screen setting touches several files. GAIN (menu id 53) is the recent example: defines in `toern.ino`, EEPROM bytes, draw, encoder handling, `startNew()`, and the handbook.

Build with PlatformIO (`pio run -d platformio` from the repo root). See [Build setup](./build-setup). UI functions are marked `FLASHMEM` so they stay out of ITCM. Keep an eye on the ITCM line in the build output; it has to stay under 256 KB. Large buffers go in `EXTMEM` or `DMAMEM` — see [Memory](./memory).

## Add a menu page

Pages are `MenuPage` rows near the top of [`toern_menu.ino`](https://github.com/Soundpauli/toern/blob/main/platformio/toern_menu.ino). Each row has a 4-character name and an integer `mainSetting`. That integer is the `case` label in the draw and input switches. Pick one that is not already in `menuPages`, `lookPages`, `recsPages`, `midiPages`, `volPages`, or `etcPages`.

1. Add the row and bump the matching `*_PAGES_COUNT`.
2. Draw it in `drawMainSettingStatus`.
3. If an encoder changes a value, handle it in `handleAdditionalFeatureControls`. Reset encoder min/max when leaving the page, the same way ids 50 and 53 do.
4. If a knob **click** does something, handle it in `switchMenu` and in the button match inside `checkMode` (`toern.ino`), so the click is not treated as a generic menu action.
5. If the value must survive reboot, add an EEPROM offset as below, write the default in both the virgin-EEPROM path of `loadMenuFromEEPROM` and in `startNew()` (`toern_helpers.ino`), and apply it from `applyAudioSettingsFromGlobals` when it affects audio.
6. If a player can see it, update the handbook page for that menu.

## EEPROM bytes

Settings live at absolute address `EEPROM_DATA_START + offset` with `EEPROM_DATA_START` = **43**. A magic byte `0x5A` sits at absolute address **42**. Sample-pack 0 flags sit at absolute address **200** (`EEPROM_SP0_STATE_ADDR`), outside this table.

`SETTINGS_EEPROM_BLOCK_LEN` is **60**, so offsets **0 through 59** are copied to the SD settings backup. Offset **50** is the IMG migrate marker `0xA5`. Offset **51** is MIDI → TRIG (sidechain voice). Offset **52** is BPM EXT analog vs MIDI clock in. Offset **53** is MIDI → PQ-I: bits 0–2 PPQN index, bits 3–7 hold-off ms − 1. Offset **54** is MIDI → OVWR (0 = keep occupied cells, 1 = overwrite). Inserting a byte in the middle shifts every saved unit. A shorter backup leaves the missing bytes at 0; offset 42 absent means VMOD off, offset 43 absent means FIRE off. Offset 44 absent or out of 1–25 loads as count 8. Offset 45 absent loads as size 1. Offset 46 absent loads as gravity 0. Offset 47 absent loads as colour 8. Offset 48 absent means IMG off. Offset 49 absent or out of 0–3 loads as EYES 1MIN. Offset 51 absent or invalid loads as voice 1. Offset 53 defaults to byte 2 (4 PPQN, 1 ms hold-off). Offset 54 absent or >1 loads as OVWR OFF.

Offsets 32–33 and 34–35 are `uint16` values (`EEPROM.put`). Offset 33 is also written as a single format byte. Leave 32–35 alone.

| Offset | What |
|--------|------|
| 0 | recMode |
| 1 | clockMode |
| 2 | transportMode |
| 3 | patternMode |
| 4 | voiceSelect |
| 5 | fastRecMode (0=OFF, 1=INST, 2=SENS 3s countdown, 3=−CON, 4=+CON). Default 2 |
| 6 | recChannelClear |
| 7 | previewVol |
| 8 | flowMode |
| 9 | micGain |
| 10 | PPQN pulse packed byte |
| 11 | simpleNotesView |
| 12 | loopLength |
| 13 | ledMode |
| 14 | Stored CONTROL preference (0=PAGE, 1=VOLUME, 2=P+VOL); reserved in EEPROM and settings files |
| 15 | lineOutLevelSetting |
| 16 | lineInLevel |
| 17 | headphone volume (`GLOB.vol`) |
| 18 | cursorType |
| 19 | Cursor style: 0 NORM, 1 CHNR, 2 COLOR. COLOR lights a voice base color only while the cursor rests on that voice row. |
| 20 | previewTriggerMode |
| 21 | Bit 0: DRAW handedness. Bit 1: NEXT mute timing. Bit 2: P-MODE GLOB voice volume and mute (clear = PAGE). Older values 0–3 retain DRAW and MUTE. |
| 22 | colorScheme |
| 23 | stereoChannel |
| 24 | midiSendMode |
| 25 | Retained firmware setting; do not reuse |
| 26 | ledBrightness |
| 27 | spkrEnabled |
| 28 | midiNoteReceive |
| 29 | transportSendDelayMs |
| 30 | PPQN pulse width, ms |
| 31 | transportRcveDelayMs |
| 32–33 | codecHfCut (`uint16`) |
| 34–35 | draw-R mute mask (`uint16`) |
| 36 | childLockEnabled |
| 37 | MIDI pitch clamp |
| 38 | mixGain14 |
| 39 | mixGain58 |
| 40 | mixGainSynth |
| 41 | mixGainMaster |
| 42 | voiceMode (VMOD), 0 = off, 1 = on |
| 43 | fireVoice (MENU → APPS → FIRE), 0 = off, 15 = all voices, else voice 1–8, 11, 13, or 14 |
| 44 | fireLevel (MENU → APPS → FIRE), particle count 1–25. Encoder 2. Out of range loads as 8 |
| 45 | fireSize (MENU → APPS → FIRE), particle size 1–4. Encoder 1. Out of range loads as 1 |
| 46 | fireGravity (MENU → APPS → FIRE), 0–8. 0 keeps drifting sideways. Higher pulls toward the playhead. Encoder 3 after one click. Above 8 loads as 0 |
| 47 | fireColor (MENU → APPS → FIRE), 0–8. 0 white, 8 voice colour. Encoder 3 after a second click. Above 8 loads as 8 |
| 48 | imageMode (MODES → IMG), 0 = off, 1 = on |
| 49 | eyesMode (SETTINGS → ADVANCED → EYES), 0 = OFF, 1 = 1MIN, 2 = 5MIN, 3 = 15MIN. Out of range loads as 1 |
| 50 | IMG one-time migrate marker (`0xA5`) |
| 51 | sidechainVoice (MIDI → TRIG), 0 = OFF, else voice 1–8, 11, 13, or 14. Invalid loads as 1 |
| 52 | analogExtClock (BPM encoder-3 click in EXT), 0 = MIDI clock in, 1 = analog CLK-IN (J26) |
| 53 | MIDI → PQ-I. Bits 0–2: PPQN index 0..7 = 1/2/4/8/12/16/24/32. Bits 3–7: hold-off ms − 1 (1–32 ms). Default 2 (4 PPQN, 1 ms) |
| 54 | MIDI → OVWR, 0 = OFF (do not overwrite occupied cells), 1 = ON. Absent or >1 loads as 0 |
| 55 | SPKR polarity migrate marker (`0xA5`). Absent → invert legacy offset 27 once (old 1 = OFF) |
| 56 | REC>HPF. `1` = library biquad high-pass on the capture path (default). Codec ADC high-pass stays disabled |
| 57 | VOL>USBP. `1` = SMP voice 0 / preview also on USB. Default `0` |
| 58 | TRIG default-to-SENS migrate (`0xA5`). Absent and offset 5 == 1 → write 2 |
| 59 | PQ-I flags: bit 0 disables input, bit 1 selects negative (falling-edge) polarity. `0` = enabled/positive; absent or >3 defaults to `0`. Added at the end of the settings block; offset 53 remains unchanged |

Named constants for 38–41 are `EEPROM_MIX_GAIN_*` in `toern.ino`. Offsets 42 through 49 are raw bytes at `EEPROM_DATA_START + offset`.

## Sample voice gain

Voices 1–8 expose VOLUME beside DLAY on filter page 3 (encoder 2). `ARR_GAIN` uses a 0–32 slider, displayed as −16…+16; factor = slider / 16. `sampleFilterGain[0..7]` sits after each voice’s delay/effects output and before mixer1/2, independently of channel volume and fader velocity.

Pattern persistence reserves `SMP.param_settings[ch][14]` without changing `Device`. Values are encoded as `1048576.0f + slider`; untagged, fractional, non-finite, or out-of-range data reads as slider 16 (unity). Legacy files have nonzero spare values here, so do not interpret this slot as a plain slider. Use `setSampleVoiceGain`, `sampleVoiceGainSlider`, and `applySampleVoiceGain` for writes, reads, and hardware application. Page/all-filter/NEW resets return to unity; `loadSMPSettings` reapplies saved gain. Synth voices 11/13/14 have no V control.

## Cross-surface verification

When changing controls, update the simulator, operator handbook and developer contract together. `_debug/tests/test_touch_fill.py`, `test_fader_controls.py`, `test_pause_effects.py`, `test_voice_gain.py` and `test_sync_menu.py` exercise extracted firmware logic. `node _debug/tests/test_sim_performance.mjs` checks fill/SYNC rules and filter metadata; `node _debug/tests/test_sim_audio.mjs` checks the Web Audio graph and source release; `node _debug/tests/test_menu_navigation.mjs` checks real simulator inputs with mocked audio/browser boundaries. Navigation tests must bound page-seeking loops and fail if a moved page is unreachable instead of growing the audio-call log indefinitely.

Both matrix widths and both hardware input configurations need coverage: capacitive T4+T5 and external C+D are deliberately different. A successful browser build does not validate electrical input, DSP identity or Teensy timing. Retain the current `toern_hardware.h` selection when checking alternate build configurations.

Per-voice output routing is separate from the 60-byte CONFIG block. `2-CH` byte 23
now accepts mode 3 (CH). Four EEPROM bytes at offsets **62–65** hold two bits per
logical voice (0=L, 1=R, 2=Both, 3=default); offsets 60/61 remain the audio migration
marker and output drive. Offset **70** is VOLUME → BASS (`0` OFF, `1` ON, default OFF). Offsets 66–69 stay LGHT. Erased/default routing gives voices 1–3 left and others
right. Live route edits are applied under the audio/PIT guard; EEPROM updates wait
until playback/recording and pause tails are quiet. SD `settings.txt` retains its V1
payload, length and CRC, then appends optional `ROUTE=` (four little-endian bytes as
hex) and `RCRC=` (CRC32 of those bytes). Restoring an old backup or an invalid routing
extension uses the default map while retaining the valid base settings. Factory
initialization resets those four bytes to 0xFF. USB CONFIG clients remain compatible.

The unused top nibble of the existing 32-bit route word stores the silent TRIG
voice ID (1–14); 0 and 15 mean none. Existing two-bit L/R/Both/default assignments
remain unchanged. SC (formerly the per-voice OFF option) is effective only when that ID matches the current MIDI
TRIG voice. Choosing L/R/Both clears a matching silent ID. The same four EEPROM
bytes and ROUTE/RCRC backup extension preserve this setting; no format expansion
or reinterpretation of erased/default route bits is required.
