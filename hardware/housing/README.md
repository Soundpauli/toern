# TŒRN housing

The **32×16 desktop housing is the default**. Its current functional artwork uses menu, eye, REC, heart and fn, with touch-symbol circles and no encoder decoration. Touch 4's heart is at 9 o’clock; Touch 5's fn is at 3 o’clock. ON/OFF is below the switch, and a clock replaces the hourglass.

## Cutting files

| Layout | Complete cutting bundle | Individual DXFs |
|---|---|---|
| **32×16 — default** | [32×16 default ZIP](32_16/toern_32_16_default_laser.zip) | [32_16.dxf](32_16/32_16.dxf) + [COMMON.dxf](32_16/COMMON.dxf) |
| 16×16 | [16×16 default ZIP](32_16/16_16/toern_16_16_default_laser.zip) | [16_16.dxf](32_16/16_16/16_16.dxf) + [COMMON.dxf](32_16/16_16/COMMON.dxf) |
| 32×16 — maritime | [32×16 maritime ZIP](32_16/maritime/toern_32_16_maritime_laser.zip) | [32_16.dxf](32_16/maritime/32_16.dxf) + [COMMON.dxf](32_16/maritime/COMMON.dxf) |
| 16×16 — maritime | [16×16 maritime ZIP](32_16/16_16/maritime/toern_16_16_maritime_laser.zip) | [16_16.dxf](32_16/16_16/maritime/16_16.dxf) + [COMMON.dxf](32_16/16_16/maritime/COMMON.dxf) |
| 36 HP modular | [Modular ZIP](modular/modular_laser_files.zip) | [Combined sheets](modular/modular_2parts.dxf), or separate [base](modular/modular.dxf) + [front clamp](modular/modular_front.dxf) |

Each desktop folder contains its matching COMMON file, laser instructions, layout preview and validation report. One COMMON file plus one size-specific file makes a complete eight-part desktop enclosure. The copies of COMMON within an artwork variant are identical.

All manufacturing DXFs use **millimetres, 1:1, R2010**. `SCHNITT` is through-cut geometry; `GRAVUR` is engraving. Desktop lettering is vector geometry and needs no font installation. Keep the shop’s kerf compensation; no additional offset is baked into the DXF. Choose either individual files or a combined production nest for a job, rather than cutting both.

The desktop SD walls retain three cable slits at 34.8 / 38.8 / 42.8 mm from outside-view left, 1.7 mm wide and 8 mm deep below the recessed edge, with 0.85 mm radius bottoms.

## PJ392A mounting clearance

All current desktop cutting DXFs and ZIPs use **Ø8.5 mm** for the three-pole
PJ392A M8 panel sockets, matching the modular panel. The four-set production
sheet includes the same correction. Hole centres, other cutouts and engraving
are unchanged. Confirm fit with a coupon in the actual material.

The current default native F3D and its geometry snapshot also contain the
Ø8.5 mm bores in both desktop sizes. The historical maritime F3D retains the
older Ø6.3 mm holes; `exports/desktop_connector_clearance.py` upgrades those
legacy circles during DXF export, nesting and release validation. Use the
current cutting ZIPs or regenerate through the documented scripts.

## Material sheet for one 32×16 desktop

The ready-to-cut [single-set layout](32_16/production/TOERN_32_16_1set.dxf)
fits all eight parts on **345 × 244 mm** of **3 mm cast acrylic (PMMA)**,
with 4 mm between parts and 4 mm edge margins. Material source:
[Polyvantis PLEXIGLAS LED Black & White 9H04 SC](https://www.polyvantis-shop.com/de/produkte/plexiglas/plexiglas-led/pl9h04-sc-3-00.html).
The layout and preview are included in the standard 32×16 ZIP; use that complete
layout or the two original sheets, not both. The size calculation applies only
to the 32×16 desktop. Packing uses rectangular envelopes with 90° rotations;
[parameters and validation](32_16/production/TOERN_32_16_1set.json) record the result.

## Native Fusion source

- [toern_default.f3d](32_16/toern_default.f3d) is the current local source archive. It contains COMMON, both desktop sizes, the modular sketches and reference assembly.
- [toern_maritime.f3d](32_16/maritime/toern_maritime.f3d) preserves the previous maritime artwork for both desktop sizes.
- The working cloud document is `toern_final_v3_v118`. Save changes there, then export the complete current document to `32_16/toern_default.f3d`.

## Folder structure

```text
housing/
  32_16/                 default desktop DXFs, cutting ZIP, preview and local F3D
    16_16/               optional 16×16 DXFs and cutting ZIP
      maritime/          16×16 maritime files
    maritime/            32×16 maritime files, maritime F3D and source snapshot
    production/          verified 750×500 mm four-set 32×16 cutting sheet
  modular/               Eurorack cutting files, fonts, notes and previews
  exports/               source geometry, regeneration scripts and audit reports
  aluminium/             existing aluminium enclosure work
```

The modular clearance-guide DXF is reference material; it is not a cutting master. The modular ZIP separates those reference files and includes the required font and laser notes.

## Regeneration

Run with the repository’s CAD Python environment (`exports/requirements.txt` lists its packages):

```sh
python hardware/housing/exports/AlternativeArtwork/verify.py
python hardware/housing/exports/export_single_layers.py
python hardware/housing/exports/export_single_layers.py --variant maritime
python -c "import runpy; n=runpy.run_path('hardware/housing/exports/nest_plate.py'); n['generate'](n['prepare']())"
python hardware/housing/exports/prepare_release.py
```

The current artwork workflow remains under `exports/AlternativeArtwork/`; it now produces the default layout. Historical `HoleOutlines` scripts describe the maritime artwork. `exports/release-validation.json` records checks of all desktop profiles, modular files, cutting bundles and native archives.
