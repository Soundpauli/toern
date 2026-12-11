---
sidebar_position: 7
title: Board explorer
description: Inspect revJ components, nets and assembly context alongside the firmware sources.
---

# Board explorer

The [standalone revJ explorer](https://inside.toern.live/) connects the board model to its component catalog and pad/net peers. Use it for connector identification, signal tracing and mechanical context. The electrical source of truth remains [`hardware/PCB/toern_revJ/`](https://github.com/Soundpauli/toern/tree/main/hardware/PCB/toern_revJ).

<iframe src="https://inside.toern.live/#J4" title="Interactive TŒRN revJ component and net explorer" loading="lazy" style={{width: '100%', height: '600px', border: 0}} />

[Open full size](https://inside.toern.live/). If the embedded viewer is unavailable or too narrow, use the full-size link. The references below remain usable without WebGL.

## Start from a firmware concern

| Concern | Select in explorer | Source to inspect alongside it |
| --- | --- | --- |
| Serial, flashing, USB audio | [J4 device/power](https://inside.toern.live/#J4) | `toern_sd_serial.ino`, `toern_settings_serial.ino`, `audioinit.h` |
| Launchpad host | [J33 host](https://inside.toern.live/#J33) | `apps/launchpad/toern_launchpad.cpp`, `platformio.ini`; CN3–CN7 host contacts in revJ README |
| Headphone / line / input | [J1](https://inside.toern.live/#J1), [J5](https://inside.toern.live/#J5), [J6](https://inside.toern.live/#J6), [U3 codec](https://inside.toern.live/#U3) | `applyStereoChannelRouting()`, `toern_sample.ino`, `audioinit.h` |
| Card / file jobs | [J8](https://inside.toern.live/#J8) | `toern_fileoperations.ino`, `src/toern_pattern_io.h`, `src/toern_kit_writer.h` |
| Clock / trigger | [J25 out](https://inside.toern.live/#J25), [J26 in](https://inside.toern.live/#J26), [J27 sidechain](https://inside.toern.live/#J27) | `toern_midi.ino`, [clock documentation](../subsystems/midi-clock) |
| External buttons | [J13 A/B/C](https://inside.toern.live/#J13), [J14 FN/D](https://inside.toern.live/#J14) | `toern_hardware.h`, [firmware pins](./firmware-pins); J13 has no GND |
| Primary I²C / encoders | [J2](https://inside.toern.live/#J2), [J18](https://inside.toern.live/#J18), [U3](https://inside.toern.live/#U3) | `toern_i2c.cpp`, `INT_PIN`, NeoSlider address/mask definitions |
| Matrix power/data | [J9](https://inside.toern.live/#J9), [U8](https://inside.toern.live/#U8) | `DATA_PIN=17`, matrix power enable pin 36 |
| Power / battery | [JP1](https://inside.toern.live/#JP1), [IC1](https://inside.toern.live/#IC1), [J16](https://inside.toern.live/#J16), [R15](https://inside.toern.live/#R15), [R19](https://inside.toern.live/#R19) | [Power](./power), `BATT_ADC_PIN`, divider calibration |
| Speaker | [J10](https://inside.toern.live/#J10), [U13](https://inside.toern.live/#U13) | SPKR policy and record-time feedback suppression |

A component fragment such as `#J26` selects that reference. Select a pad to follow connected peers. Drag to orbit and zoom to inspect geometry; use Parts/Details on narrow screens. Housing, Teensy, encoders, knobs, touch controls, jacks, speaker, matrix and battery layers provide assembly context. Showing a part does not prove it is populated on a particular unit.

## Reproduce the local view

From the repository root:

```bash
npm start --prefix tools/board-explorer
npm run check --prefix tools/board-explorer
```

The standalone server uses `http://127.0.0.1:3813/`. No dependency installation/build is required for its vendored Three.js runtime.

| Path | Role |
| --- | --- |
| `tools/board-explorer/app.js` | Viewer, catalog and fragment selection |
| `tools/board-explorer/assets/board-data.json` | Extracted component/pad/net snapshot with source identity |
| `tools/board-explorer/assets/revj.glb` | Derived board model |
| `tools/board-explorer/extract.py`, `prepare.py` | Regenerate metadata from KiCad sources |
| `tools/board-explorer/build-housing.py`, `housing-assembly.js` | Derived housing geometry and assembly |
| `tools/board-explorer/scripts/sync-website.py` | Sync shared assets/runtime to the website embed |
| `website/board-explorer/` | Marketing embed with different catalog/layout behavior |

When electrical source changes, refresh the catalog and GLB from the same revision. The extraction/model export workflow is in the [explorer README](https://github.com/Soundpauli/toern/blob/main/tools/board-explorer/README.md). Do not fix incorrect pad/net data by manually editing a rendered label.

```bash
python3 tools/board-explorer/scripts/sync-website.py
python3 tools/board-explorer/scripts/sync-website.py --check
```

These update local embed artifacts; they do not deploy the site. `inside.toern.live` uses the standalone entry point, not the stripped marketing iframe build.

## Limits and revision checks

The visualization is a derived snapshot, not a manufacturing master. Compare its source identity with the actual KiCad schematic/layout before wiring or fabrication. Refresh geometry and catalog together; a stale GLB can place correct labels on outdated geometry.

Visual kerf, acrylic finish, light diffusion, lead routing and module stack estimates explain the assembly; they are not laser/CNC dimensions or electrical measurements. Use the native Fusion/DXF files for cutting. RevH electrical tables do not establish revJ host contact geometry; revJ’s README documents nominal contact placement and historical production evidence.

RevJ contains mixed-generation manufacturing artifacts; inspect [fabrication ownership](./fabrication) before ordering. Physical host USB, long-cable I²C, battery calibration and thermal/audio operation need checks on assembled hardware. A scene render or DRC cannot substitute for them.
