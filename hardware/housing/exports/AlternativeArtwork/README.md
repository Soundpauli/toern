# Alternative functional housing artwork

This is the default artwork for the active desktop DXFs and cloud Fusion source. The original maritime archive, DXFs and geometry snapshot are preserved in `../../32_16/maritime/`. Cuts, connector holes, studs and the three rounded cable slits are identical between variants.

Encoder 1–4 decorative glyphs and outlines are removed. Touch symbols retain the normal merged stud/symbol circles. Touch 1 is the right-hand bezel stud (Menu, previously chest); Touch 2 is the left-hand bezel stud (Singlemode, eye). The explorer mapping is corrected to match these physical positions.

| Control | Mark | Position viewed from outside |
|---|---|---|
| Touch 1 | Three-bar menu | 9 o’clock |
| Touch 2 | Existing eye | 3 o’clock |
| Touch 3 | REC | Previous bottle position |
| Touch 4 | Heart | 9 o’clock |
| Touch 5 | fn | 3 o’clock |

A clock face replaces the hourglass. ON/OFF is centred below the switch, retaining the native editable text and its original orientation. REC and fn are engraved font outlines (Bebas Neue and Space Grotesk Regular).

Run `prepare.py` with the CAD Python environment to regenerate the layout and contour plan from the maritime snapshot. It uses the existing HoleOutlines contour fitter, filtered encoder envelopes, and the same 0.2 mm engraving stroke and 0.5 mm minimum artwork/panel clearance. `AlternativeArtwork.py` applies the result to `toern_final_v3_v118` in Fusion; document and sketch attributes prevent duplication. It exports the active archive at `../../32_16/toern_default.f3d` and `../fusion_geometry.json`.

Run `verify.py` against the native export, then regenerate the desktop DXFs, four-set production sheet, explorer housing asset and website copy through the existing pipeline. `render.py` renders the affected panels in their assembled outside-view orientations. Historical `HoleOutlines` scripts target maritime artwork and should be used with that variant.
