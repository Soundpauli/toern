---
sidebar_position: 2
title: Memory
description: RAM1 vs DMAMEM vs EXTMEM placement on Teensy 4.1.
---

# Memory

Teensy 4.1 memory is easy to exhaust in **RAM1 (DTCM)** even when PSRAM is free. The firmware deliberately parks large structures in slower memories.

## Regions (practical view)

| Region | Keyword | Use for |
|--------|---------|---------|
| RAM1 / DTCM | (default) | Hot DSP state, mixers, envelopes and reverb tanks; instruction-bank allocation reduces available data/stack space |
| RAM2 | `DMAMEM` | DMA-friendly buffers, some audio/FX state |
| PSRAM | `EXTMEM` | Copy/original 512-note banks, `Device SMP`, sample PCM and delay storage |

## Patterns already used

- `DMAMEM NoteBank noteBanks[9]` — eight resident 512-note banks plus staging; `note` views the active bank
- `EXTMEM Device SMP` — project/session bag
- Internal DTCM for hot oscillators/ladder state, small mixers, routing and sampler controllers in `audioinit.h` / `toern.ino`
- `DMAMEM` for some float tables (`detune`, `channelOctave`, …)
- Seven Treeverb tank allocations in RAM1; the MCP balanced profile has six combs and four diffusers per instance

Historical balanced/MCP measurements (before the current Launchpad default): the build left **43,360 bytes** of RAM1 free for locals with
MCP included, or **44,448 bytes** with MCP excluded. RAM2 free for heap is
**325,664 / 327,200 bytes** respectively. These are linked build figures, not
runtime stack high-water measurements. The preceding light reverb left about
91.9 KB of RAM1 free; full 8/4 diffusion would leave only a few KB in this layout.
See [reverb profiles and validation](../audio/effects#treeverb). Runtime MCP session
gating skips work but retains its compiled state/frame buffer; only the disabled
build removes those allocations.

## Anti-patterns

- Large `static` locals inside functions → still land in RAM1
- Growing `String` members in big tables → heap + RAM pressure (slider names were moved to PROGMEM index tables for this reason)
- Duplicating a full dense note grid “temporarily” on the stack/DTCM

## When you add features

Ask: does this buffer need single-cycle DTCM access every sample? If not, prefer `EXTMEM`/`DMAMEM`. If you have `_internal-docs/RAM1_OPTIMIZATIONS.md` locally, it lists concrete reclaim wins already applied.

## Current allocation/profile baseline

Canonical `teensy41` enables Launchpad host, excludes MCP and selects light Treeverb. `teensy41-mcp` reverses those I/O switches and uses balanced Treeverb. Do not extrapolate old “MCP excluded” headroom to a build that also adds USBHost_t36.

`DMAMEM NoteBank noteBanks[9]` holds eight resident A–H banks and one staging bank. Each bank stores at most 512 set notes. `note` views the active bank. `tmp`, `original`, and `pageTmp` are the same 512-note banks in EXTMEM. PCM, delay storage and `SMP` have their own EXTMEM placement. Recheck `teensy_size` after layout changes; compile-time profile and linked code alter RAM1 instruction-bank allocation as well as static data.

## CPU+MEM dashboard

ETC → CPU+MEM → RAM1 displays live free headroom in KB (1,024-byte units,
rounded down). Instruction banks (including bank padding), DTCM static data and
the stack in use while rendering the readout all reduce that headroom. Linker symbols
`_ebss` and `_estack` define the data end and DTCM stack limit; the current frame
address samples the stack. Free space is the remaining gap between data and stack,
which is the available RAM1 headroom. Exhausted stack space reports zero free KB.
This is a current stack sample, not a stack high-water measurement. RAM2 heap and
external PSRAM allocations are separate and do not enter this value.
