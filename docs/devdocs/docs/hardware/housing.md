---
sidebar_position: 6
title: Housing and laser files
description: Current desktop and modular source files, manufacturing layers and derived assembly views.
---

# Housing and laser files

Current sources live in [`hardware/housing/`](https://github.com/Soundpauli/toern/tree/main/hardware/housing). The detailed export and validation workflow is maintained in its [README](https://github.com/Soundpauli/toern/blob/main/hardware/housing/README.md).

Lead with the **32×16 desktop** panel. The optional `16_16` files live inside the default `32_16` folder. Each size has a matching COMMON file and a maritime subfolder. The separate **36 HP modular** panel has its own files and stack; do not apply desktop material/assembly assumptions to it.

## Current file inventory

| File | Purpose |
| --- | --- |
| [`toern_default.f3d`](https://github.com/Soundpauli/toern/blob/main/hardware/housing/32_16/toern_default.f3d) | Current native archive containing desktop and modular sketches/reference assembly |
| [`COMMON.dxf`](https://github.com/Soundpauli/toern/blob/main/hardware/housing/32_16/COMMON.dxf) | Shared desktop plates |
| [`32_16.dxf`](https://github.com/Soundpauli/toern/blob/main/hardware/housing/32_16/32_16.dxf) | Current wide-panel variant plates |
| [`16_16.dxf`](https://github.com/Soundpauli/toern/blob/main/hardware/housing/32_16/16_16/16_16.dxf) | Optional narrow-panel variant plates |
| [`modular.dxf`](https://github.com/Soundpauli/toern/blob/main/hardware/housing/modular/modular.dxf), [`modular_front.dxf`](https://github.com/Soundpauli/toern/blob/main/hardware/housing/modular/modular_front.dxf) | Modular base and front clamp |
| [`modular_2parts.dxf`](https://github.com/Soundpauli/toern/blob/main/hardware/housing/modular/modular_2parts.dxf) | Combined modular parts |
| [`modular_laser_files.zip`](https://github.com/Soundpauli/toern/blob/main/hardware/housing/modular/modular_laser_files.zip) | Modular send-to-laser bundle with its own instructions/fonts/reference data |
| [`modular_clearances.dxf`](https://github.com/Soundpauli/toern/blob/main/hardware/housing/modular/modular_clearances.dxf) | Reference clearances; not a direct cutting master |
| `exports/` | Export scripts, raw geometry, nesting and validation artifacts |

For one desktop enclosure, use COMMON once plus the matching variant. The current source README identifies `toern_final_v3_v118` as the Fusion cloud document; edits must be synchronized back to that document and re-exported consistently. Do not mix an old native archive with newly edited DXFs. Historical filenames `Fusion360_project.zip`, `toern_final_v3_v75.f3d` and `TestStueck.dxf` are not present in the current folder and are not current download instructions.

## Manufacturing operations

The current housing README specifies millimetres, 1:1, R2010 and layers **SCHNITT** (cut) / **GRAVUR** (engrave). Verify the actual chosen file’s layers before assigning laser operations; do not assume the former CUT/ENGRAVE names. Engraving is not a through-cut, and an operation label does not configure the laser automatically.

Desktop material guidance is **3 mm PLEXIGLAS LED Black & White 9H04 SC**, with **0.125 mm outward exterior-contour compensation** in the housing workflow. Keep hole/slot and engraving compensation distinct; make a fit coupon with the actual sheet/machine before a production nest. The old named test DXF is not supplied in the current tree. Consult the current export README and validation artifacts rather than reproducing an obsolete fixed panel dimension from this page.

## Mechanical context in the explorer

The [board explorer](./board-explorer) shows the assembled wide housing around the revJ carrier, matrix, encoders, speaker and battery. Use it to explain access and assembly, and follow [J4](https://inside.toern.live/#J4) versus [J33](https://inside.toern.live/#J33) when identifying the two USB ports.

The viewer’s acrylic finish, light diffusion, visual kerf and estimated module stack are presentation details. Native Fusion/DXF geometry and its validation files remain the mechanical masters. The model does not certify panel fit, nut clearance or manufacturing tolerances on a physical assembly.
