---
sidebar_position: 1
title: Build setup
description: How to build and flash the Teensy firmware.
---

# Build setup

Ordering the board, the off-board parts, and first power-up are in the repo-root [BUILD.md](https://github.com/Soundpauli/toern/blob/main/docs/BUILD.md). This page is only the firmware compile.

## Requirements

- [Arduino IDE](https://www.arduino.cc/) or [`arduino-cli`](https://arduino.github.io/arduino-cli/) with **Teensyduino** support
- Teensy 4.1 board support
- Libraries referenced from `toern.ino` / README, including:
  - Teensy Audio
  - FastLED + WS2812Serial
  - MIDI
  - i2cEncoderLibV2
  - FastTouch
  - TeensyPolyphony
  - Mapf

Custom audio sources in `platformio/src/` compile with the sketch — no extra package step.

## PlatformIO

The repository includes a pinned PlatformIO environment for Teensy 4.1:

```bash
cd platformio
pio run                         # build .pio/build/teensy41/firmware.hex
pio run --target upload         # build and open the Teensy upload flow
pio device monitor              # 115200 baud USB serial monitor
pio run --target compiledb      # generate compile_commands.json for IDE/AI tooling
```

The canonical environment runs the Teensy at **816 MHz**, uses **smallest-code**
optimization (`TEENSY_OPT_SMALLEST_CODE`), and enables **MIDI + Audio + Serial**
(`USB_MIDI_AUDIO_SERIAL`). USB audio carries the two output channels to a host.
Serial is retained for the SD tool and diagnostics. Musical MIDI handlers currently
use Serial8/TRS; exposing a USB MIDI interface does not implement USB note or clock handling. Its pre-build
script applies the project's sampler, amplitude-ramping, and resampler changes
to the pinned upstream audio libraries, so no manually edited Arduino libraries
are needed.

### Current build profiles

Run from the repository root with `-d platformio`, or change into `platformio/` first:

```bash
pio run -d platformio -e teensy41          # Launchpad host, MCP off, light Treeverb
pio run -d platformio -e teensy41-mcp      # MCP on, Launchpad host off, balanced Treeverb
pio run -d platformio -e teensy41-modulr   # default host profile plus external buttons/NeoSliders
pio run -d platformio -e teensy41-no-mcp   # alias of the default profile
```

`TOERN_LAUNCHPAD_HOST=1` enables the USBHost_t36 Launchpad path. Its ITCM cost prevents combining it with MCP in the current profile budget. `TOERN_REMOTE_CONTROL=1` enables the session-gated remote server; the ordinary SD serial server does not depend on MCP. Both profiles expose USB MIDI/Audio/Serial, but musical input/output support must be checked in the actual handlers rather than inferred from the USB descriptor.

`TOERN_TREEVERB_QUALITY=0` is canonical (four combs/two diffusers); the MCP profile uses quality 1 (six/four), and quality 2 is the full eight/four reference. Memory figures depend on the complete profile and current source. Use `pio run` size output rather than old MCP-only measurements as today’s headroom. See [effects](../audio/effects#treeverb).

`TOERN_EXT_TOUCH=0` is the capacitive default. `teensy41-modulr` adds `TOERN_EXT_TOUCH=1`, enabling A–D and four NeoSlider positions with approximately 25 kHz primary I²C. For the cable test, `TOERN_NEOSLIDERS=1` keeps all faders functional; `TOERN_NEOSLIDER_LEDS=0` disables LED feedback only. The firmware clears the LEDs once at startup and skips later LED transfers; `neoSliderDisabledMask` remains zero. Encoder address order does not change.

## Open the sketch

Open `platformio/toern.ino` from the repo root (the folder containing all `toern_*.ino` files). Arduino treats that folder as one sketch.

## USB type

Match `platformio.ini`: **MIDI + Audio + Serial**. The SD server needs Serial; `AudioOutputUSB` needs Audio. Use the TRS ports for musical MIDI. No USB audio input is connected to the sampler.

## Docs site (this site)

Sources live in repo-root **`docs/devdocs/`** (same pattern as `docs/handbook/`). Publish details: [This docs site](./docs-site).

```bash
cd docs/devdocs
npm install
npm start
```

Node **≥ 20** required (see `package.json` engines).

To produce the static files for [docs.toern.live](https://docs.toern.live/):

```bash
cd docs/devdocs
npm run build
# rsync build/ → root@tyng.app:/var/www/docs.toern.live/
```

## Operator handbook

End-user docs are static HTML under `docs/handbook/`, served at [handbook.toern.live](https://handbook.toern.live/) — not part of the marketing site or docs.toern.live.

## External-panel isolation without USB host

`pio run -d platformio -e teensy41-modulr-no-usbhost` keeps external touch,
functional faders with NeoPixel feedback disabled, 25 kHz I²C and the same light
Treeverb/816 MHz settings as `teensy41-modulr`. It removes
`TOERN_LAUNCHPAD_HOST=1` and `USBHOST_PRINT_DEBUG`, then sets
`TOERN_LAUNCHPAD_HOST=0`. MCP remains disabled. This isolates Launchpad host
interrupts, enumeration, DMA and debug traffic without changing the audio profile.
USB device audio/MIDI/Serial remains available to a connected computer. This is a
diagnostic profile; the standard firmware-download profiles are unchanged.

## Current default app selection (v3.10)

`pio run -d platformio -e teensy41` builds AGENT, KITTY, NOVATION and REMOTE.
AUTOGEN (`TOERN_APP_AUTO`), MP3-PLAY (`TOERN_APP_BACK`), PAINT (`TOERN_APP_IMG`),
PONG (`TOERN_APP_PONG`), SONG (`TOERN_APP_SONG`) and DEMO-BTN
(`TOERN_APP_4DEMO`) default to `0`, but their standalone profiles remain available.
The [APPS guide](../apps/overview) lists all flags and services. REMOTE needs the
standard USB MIDI/Audio/Serial preset; MAIN needs shared host support, while
CONTROLLER also works in a host-disabled build. Do not confuse `TOERN_APP_REMOTE`
with the separate computer/MCP `TOERN_REMOTE_CONTROL` flag.
