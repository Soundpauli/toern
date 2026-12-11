---
sidebar_position: 2
title: File map
description: What each firmware file is responsible for.
---

# File map

The core `.ino` tabs in `platformio/` share a sketch translation unit. Each optional app compiles independently through `apps/<name>/app.cpp` and self-registers against the public app API; its UI and engine stay inside its folder.

## Sketch root: `platformio/`

| File | Responsibility |
|------|----------------|
| [`toern.ino`](https://github.com/Soundpauli/toern/blob/main/platformio/toern.ino) | Version, includes, enums, `Mode`/`Note`/`Device`/`GlobalVars`, encoder + touch input, mode switching, playback timers, `setup`/`loop`, most glue |
| [`toern_ui.ino`](https://github.com/Soundpauli/toern/blob/main/platformio/toern_ui.ino) | LED matrix drawing: grid, cursor, status, BPM screen, overlays |
| [`apps/touchy/toern_app_touchy.ino`](https://github.com/Soundpauli/toern/blob/main/platformio/apps/touchy/toern_app_touchy.ino) | TOUCHY input mapping and flying cat display; reuses voice audition, pitch/effects, Fastrec, SMP and FILTER |
| [`apps/backing/toern_app_backing.ino`](https://github.com/Soundpauli/toern/blob/main/platformio/apps/backing/toern_app_backing.ino) | Exclusive BACK player, SD folder picker, transport controls and display; `apps/backing/play_backing_track.*` adapts the existing WAV engine |
| [`toern_menu.ino`](https://github.com/Soundpauli/toern/blob/main/platformio/toern_menu.ino) | Nested menu UI (PATT / KIT / SMP / BPM / VOL / SETT / REC / MIDI / MODE / ETC / APPS), settings persistence hooks |
| [`toern_helpers.ino`](https://github.com/Soundpauli/toern/blob/main/platformio/toern_helpers.ino) | Pattern generation helpers, sample browser lists, misc utilities |
| [`toern_sample.ino`](https://github.com/Soundpauli/toern/blob/main/platformio/toern_sample.ino) | Sample preview, trim, load into voices, SD I/O yielding while audio runs |
| [`toern_synths.ino`](https://github.com/Soundpauli/toern/blob/main/platformio/toern_synths.ino) | Poly/mono synth voice allocation, presets, `playSound` / `stopSound` |
| [`toern_midi.ino`](https://github.com/Soundpauli/toern/blob/main/platformio/toern_midi.ino) | MIDI in/out, clock master/slave, transport, pulse-clock options |
| [`toern_filter.ino`](https://github.com/Soundpauli/toern/blob/main/platformio/toern_filter.ino) | Apply filter/FX graph parameters; smooth mixer gain transitions |
| [`toern_filterUI.ino`](https://github.com/Soundpauli/toern/blob/main/platformio/toern_filterUI.ino) | Filter-mode sliders on the matrix, encoder color cues |
| [`toern_parameters.ino`](https://github.com/Soundpauli/toern/blob/main/platformio/toern_parameters.ino) | Defaults and parameter setters (`setParams`, envelopes, synth presets) |
| [`toern_fileoperations.ino`](https://github.com/Soundpauli/toern/blob/main/platformio/toern_fileoperations.ino) | Pattern/project save & load on SD |
| [`toern_sd_serial.ino`](https://github.com/Soundpauli/toern/blob/main/platformio/toern_sd_serial.ino) | USB-serial SD file server (any screen; ETC → WEB shows WEB) |

## Headers

| File | Responsibility |
|------|----------------|
| [`audioinit.h`](https://github.com/Soundpauli/toern/blob/main/platformio/audioinit.h) | Full Teensy Audio object graph + connections |
| [`notes.h`](https://github.com/Soundpauli/toern/blob/main/platformio/notes.h) | Pitch/frequency tables |
| [`colors.h`](https://github.com/Soundpauli/toern/blob/main/platformio/colors.h) | Channel / UI color definitions |
| [`font_3x5.h`](https://github.com/Soundpauli/toern/blob/main/platformio/font_3x5.h) | Tiny bitmap font for matrix text |
| [`icons.h`](https://github.com/Soundpauli/toern/blob/main/platformio/icons.h) | Icon bitmaps for menu/status |

## `platformio/src/` (custom audio and storage helpers)

| File | Responsibility |
|------|----------------|
| [`platformio/src/resamplerReader.h`](https://github.com/Soundpauli/toern/blob/main/platformio/src/resamplerReader.h) | Modified variable-rate sample playback (from teensy-variable-playback lineage) |
| [`platformio/src/effect_treeverb.*`](https://github.com/Soundpauli/toern/blob/main/platformio/src/effect_treeverb.h) | Active per-voice reverb; light 4/2 default, balanced 6/4 in MCP profile |
| [`platformio/src/effect_freeverb_dmabuf.*`](https://github.com/Soundpauli/toern/blob/main/platformio/src/effect_freeverb_dmabuf.h) | Legacy Freeverb reference for host comparison tests; excluded from the firmware build |

## Other trees (not the firmware sketch)

| Path | Role |
|------|------|
| `docs/handbook/` | End-user guide (HTML); published at [handbook.toern.live](https://handbook.toern.live/) |
| `hardware/PCB/toern_revJ/` | Current KiCad board — see [Hardware overview](../hardware/overview) |
| `tools/` | Host-side utilities — see [Tools overview](../tools/overview) |
| `docs/devdocs/` | **This** Docusaurus site (code + hardware + tools docs) → [docs.toern.live](https://docs.toern.live/) |
| `website/` | Project website (local / deploy-only; gitignored) |
| `_private/internal-docs/` | Scratch notes / plans (gitignored) |

## Size intuition

`toern.ino` is the largest file by far (over 12k lines in the audited source). Prefer adding focused logic to an existing `toern_*.ino` (or a new one) rather than growing the main file further when practical.

`platformio/src/pattern_transaction.h` provides destination-specific pattern commit, recovery and explicit slot deletion helpers. Tests for storage and MIDI live under `_debug/tests/`.

## Additional current ownership

| Source | Responsibility |
| --- | --- |
| `toern_app_api.h`, `toern_apps.ino` | App registry/lifecycle and basic hardware, drawing, voice and transport services |
| `toern_app_performance.*`, `toern_app_generation.h` | Optional performance callbacks and shared pattern primitives; AGEN/AUTO policy stays in their app folders |
| `toern_app_controller.*` | Basic sequencer/voice/subpattern operations and controller notification callbacks |
| `apps/agen/`, `apps/auto/`, `apps/song/` | Complete generator/arranger engines, settings, controls and displays; see `platformio/apps/README.md` for individual build profiles |
| `toern_fn.ino` | FN input modifier, release latching, direction and bank/page selector dispatch |
| `toern_pattern_slots.ino`, `src/toern_pattern_slots.h`, `src/toern_pattern_io.h` | A–H family index, resident bank cache, incremental validation and cooperative writes |
| `src/toern_kit_writer.h`, `src/toern_kit_source.h` | Transactional PCM kit save and `tsrc` source identity |
| `src/toern_mix_limiter.h`, `src/mixer_limited.h` | Float summing, lookahead peak limiting and recovery |
| `apps/launchpad/toern_launchpad.cpp` | USBHost_t36 Launchpad input, mixer/grid mapping, feedback and host lifecycle |
| `toern_settings_serial.ino`, `src/toern_settings_config.h` | Configuration transport and validation |
| `toern_hardware.h`, `toern_i2c.cpp` | Build-time panel selection, disabled-slider mask and primary-bus initialization/timing wrappers |
| `tools/board-explorer/` | Derived revJ board/pad/net and housing visualization; [explorer workflow](../hardware/board-explorer) |
