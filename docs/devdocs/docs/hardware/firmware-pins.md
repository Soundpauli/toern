---
sidebar_position: 4
title: Firmware pin map
description: How toern.ino pin defines line up with toern_revH nets.
---

# Firmware ↔ rev H pin map

Defines live in [`toern.ino`](https://github.com/Soundpauli/toern/blob/main/platformio/toern.ino). Net names below match the rev H netlist (`hardware/PCB/backups/toern_revH/toern_revH.net`). The [schematic PDF](https://github.com/Soundpauli/toern/blob/main/hardware/PCB/backups/toern_revH/schematic.pdf) wins if a silk label disagrees.

Hardware selection lives in `toern_hardware.h`: `exttouch=false` selects the
capacitive panel; `exttouch=true` selects grounded buttons A–D and approximately
25 kHz primary I²C. The standard panel uses 100 kHz. For the long-cable test, `TOERN_NEOSLIDERS=1` keeps all four faders functional.
`TOERN_NEOSLIDER_LEDS=0` clears their LEDs once at startup and suppresses all runtime
LED transfers. ADC/volume/mute processing stays active.

## Core defines

| Firmware | Teensy pin | Board use |
|----------|------------|-----------|
| `DATA_PIN` | **17** | WS2812 data. Series **R20** (220 Ω) then **J9 pin 1** |
| `INT_PIN` | **27** | Shared encoder interrupt (pad 5 on encoder sockets) |
| `INT_SD` | **10** | microSD chip-select |
| `SWITCH_1` | **2** | Touch / TTP223 — single mode |
| `SWITCH_2` | **3** | Touch — menu |
| `SWITCH_3` | **4** | Touch — record |
| `SWITCH_4` | **6** | Touch 4: audition |
| `SWITCH_5` | **39** | Touch 5: FN |
| `BATT_ADC_PIN` | **A16** (40) | VBAT divider |


MIDI on **Serial8** uses pins **34/35** (`RX8`/`TX8`) with enlarged buffers — TRS jacks go through the opto / buffer stage (`TLP2361` `U4`, Schmitt `74LVC2G14` `U5`).

## Buses (by convention)

| Bus | Pins | Devices |
|-----|------|---------|
| I²C0 | 18 / 19 | Encoders + SGTL5000 control |
| SPI (SD) | 10–13 | microSD `J8` |
| I²S (codec) | (Audio library defaults on Teensy 4 + SGTL wiring) | `U3` data/clocks — see schematic |
| USB | D+/D− pads on `U6` | USB-C `J4` via pogo pins **CN1** (D−) and **CN2** (D+) |

## When changing pins

1. Update the PCB net / jumper **and** the `#define`s.
2. Re-check encoder INT (must be common open-drain style as wired).
3. Re-check SD CS vs any other SPI CS uses.
4. Battery divider in firmware must match the assembled resistors. On rev H that is **R15** 1 MΩ (VBAT → A16) and **R19** 1.5 MΩ (A16 → GND).

## Performance input mapping

Capacitive `exttouch=false` exposes all five pads: T1 SINGLE/exit, T2 menu, T3 REC, T4 audition, T5 FN. Playback-only fill is **T4+T5**. External `exttouch=true` exposes A–D plus four NeoSlider positions (voices 1–4): A/B/C on **J13** (same Teensy pins as T1/T2/T3), D on **J14-1** (T5/FN); fill remains **C+D**. Index 3 (T4 audition) has no external button. TOUCHY uses the pad identities: external D plays pad 5. See [mode arbitration](../core/modes#performance-fill-arbitration).

## Current profile and revision checks

The source defaults `TOERN_EXT_TOUCH=0`; `teensy41-modulr` sets it to 1. Encoder addresses remain **0x01, 0x41, 0x20, 0x61**. `neoSliderDisabledMask` remains zero, but all four positions remain enabled. The independent `TOERN_NEOSLIDER_LEDS=0` test flag disables their LED feedback only.

For revJ connector placement and pad/net inspection, use [J13](https://inside.toern.live/#J13), [J14](https://inside.toern.live/#J14), [J9 matrix](https://inside.toern.live/#J9) and the [explorer guide](./board-explorer). The inherited revH tables above do not document revJ USB host wiring; [J33](https://inside.toern.live/#J33) and CN3–CN7 are separate from device USB J4/CN1/CN2.

## I²C fault recovery

The primary Wire wrappers quarantine a fast NACK per address for 250 ms, so one
absent device cannot starve the encoder chain. Timed-out/stuck bus transactions
schedule a foreground-only recovery after cooldown: release SDA/SCL, pulse SCL
at most nine times, attempt STOP, and reinitialize the controller and cable timing.
The GPIO clear has a 1.5 ms budget; a held-low bus retries at most once per 250 ms.
Recovery does not reset encoders or the codec and does not run during capture.
Rejected/short reads cannot become knob changes. `I2CSTAT` over USB Serial reports
panel/fader flags, nominal bus rate, errors, skipped transactions, maximum transfer
time, recoveries, detected-fader mask and controller bus-status flags. Firmware recovery cannot guarantee
signal integrity on a particular 2 m cable; test actual turning/pressing under load.
