---
slug: /
sidebar_position: 1
title: Introduction
description: Developer docs for how TŒRN firmware is structured — not the device handbook.
---

# TŒRN code docs

These pages explain **how the firmware is organized** and how the major pieces cooperate: sequencer data, UI modes, the Teensy Audio graph, MIDI/clock, and SD I/O — plus **hardware design docs** for the current PCB (`toern_revJ`; rev H retained as historical design) and **host-side tools** (sample converter, simulator, SD tool, …).

If you want to *use* the device (first beat, controls, sequencing), open the **[operator handbook](https://handbook.toern.live/)** instead.

## Source baseline

Updated **8 December 2026** against local firmware **v3.05**. The published flasher presets use `teensy41-no-usbhost` / `teensy41-modulr-no-usbhost` (Launchpad USB host off, MCP off, light Treeverb). The canonical `teensy41` profile still enables Launchpad USB host. Use `teensy41-mcp` for remote control with balanced Treeverb. The main panel is **32×16** (32 steps/page, eight pages); 16×16 is a retained legacy configuration, not the primary development example. [Build profiles](./contributing/build-setup) and [board explorer](./hardware/board-explorer) distinguish firmware configuration from fitted hardware.

## What you are looking at

TŒRN runs on a **Teensy 4.1** as an Arduino multi-file sketch:

| Layer | Role |
|-------|------|
| `toern.ino` | Globals, mode state, setup/loop, playback timers, most interaction glue |
| `toern_*.ino` | Focused subsystems (UI draw, menu, MIDI, samples, …) compiled into one sketch |
| `*.h` | Shared tables (notes, colors, fonts) and the audio object graph (`audioinit.h`) |
| `platformio/src/` | Custom audio, limiter, WSOLA, storage, generation and I/O helpers |

Arduino concatenates all `.ino` files in the sketch folder; headers and `platformio/src/` are normal includes/compile units.

## Start here

Building your own app? Start with **[APPS: capabilities and available APIs](./apps/overview)**, then follow the working example and API reference.

1. [Architecture overview](./architecture/overview) — mental model of the whole system
2. [File map](./architecture/file-map) — which file owns which concern
3. [Main loop](./architecture/main-loop) — ISR vs loop work (timing-critical path)
4. [Modes](./core/modes) — how encoders and screens switch behavior
5. [Hardware overview (revJ)](./hardware/overview) — KiCad board, connectors, power
6. [Tools overview](./tools/overview) — sample converter, simulator, SD tool, firmware loader, …

## Explicit non-goals

- Device operation / music-making tutorials → handbook
- How to play a TŒRN → handbook
- Marketing / shop chrome → `website/` (local/deploy-only; this Docusaurus app is repo-root `docs/devdocs/`)

## Where this site lives

Source: **`docs/devdocs/`** in the repo. Published at **[docs.toern.live](https://docs.toern.live/)**.
How to edit and preview: [This docs site](./contributing/docs-site).
