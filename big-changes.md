# Big changes since `fixer-notenspeicher`

This note lists every change made after the branch `fixer-notenspeicher` was created.

| Item | Value |
| --- | --- |
| Branch created from | `f6758730` — Point the v3.13 Beta wizard at the playing A–H page fix. |
| Branch tip | `fixer-notenspeicher` still points at `f6758730`. The branch itself has no commits. |
| Work landed on | `main` |
| Firmware commit | `c923a8ac` — Store notes sparsely, add speaker bass and FIREWORK, and reload voice 1 volume for v3.15. |
| Catalog commit | `e0bf27c8` — Point the v3.15 Beta wizard at the sparse note store and speaker bass release. |
| Range | `f6758730..e0bf27c8` |
| Firmware version | `v3.13` → `v3.15` |
| Diff size | 97 files, 4537 insertions, 896 deletions in the firmware commit, plus the catalog pointer |

The published Beta channel on `firmware.toern.live` is `v3.15` from `c923a8ac`, source `e222129fcfd990d0bd5e99ec4c22f77130b0ae9f0a77c7e01f7f5aad1fb9f745`. Default stays `v3.05` at `782d78106e845061f468d0ef859ed731369d4dae`.

## Sparse note store

The dense pattern grid is replaced by a fixed store of notes that are actually set.

- New header: `platformio/src/toern_note_store.h`.
- Each stored note is 8 packed bytes: step, row, channel, velocity, probability, condition, MIDI pitch.
- A bank holds at most **512** notes (`NOTE_STORE_CAP`).
- Eight A–H banks plus one staging bank live in RAM2 as `DMAMEM NoteBank noteBanks[9]`.
- Copy, undo, and page scratch banks use the same 512-note layout in PSRAM: `tmp`, `original`, `pageTmp`.
- The live grid is a `NoteGridView`. Reading a cell returns one displayed note. Writing a cell stores or replaces that voice.
- Different voices may share the same step and row. The same voice still has at most one note on that cell.
- A new note is refused when the bank already holds 512 notes. Editing an existing note still works.
- The grid shows the focused voice when that voice is on the cell, otherwise one of the stored voices.
- Simple notes view draws each voice on its home row, so shared voices stay visible there.
- `noteBankLen()` treats a count above 512 as empty, so a leftover RAM2 count cannot walk off the bank.
- Boot clears every note bank immediately after `Serial.begin`, before the logo. RAM2 and PSRAM keep the previous image across reset, and an uncleared count crashed playback after start.
- Cleared banks: the nine `noteBanks`, `tmpBank`, `originalBank`, `pageTmpBank`, and the subpattern scratch banks.

Playback, paint, unpaint, copy, undo, generation, MIDI record, fast record, pattern slots, file load/save, and the USB pattern transfer all read and write through this store.

### Editing

- DRAW paint places the current voice on the cell and leaves any other voice already stored there.
- Unpaint removes the current voice. Other voices on that cell stay.
- Image mode still replaces the displayed cell channel.
- SINGLE paint and unpaint follow the same current-voice rule.
- App controller toggles remove the current voice when that voice is already on the cell, and paint when the cell is empty or holds another voice.
- MIDI recording can add the recorded voice beside another voice. Glide continuation looks up that voice on the previous and current step.
- Fast-record `placeTrigger()` clears only the recorded voice on the page span, then places the new trigger. Another voice on the destination cell no longer blocks the trigger. A full bank still refuses a new note.
- Fill triggers write through the note bank.

### Generation

- Companion generation in DRAW keeps another voice on the chosen row and adds the generated note beside it.
- The same voice still cannot share a cell. That note moves within four rows, or it is skipped when none of those rows is free of this voice.
- `companionFreeRow()` chooses that row.
- AGENT performance pages still keep one note per cell. AGENT, LOOPER, TUNE, and SCRIBE now copy notes by value because a grid read is no longer a stable reference.
- SCRIBE pending cells no longer keep a pointer into the grid.

### Pattern files and USB transfer

Pattern files keep the legacy prefix so older firmware can still read the first note of each cell.

- Legacy body: `4096 × 4-byte Note`, `FF FE`, raw `SMP`, optional `TPIT` pitch bytes, optional `TSUB` identity.
- The first note of each cell, the lowest channel, stays in that prefix.
- Every further note on the same cell is appended after `TPIT` and `TSUB` as a `TNOT` version-1 tail.
- Each extra record is 8 bytes: step, row, and the stored note fields.
- Older firmware ignores the extra tail.
- Old files still load: each occupied cell becomes one stored note.
- A file with more than 512 notes is rejected.
- Load stages the full payload before replacing live state. A failed extra-note record leaves the previous bank in place.
- USB `GETPAT` / `PUTPAT` / `PUTSUB` use the same image. The base size stays 20,494 bytes. The transfer grows by the `TNOT` tail.
- `PUTPAT` and `PUTSUB` validate the complete image, including the 512-note limit, before changing the live bank. A failed apply restores the backup bank.
- The streaming pattern reader and writer in `platformio/src/toern_pattern_io.h` load and emit the extra tail.

## Cursor COLOR

`PREFS → CURSOR` now cycles `NORM`, `CHNR`, and `COLOR`.

- Stored in EEPROM byte `EEPROM_DATA_START + 19`.
- `0` NORM, `1` CHNR, `2` COLOR. Values above 2 are rejected by the settings validator.
- Factory reset writes NORM.
- COLOR keeps the DRAW base wash dark except on the voice row the cursor rests on.
- FULL: other voices’ notes draw in the muted base color. The selected voice row stays the base wash even where another voice’s note lies.
- EASY: the focused voice stays on its home row in the voice colour. Other voices’ notes are dimmed. A home-row cell with no note of that voice keeps the base wash.
- SINGLE: COLOR shows only the current voice.
- A muted selected row stays lit.
- The COLOR wash redraws as soon as the cursor changes voice.
- Page-number overlay still flashes in NORM, CHNR, and COLOR.
- The firmware setup wizard on `firmware.toern.live` offers the same COLOR choice and writes cursor style 2.

## FIREWORK

New optional app under `platformio/apps/firework/`.

- Flag: `TOERN_APP_FIREWORK`. Default `0` in `toern_apps_config.h` and `teensy41-base`.
- Enabled in the capacitive `teensy41-no-usbhost` build.
- Standalone profile: `teensy41-app-firework`.
- Not offered in the `firmware.toern.live` wizard catalog. Recommended beta apps stay AGENT, KITTY, NOVATION, MIDIMAP, REMOTE, and LOOPER.
- FIREWORK pauses the sequencer and paints a black matrix.
- Rockets leave from the left bottom, the right bottom, or between. Some fly straight, some curve.
- Several rockets and bursts can be in the air together. At most three rockets stay in the air.
- Each explosion triggers one sample voice, cycling through voices 1–8.
- About one explosion in three may be cut by the matrix edge. The others stay inside.
- Each burst is randomly a round ring or a set of spokes. The shape opens and fades. Colours change from rocket to rocket.
- Now and then, `2027` fades in behind the rockets as white digits with a red halo.
- Encoder 1 turn sets launch rate 1–16.
- Encoder 1 press starts a recording, press again to stop, up to 6 seconds. Voices stay silent while it records.
- Encoder 2 sets rockets per salvo, 1–2.
- Encoder 4 or touch 1 returns to APPS.
- A stopped take is split at silence onto voices 1–8. Each slice starts at the sound and keeps the decay until that sound is quiet. Up to eight slices are kept. Voices without a slice stay as they were. Slices are saved like other recorded takes.
- The scratch take uses the preview sample slot. Chop logic is in `firework_chop.h`. Capture and voice write live in `toern_record.ino`.
- While FIREWORK is open the LED presenter runs at 60 fps, then returns to 30 fps.
- The pool is three rockets and three bursts and does not allocate.

## Speaker phantom bass and VOLUME → BASS

The built-in speaker is the CES-402414-28-L200, specified from about 1 kHz. Low fundamentals are reinforced with harmonics the cone can play.

- New kernel: `platformio/src/toern_phantom_bass.h`.
- `phantomBassR` and `phantomBassL` sit between `mixer_stereoL/R` and I2S.
- USB audio is mixed separately by `usbMixL` and `usbMixR` before those streams, so USB stays dry.
- Phantom bass turns on with the speaker amp: SPEAKER on, and not recording, fast record, FIREWORK scratch, or TUNE monitor.
- The dry signal stays in the mix. The kernel adds harmonics roughly from 700 Hz to 2.8 kHz. A 60 Hz tone is shaped hard enough for those upper partials.
- Headphones and line out share the codec path, so they hear the same processing while the speaker amp runs. The speaker itself is the analog tap of the right headphone output through the PAM8403.
- While the speaker amp runs, each phantom-bass stream uses one extra audio block from the 96-block pool.

`MENU → VOLUME → BASS` is setting ID 75.

- Encoder 3 and its click select OFF or ON. Default OFF.
- Persisted at `EEPROM_DATA_START + 70` (`EEPROM_CODEC_BASS_ADDR`).
- Factory reset and an invalid EEPROM byte set BASS to OFF.
- ON enables SGTL5000 `enhanceBass(0.45, 0.40, 1, 3)` only while the speaker amp is off. The complementary high-pass is bypassed. Cutoff is 150 Hz. The fundamental is kept.
- HF-CUT can leave the DAP active when BASS is on. Auto-volume and surround stay off.
- SPEAKER ON keeps the saved BASS value and uses phantom bass instead. Codec bass returns when the speaker amp is off again.
- SETS snapshots move from `TOERN_SETTINGS_V3` to `TOERN_SETTINGS_V4` and store the bass byte. V2 and V3 snapshots still load, with bass OFF.

## Voice 1 volume after the input row

Leaving DRAW row `y == 1` for voice row `y == 2` could apply the input-gain encoder value to voice 1.

- On `y == 1` with input monitoring OFF, encoder 2 is parked on mic gain or line-in level.
- Monitoring ON already set `ctrlLastChannel = -1` so the next voice row reloads that voice’s level.
- Monitoring OFF now does the same. Without that reload, the gain counter became voice 1 volume. Mic gain 25 clamps to volume 16.
- Voices 2–14 were unaffected because changing channel already reloaded the encoder.
- Host check: `_debug/tests/test_volume_unmute.py`.

## FN + encoder 1 fast filter

Encoder 1 counts the opposite way from encoders 2–4. Its FN fast-filter turn is inverted so a clockwise turn increases the filter value. Encoders 2–4 keep their previous direction. `_debug/tests/test_fn_inputs.py` expects the inverted encoder-1 delta.

## RAM1

Teensy 4.1 copies hot code into ITCM, allocated in 32 KB banks. The recommended builds previously sat on 8 banks, 262144 bytes. The note-store lookups grew ITCM past that limit, and both `teensy41` and `teensy41-modulr` failed with negative RAM1.

Cold functions were marked `FLASHMEM` so they stay in flash:

- `paint()` and `unpaint()` in `platformio/toern.ino`
- `drawCursor()` in `platformio/toern_ui.ino`
- `sdSerCmdGetPat()`, `sdSerCmdPutPat()`, `sdSerCmdPut()`, and `sdSerCmdGet()` in `platformio/toern_sd_serial.ino`

`updateNeoSliderVolume()` stays in ITCM. `_debug/tests/test_fader_controls.py` requires that.

Published recommended builds:

| Build | RAM1 variables | RAM1 code | Padding | Free for local variables |
| --- | --- | --- | --- | --- |
| Beta normal | 238368 | 259160 | 2984 | 23776 |
| Beta modular | 238496 | 261592 | 552 | 23648 |

Both also report RAM2 variables 245824 and 278464 bytes free.

The SD upload host tests now accept a `FLASHMEM` prefix and define `FLASHMEM` as empty when they compile extracted firmware functions on the host: `_debug/tests/test_sd_upload_protocol.py` and `_debug/tests/test_sd_subpattern_transfer.py`.

## Simulator

The simulator follows the sparse store, COLOR cursor, BASS menu, and `v3.15`.

- New module: `tools/sim/src/firmware/noteStore.js`.
- Pattern RAM exchange sends and receives the `TNOT` extras.
- `buildData.js` is synced from the firmware: version `v3.15`, VOLUME includes BASS. The previous generated file still said `v3.11` and still listed CONTROL under PREFS. Firmware PREFS already omitted CONTROL at the branch base.
- Device, pattern file, screens, autogen, library, looper, and random paths read and write shared cells through the note store.
- CURSOR in the simulator includes COLOR and follows the same FULL, EASY, and SINGLE rules.

## Firmware site and catalog

- Setup wizard adds `COLOR — light only the selected voice`.
- Beta catalog version `v3.15`, commit `c923a8ac7fab327e4e36294a70d37fa5f283486f`.
- `tools/firmware/public/firmware-version.json` beta label is `v3.15`. Default label stays `v3.05`.
- `tools/firmware/tests/release.test.mjs` pins the new beta commit.
- Verified beta HEX downloads:
  - Normal job `d191251613807541f7b9366202f1bb74ed8dd4acbbc40373fb1983bccfc22896`, 1506466 bytes, SHA-256 `8f87466d512f2a0942dcfb95a26727102ff7a570efc14bda73bdeec363442848`.
  - Modular job `bb96a1e8b58ba0655ac2302bc6d21a2de2f905b43b520cdbad3f91c213a06cd7`, 1515106 bytes, SHA-256 `5c2234007a5e4dfafd7afc50ecb598624be4126169fcdb7ab6b313f7a5faeaa1`.
- Both decoded payloads contain `v3.15` and `BASS`, and do not contain `v3.05`, `v3.13`, `XMAS`, or field-debug markers.
- Default jobs stayed cached:
  - Normal `e7c606f88d7aab2a73ff87607b01cdb43ad10119f6219d7ebfeba390ac08b31c`, SHA-256 `8c81cddb7bb7939aaa8bd396c5d366f3b7011d718be676e5cc3108cdbc608e0f`.
  - Modular `57c9d85c3d631bcd02a9ad83ff8548c4af0011e47bad96fb0290def3de0570d3`, SHA-256 `30a78d230e007286182f12eb8d578e985d0d0c85b2c42536de620dfe0d955559`.

## Tests

New host tests:

- `_debug/tests/test_note_store.py` — insert, shared voices, 512 limit, erase, conversion, stale count.
- `_debug/tests/test_phantom_bass.py` — bypass, and 60 Hz harmonics in the speaker band.
- `_debug/tests/test_cursor_color.py` — COLOR style 2 and the base wash following the cursor voice row.
- `_debug/tests/test_firework_app.py` — launches, curves, and a sample on each explosion.

Updated host tests cover the note-store grid API, shared-cell generation, MIDI recording, boot recovery, settings snapshots and presets, pattern transfer, menu navigation, and the voice-1 volume reload.

## Documentation

Handbook pages updated: apps, audio path, generation, matrix, menus, pattern, prefs, reference, sequencing, volume, and the LED preview script.

Devdocs updated: app overview and API, audio graph, data model, modes, memory, firmware edits, settings presets, menu, SD storage, UI LEDs, SD tool, and intro.

App READMEs list FIREWORK. The capacitive no-USB-host profile is the build that includes it.

## Files

### Added

- `_debug/tests/test_cursor_color.py`
- `_debug/tests/test_firework_app.py`
- `_debug/tests/test_note_store.py`
- `_debug/tests/test_phantom_bass.py`
- `platformio/apps/firework/README.md`
- `platformio/apps/firework/app.cpp`
- `platformio/apps/firework/firework_chop.h`
- `platformio/apps/firework/firework_engine.ino.h`
- `platformio/apps/firework/toern_app_firework.ino`
- `platformio/src/toern_note_store.h`
- `platformio/src/toern_phantom_bass.h`
- `tools/sim/src/firmware/noteStore.js`

### Firmware

- `platformio/toern.ino` — version, note banks, boot clear, paint/unpaint, playback and edit paths, phantom-bass enable, codec bass, COLOR redraw, voice-volume reload, `FLASHMEM` on paint and unpaint.
- `platformio/toern_ui.ino` — COLOR drawing, shared-cell display, `FLASHMEM` on `drawCursor()`.
- `platformio/toern_menu.ino` — BASS page, COLOR cursor, snapshot bass, factory reset.
- `platformio/toern_fileoperations.ino` — save and load the `TNOT` tail.
- `platformio/toern_sd_serial.ino` — pattern RAM image with extras; `FLASHMEM` on GET, PUT, GETPAT, and PUTPAT.
- `platformio/toern_generate.ino` — companion placement beside another voice.
- `platformio/toern_pattern_slots.ino` — A–H banks as 512-note stores.
- `platformio/toern_midi.ino` — record and glide on shared cells.
- `platformio/toern_record.ino` — FIREWORK scratch record and silence chop.
- `platformio/toern_fn.ino` — encoder 1 fast-filter direction.
- `platformio/toern_helpers.ino` — factory BASS off and cursor style comment.
- `platformio/toern_app_api.h`, `platformio/toern_app_controller.ino`, `platformio/toern_app_performance.h`, `platformio/toern_app_performance.ino` — grid views and scratch-record API.
- `platformio/toern_apps.ino`, `platformio/toern_apps_config.h`, `platformio/platformio.ini` — FIREWORK registration and build flags.
- `platformio/audioinit.h` — phantom-bass nodes and dry USB mix.
- `platformio/src/toern_pattern_io.h` — streaming `TNOT` reader and writer.
- `platformio/src/toern_fast_record.h` — trigger placement on a shared cell.
- `platformio/src/toern_settings_config.h` — cursor style up to 2.
- `platformio/src/toern_settings_snapshot.h` — settings V4 with bass.
- `platformio/toern_remote_ui.ino` — focused voice on a shared cell.
- `platformio/apps/agen/agen_engine.ino.h`, `platformio/apps/looper/kit.h`, `platformio/apps/scribe/host.h`, `platformio/apps/tune/host.h` — note copies instead of grid references.

### Other

- Host tests listed above, plus the existing tests updated for the new grid and menu.
- Handbook and devdocs listed above.
- `tools/firmware/setup-settings.js`, `tools/firmware/tests/setup.test.mjs`
- `tools/firmware/public/firmware-releases.json`, `tools/firmware/public/firmware-version.json`, `tools/firmware/tests/release.test.mjs`
- `tools/sim/src/firmware/autogen.js`, `buildData.js`, `device.js`, `library.js`, `looper.js`, `patternFile.js`, `random.js`, `screens.js`, `tools/sim/src/main.js`
