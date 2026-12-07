# TŒRN Housing & Modular Panel Files

Laser-cutting DXFs, Fusion 360 source archive, previews, and export scripts for both the **desktop enclosure** and the **36 HP Eurorack modular front panel**.

All DXFs are **millimetres, 1:1, R2010** with two manufacturing layers:
- `SCHNITT` — through-cut contours and holes
- `GRAVUR` — engraving (labels, logo, direction icons)

---

## Source of Truth (Fusion 360)

| File | Description |
|---|---|
| `toern_final_v3_modular.f3d` | Fusion archive exported from **`toern_final_v3_v118` (v4)** with the desktop icons resized to 80% about their centers. Contains **both** the desktop sketches (`COMMON`, `16_16`, `32_16`) and the modular Eurorack sketches (`modular`, `modular_front`, `modular_clearances`) plus the 3D PCB/stack reference assembly. |

**Editing workflow:** Make changes in the single Fusion Cloud document (`toern_final_v3_v118`), save in Fusion (`Cmd+S`), then re-export `toern_final_v3_modular.f3d` and the DXFs here and commit. Do not edit directly from the checked-in `.f3d` without syncing back to that cloud document.

---

## Desktop Housing (Laser DXFs)

Exported from the `COMMON`, `16_16`, and `32_16` sketches in the Fusion file.

| File | Description |
|---|---|
| `COMMON.dxf` | Shared enclosure plates used by both matrix variants (sides, back, base, etc.). |
| `16_16.dxf` | Top/variant plates for the **16×16** LED matrix enclosure (top-left wall has combined `27.61 × 6.0 mm` cutout for revJ dual USB-C ports `J33` + `J4`). |
| `32_16.dxf` | Top/variant plates for the **32×16** LED matrix enclosure (top-left wall has combined `27.61 × 6.0 mm` cutout for revJ dual USB-C ports `J33` + `J4`). |

---

### SD-wall cable exits

Both desktop variants have three top-opening cable slits in the SD/Mic/Line-In wall. Viewed from outside, centres are **34.8, 38.8 and 42.8 mm** from the leftmost panel edge. Each slit is **1.7 mm wide**, ends **8 mm below the recessed top edge**, and has a **0.85 mm radius semicircular bottom**. Openings continue through any finger-joint tabs above that edge. The 1.7 mm drawing width provides clearance for a 1.5 mm cable; retain the shop’s kerf settings without baking a second correction into the DXF. Native update and validation: `exports/CableSlits/`.

## Modular Eurorack Panel — 36 HP

Two-sheet sandwich design (base panel + front clamping sheet holding the LED matrix), with Space Grotesk Bold editable `TEXT` labels (`PHONES`, `LINE-OUT`, `LINE-IN`, `MIDI A`, `CLCK`, `SC`), engraved arrow/bar IN/OUT icons, `5.5 × 3.4 mm` Eurorack rail mounting slots, Ø 11.5 mm audio jack holes, lowered `11 × 12 mm` slot (`y = 13 mm`) + Ø 11.5 mm M11×1.0 USB-C port hole (`y = 28 mm`) at `x = 136.5 mm`, M2.5 clamp mounting (Ø 2.8 mm front holes + 5 × 2.8 mm horizontal base slots), and 5 × Ø 2.2 mm M2 PCB mounting holes matching **revJ** (`MountingHole4` at `24.42, 66.68 mm`, flipped PCB orientation).

### Laser-ready DXFs & Send-to-Laser Bundle

| File | Description |
|---|---|
| `modular_laser_files.zip` | **Ready-to-send package for the laser shop.** Bundles `modular.dxf`, `modular_front.dxf`, `modular_2parts.dxf`, `SpaceGrotesk-Bold.ttf`, `FONT-LICENSE.txt`, `LASER_README.txt`, and a `reference/` subfolder (`modular_clearances.dxf`, `PCB_MOUNTING_HOLES.csv`, `validation.json`, `MIDI_TYPE_A_VERIFICATION.txt`). |
| `modular.dxf` | Base panel (`182.5 × 128.5 mm`) — cuts (`SCHNITT`) + engravings (`GRAVUR`). |
| `modular_front.dxf` | Front clamping sheet (`172 × 86 mm`) — cuts only (`SCHNITT`). |
| `modular_2parts.dxf` | Both `modular.dxf` and `modular_front.dxf` combined in one DXF as separate groups (`BASE_PANEL`, `FRONT_CLAMP`) with a 4 mm gap. |
| `modular_clearances.dxf` | **Reference only (do not laser-cut directly).** Same `SCHNITT`/`GRAVUR` geometry plus extra reference layers (`FREIHALTEN`, `BAUTEIL_REFERENZ`, `SCHRAUBENKOPF`) for nut, flange, and screw-head clearance checks. |

### Visual Previews

| File | Description |
|---|---|
| `modular.png` | 2D front layout preview of the modular panel and labels. |
| `modular_pcb.png` | Front Fusion viewport render showing the panel aligned with the revH PCB and clearance guides. |
| `modular_pcb_rear.png` | Rear 3D view of the flipped revH PCB mounted behind the panel on reference standoffs. |
| `modular_stack.png` | Side/stack illustration (base 2 mm, LED 8 mm, front clamp 2 mm, PCB behind). |

---

## `exports/` — Scripts, Nesting & Raw Intermediate Data

Everything under `exports/` is the reproducible pipeline used to generate and validate the top-level DXFs (not needed by a laser shop unless you're re-running exports or nesting a 750×500 mm sheet).

### Desktop export & nesting (`exports/`)
- `ToernPlateExport/` — Fusion 360 script that extracts `COMMON`, `16_16`, and `32_16` sketch geometry to JSON and raw DXFs.
- `v108_single_source/` — Raw DXFs (`*_v108_raw.dxf`) and `fusion_geometry.json` extracted from Fusion for the desktop plates.
- `IconScaleUpdate/` — Idempotent Fusion script resizing the nine desktop engraving icons to 80% about each icon's center in both `16_16` and `32_16`; exports the current Fusion archive and geometry. `icon-scale-validation.json` records dimensions and verifies unchanged cuts and text.
- `TopPanelRings/` — Maintains the smaller engraving ring around the 3 mm hole in `COMMON_1` (4.6 mm center diameter, 0.30 mm stroke), removing the former 6.6 mm ring; `top-ring-validation.json` records its center. The Fusion archive, desktop DXFs, production sheet, and board explorer share this geometry.
- `export_single_layers.py` — Converts current `exports/fusion_geometry.json` into the clean top-level `COMMON.dxf`, `16_16.dxf`, and `32_16.dxf` (`SCHNITT`/`GRAVUR`, duplicate lines removed). Pass `--source exports/v108_single_source` to reproduce the older snapshot.
- `nest_plate.py` — Packs 4 full desktop sets (`COMMON` + `32_16`, 32 parts, 4 mm clearance) onto a `750 × 500 mm` sheet.
- `TOERN_COMMON_32_16_750x500_4sets.{dxf,json,png}` — Nested 4-set production sheet (`750 × 500 mm`), placement metadata, and preview image.
- `fusion_geometry.json`, `source_geometry.png` — Current Fusion geometry and desktop sheet preview used by the DXF and board-explorer generators. `COMMON_v108_raw.dxf` and `32_16_v108_raw.dxf` remain historical snapshots.

### Modular panel scripts & audits (`exports/ModularPanel/`)
- `ModularPanel.py`, `prepare.py`, `panel_spec.json` — Fusion script and geometry specification that built the initial 36 HP modular sketches and 3D stack/PCB reference assembly.
- `LabelUpdate.py`, `export_label_update.py` — Fusion script + DXF exporter that updated labels to `MIDI A` / `CLCK` / `SC` and replaced `IN`/`OUT` text with engraved arrow/bar icons.
- `MountUpdate.py`, `export_mount_update.py` — Fusion script + DXF exporter for the M2.5 clamp & Ø 11.5 mm audio hole update.
- `export_usb_slot_update.py` + `../UsbSlotUpdate/` — DXF exporter and Fusion 360 script (`UsbSlotUpdate.py`) for the `5.5 × 3.4 mm` Eurorack rail slots, lowered `11 × 12 mm` slot at `(136.5, 13.0)`, and Ø 11.5 mm M11×1.0 USB-C hole at `(136.5, 28.0)`, regenerating `modular*.dxf` and `modular_laser_files.zip`.
- `current_label_audit.json`, `label_update_result.json`, `mount_update_result.json`, `result.json`, `validation.json` — Geometry audit dumps and automated validation checks for each step.
- `PCB_current.step`, `pcb_step_export.log`, `PCB_MOUNTING_HOLES.csv` — Regenerated revH PCB 3D STEP model and verified flipped M2 mounting hole coordinates.
- `LASER_README.txt`, `MIDI_TYPE_A_VERIFICATION.txt`, `SpaceGrotesk-Bold.ttf`, `SpaceGrotesk-Regular.ttf`, `FONT-LICENSE.txt` — Fonts and documentation bundled into `modular_laser_files.zip`.
