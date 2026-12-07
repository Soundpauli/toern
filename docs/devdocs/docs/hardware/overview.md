---
sidebar_position: 1
title: Overview (revJ)
description: Current revJ, USB host additions, explorer and explicitly retained revH reference.
---

# Hardware overview — revJ

The current design is [`hardware/PCB/toern_revJ/`](https://github.com/Soundpauli/toern/tree/main/hardware/PCB/toern_revJ). Open `toern_revJ.kicad_pro`; its schematic/layout and `toern_revJ.pdf` are the current electrical source. Rev H remains in its own directory as a historical design.

RevJ adds the **J33 USB-C host receptacle** and **CN3–CN7 host pogo contacts**, while J4 remains the USB device/power port. J33 uses the Teensy host power output and USBHost_t36 firmware; it has separate CC pull-ups, with no additional carrier VBUS switch or CC controller. See [connectors](./connectors) and the [interactive board explorer](./board-explorer).

<iframe src="https://inside.toern.live/#J33" title="Interactive revJ board and USB host connector" loading="lazy" style={{width: '100%', height: '560px', border: 0}} />

[Open the full explorer](https://inside.toern.live/#J33). Select components to inspect pads, nets and connected peers. The visualization is a derived board snapshot; check the current KiCad source before manufacturing.

**Manufacturing:** revJ includes copied revH BOM/CPL/review files alongside revJ Gerbers. Do not treat them as a validated production set. Regenerate/review a matching BOM, CPL and Gerbers together. The existing `tools/pcb/export_jlcpcb.py` still targets revH. See [fabrication](./fabrication).

## Retained rev H reference

The following inventory and block diagram describe the revH carrier. They explain the design lineage; they do not include revJ’s added host connector. Historical build instructions live in [docs/BUILD.md](https://github.com/Soundpauli/toern/blob/main/docs/BUILD.md).

## What rev H is

A custom carrier that mounts a **Teensy 4.1** and an **SGTL5000** codec, and brings the panel I/O out on **JST** headers. Jacks, sockets, and the power switch are through-hole; the shopping list is in [BUILD.md](https://github.com/Soundpauli/toern/blob/main/docs/BUILD.md).

| Area | On-board parts (high level) |
|------|-----------------------------|
| MCU | Teensy 4.1 (`U6`) |
| Audio codec | SGTL5000 (`U3`) |
| Power | USB-C (`J4`), BQ24075 charger (`IC1`), EG2219 switch (`S1`), SPX3819 LDOs, TPS22918 load switch |
| Storage | microSD (`J8`) |
| User I/O | 6.35 mm jacks, 3.5 mm MIDI TRS, mic, encoder / expansion JST headers |
| Speaker amp | PAM8403 (`U13`) optional speaker path |

Board stackup: **4-layer**, **1.6 mm** (`F.Cu` / `In1.Cu` / `In2.Cu` / `B.Cu`).

## Files in `hardware/PCB/backups/toern_revH/`

| Path | Role |
|------|------|
| [`toern_revH.kicad_pro`](https://github.com/Soundpauli/toern/blob/main/hardware/PCB/backups/toern_revH/toern_revH.kicad_pro) / `.kicad_sch` / `.kicad_pcb` | KiCad project (schematic + layout) |
| [`schematic.pdf`](https://github.com/Soundpauli/toern/blob/main/hardware/PCB/backups/toern_revH/schematic.pdf) | Plot of the schematic |
| [`Gerber/`](https://github.com/Soundpauli/toern/tree/main/hardware/PCB/backups/toern_revH/Gerber) | Gerber + drill export |
| [`jlcpcb/`](https://github.com/Soundpauli/toern/tree/main/hardware/PCB/backups/toern_revH/jlcpcb) | JLCPCB-oriented gerbers, BOM, CPL |
| [`teensy/teensy.kicad_sym`](https://github.com/Soundpauli/toern/blob/main/hardware/PCB/backups/toern_revH/teensy/teensy.kicad_sym) | Teensy 4.1 symbol, vendored so the schematic opens off this repo |
| `LIB_*`, `TPS22918DBVR/`, `SJ1-3533/` | Local footprints / symbols for key parts. The `LIB_*` trees also contain unused EasyEDA / Eagle / Altium exports |
| `toern_revH-backups/` | KiCad autosave archives |

## Block diagram

```mermaid
flowchart TB
  USB[USB-C J4] --> CHG[BQ24075 IC1]
  BAT[LiPo J16] --> CHG
  CHG --> SW[Power switch S1]
  SW --> LDO[SPX3819 3V3 / 1V8]
  SW --> FIVE[+5V rail]
  LDO --> MCU[Teensy 4.1 U6]
  LDO --> CODEC[SGTL5000 U3]
  FIVE --> ENC[Encoder sockets]
  FIVE --> AMP[PAM8403 U13]
  MCU --> CODEC
  MCU --> SD[microSD J8]
  MCU --> LED[Matrix / strip headers]
  CODEC --> HP[Headphone / line jacks]
  CODEC --> MIC[Mic MK1 / mic jack]
```

## License

Hardware design files are **[CC BY-NC 4.0](https://creativecommons.org/licenses/by-nc/4.0/)**. Personal / non-commercial use and modification are allowed. **Only Jan-Peter Kuntoff may sell TŒRN PCBs or hardware** (including boards without a Teensy). Teensy 4.1 is PJRC’s and is not licensed here. See the root README.

## Next

- [Connectors & pinouts](./connectors) — jacks and JST headers as laid out
- [Power](./power) — USB, battery, rails, load switch
- [Firmware pin map](./firmware-pins) — how `toern.ino` matches the board
- [Fabrication](./fabrication) — ordering from Gerbers / JLCPCB exports
- [Housing — laser cutting](./housing) — version DXFs, the Fusion project, 3 mm PLEXIGLAS, and kerf compensation
