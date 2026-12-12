---
sidebar_position: 5
title: Firmware loader
description: Browser Teensy flasher (WebHID) at firmware.toern.live. GPL-3.0.
---

# Firmware loader

**Live:** [https://firmware.toern.live/](https://firmware.toern.live/)
**Source:** [`tools/firmware/`](https://github.com/Soundpauli/toern/tree/main/tools/firmware)

Based on **Teensy Loader Javascript** (WebHID flash + optional serial). The
wizard selects a pinned source, hardware and compile-time features, then obtains
an exact matching HEX from the queued build service. It supports Chrome/Edge on
desktop. The **RAM test · 16 MB** diagnostic remains on `ram-test.html`.

## Firmware selection

1. Choose **Default v3.05** from commit `782d781` or **Beta v3.10** from the
   current `codex/framework-standalone-apps` source snapshot.
2. Choose **Normal** (capacitive pads) or **Modular / MODULR** (external buttons
   and optional NeoSliders).
3. For beta, select any subset of AGENT, KITTY, NOVATION, REMOTE, AUTOGEN,
   MP3-PLAY, PAINT, PONG, SONG and DEMO-BTN. FIRE is archived. Default retains its
   original integrated functions. Beta defaults to AGENT, KITTY, NOVATION, REMOTE.
4. Select USB-HOST, MCP, reverb quality, audio blocks and Modular slider options.
   NOVATION needs USB-HOST. REMOTE without USB-HOST supports CONTROLLER only.
5. Review the source digest and flags, then press **Build this firmware**.
   Cached combinations load immediately; new combinations compile on the server.
   The browser resumes the selected job after refresh in the same session.
6. Download the exact HEX or press **Upload Firmware**. SHA-256 verification
   must pass before flashing becomes available. A failed compilation displays
   the compiler output; reduce apps, reverb quality or audio blocks if RAM1 is
   exceeded.

The default and beta builds are separate snapshots: the default never silently
tracks later changes. All builds use Teensy 4.1, 816 MHz, USB MIDI/Audio/Serial
and smallest-code optimization. Apps and feature flags are compiled into the
selected image; the server does not flash devices.

A running sketch can reboot into the bootloader by opening its serial port at
134 baud. The physical programming button and **Choose Teensy bootloader** are
available for factory firmware or a sketch without a working serial port. A
steady red bootloader LED is normal.

## Code / licensing

`Teensy-Loader.js` is from [coelacant1/Teensy-Loader-Javascript](https://github.com/coelacant1/Teensy-Loader-Javascript) and is **GPL-3.0**. That license covers `tools/firmware/`. Other software in this repository is MIT; the hardware design has the separate license described in [Hardware overview](../hardware/overview). See `tools/firmware/LICENSE`.

## Builder and deployment

`firmware-wizard.js` handles the selection dialog and build status. `main.js`
loads and verifies the returned HEX before passing it to the existing flasher.
The server in `builder/server.py` accepts allowlisted JSON choices only and
runs one PlatformIO job at a time as an unprivileged user. Source archives,
compiler caches and finished images stay separate from the static site.

`builder/snapshot.py` exports the pinned default and current beta source;
`public/firmware-releases.json` records their immutable source digests.
`sync-firmware-version.mjs` verifies the pinned release metadata before building
the website. Historical bundled HEX files remain archives, outside the active
selection flow.

The same-origin API exposes `/api/firmware/catalog`, `/api/firmware/jobs`,
`/api/firmware/jobs/<id>` and `/api/firmware/jobs/<id>/firmware.hex`. Each cache key
includes the exact source digest and normalized choices. Builds have a 20-minute
deadline, a bounded queue and per-IP limits; cached builds remain accessible.

See `tools/firmware/builder/README.md` for source export, systemd/Apache setup,
queue maintenance and deployment commands. Run:

```bash
python3 -m unittest discover -s tools/firmware/builder -p 'test_*.py'
npm test --prefix tools/firmware
npm run build --prefix tools/firmware
```

Upload `dist/assets/` before `dist/index.html` / `dist/ram-test.html` to
`root@tyng.app:/var/www/firmware.tyng.app/` (also serves firmware.toern.live).
Keep older hashed assets for already-open pages. The static wizard needs its
same-origin builder API; a standalone file server alone cannot compile firmware.
