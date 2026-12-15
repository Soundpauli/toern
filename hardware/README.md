# TŒRN hardware — current user files

For the standard **32×16 desktop**, start with
[housing/32_16/toern_32_16_default_laser.zip](housing/32_16/toern_32_16_default_laser.zip).
It contains the two DXFs needed for one complete eight-part enclosure:
`32_16.dxf` and `COMMON.dxf`, plus cutting instructions and validation.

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
