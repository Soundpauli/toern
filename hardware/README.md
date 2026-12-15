# TŒRN hardware — current user files

For the standard **32×16 desktop**, start with
[housing/32_16/toern_32_16_default_laser.zip](housing/32_16/toern_32_16_default_laser.zip).
It contains a complete single-sheet layout for **345 × 244 × 3 mm** cast acrylic,
plus the individual `32_16.dxf` and `COMMON.dxf` sheets, instructions and validation.
Use either `production/TOERN_32_16_1set.dxf` or the two individual DXFs; do not
cut both alternatives. The single-sheet layout includes all eight parts,
with 4 mm spacing and 4 mm margins.

Material: [PLEXIGLAS LED Black & White 9H04 SC, 3 mm, matte cast PMMA](https://www.polyvantis-shop.com/de/produkte/plexiglas/plexiglas-led/pl9h04-sc-3-00.html).
Sheet area for one standard 32×16 housing: **0.08418 m²**. The optimization uses
rectangular part envelopes and 90° rotations; it does not interlock the contours.
See the [layout preview](housing/32_16/production/TOERN_32_16_1set.png) and
[packing parameters](housing/32_16/production/TOERN_32_16_1set.json).

| Build | Ready-to-use cutting package |
|---|---|
| 32×16 desktop — standard | [Default laser ZIP](housing/32_16/toern_32_16_default_laser.zip) |
| 16×16 desktop | [Default laser ZIP](housing/32_16/16_16/toern_16_16_default_laser.zip) |
| 32×16 desktop — maritime artwork | [Maritime laser ZIP](housing/32_16/maritime/toern_32_16_maritime_laser.zip) |
| 16×16 desktop — maritime artwork | [Maritime laser ZIP](housing/32_16/16_16/maritime/toern_16_16_maritime_laser.zip) |
| 36 HP modular | [Modular laser ZIP](housing/modular/modular_laser_files.zip) |
| Four standard desktop enclosures on one 750×500 mm sheet | [Production DXF](housing/32_16/production/TOERN_COMMON_32_16_750x500_4sets.dxf) |

Use either the individual sheets or the combined production layout for a job.
Files use millimetres at 1:1: `SCHNITT` is through-cut, `GRAVUR` is engraving.
Desktop PJ392A three-pole jack openings are **Ø8.5 mm** for their M8 necks;
the six modular jack openings are also Ø8.5 mm. Use the laser shop's kerf
compensation and test the actual sheet/connector fit before cutting a batch.

The current editable source is
[housing/32_16/toern_default.f3d](housing/32_16/toern_default.f3d).
Both desktop sketches in this archive have the same corrected PJ392A holes
as the default DXFs. Historical maritime native archives retain legacy holes;
the supplied maritime cutting ZIPs already contain the correction.

[Housing details and regeneration](housing/README.md) ·
[Current release hashes](housing/current-release.json) ·
[PCB assembly and purchasing BOMs](PCB/BOM/README.md) ·
[Current revJ PCB](PCB/toern_revJ/)

Directories under `housing/exports/` contain scripts and historical/reference
exports, not the user cutting masters. Use the packages linked above.

## TestStück fit preview

[Standalone offline 3D preview](teststueck/teststueck.html) ·
[Fit findings and source snapshot](teststueck/README.md).
This experimental coupon is separate from the production housing cutting packages.
