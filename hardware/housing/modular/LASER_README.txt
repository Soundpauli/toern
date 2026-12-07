TOERN modular - 36 HP

modular.dxf: base panel 182.5 x 128.5 mm.
modular_front.dxf: front clamping sheet 172 x 86 mm.
modular_2parts.dxf: both sheets in one file, separate groups, 4 mm gap.
Millimetres, 1:1. SCHNITT = cut; GRAVUR = engrave.
Functional labels are horizontal native Fusion glyph outlines on GRAVUR.
Original TOERN SVG logo on the left, left edge x=5.25 mm, 26 mm high.
Logo rotation remains 270 degrees total, its latest orientation.

PORT LAYOUT AND MARKINGS
Current Fusion source: toern_final_v3_v118 v1. Engraving preserved; screw and audio clearances updated.
DIN right, logo left; no DIN text.
MIDI A = TRS MIDI Type A (tip DIN5 / current sink; ring DIN4 / current source).
CLCK and SC are the abbreviated clock/sidechain headings.
Labels stay editable in Fusion; DXFs contain their exact native outlines for consistent laser placement.
IN/OUT words replaced by horizontal arrow/bar icons, 0.45 mm rounded strokes:
upper row points right toward the bar (IN); lower row points left away from it (OUT).
Icons are fixed engraving outlines on GRAVUR, excluded from SCHNITT.
Three audio socket cutouts are diameter 12.5 mm for nominal 12 mm threaded barrels.
Eurorack rail mounting slots enlarged to 5.5 x 3.4 mm (was 5.5 x 3.2 mm).
USB-C uses the round hole at (136.5, 18) mm.
USB-C PANEL PORT: diameter 11.5 mm hole at (136.5, 18.0) mm for M11x1.0 threaded barrel (13.8 mm front bezel, 14.0 mm AF / 16.17 mm AC rear hex nut; +0.5 mm clearance over M11 major OD).
The earlier 70 x 13 mm slot request remains pending placement; it is not applied here.

FRONT CLAMP MOUNTING - M2.5
Front sheet: four diameter 2.8 mm clearance holes for M2.5 screws.
Base sheet: matching horizontal 5 x 2.8 mm rounded slots, allowing lateral compensation.
Hole/slot centers: x=8.75 or 173.75; y=39.5 or 118.5 mm in base coordinates.
Front holes leave 2.1 mm material to each nearest cover edge.
Reference screw-head envelopes: diameter 6 mm at cover; 8.2 x 6 mm swept area at base.
PCB mounts remain M2; do not use the larger clamp screws in the PCB holes.

PCB MOUNTING - FLIPPED ORIENTATION
Flat PCB underside faces the panel; component side faces into the case.
PCB is rotated 180 degrees about its long X axis; all five baseplate mounting holes are mirrored vertically to match.
Five 2.2 mm M2 panel holes (tight fit on panel; 2.5 mm clearance drills on revJ PCB) match toern_revJ.kicad_pcb (MountingHole4 updated to 24.42, 66.68 mm).
See reference/PCB_MOUNTING_HOLES.csv. Use these updated coordinates, not the previous unflipped pattern.
The five PCB screw heads lie beneath the LED: use flush-head mounting or provide an LED spacer gap.
Rear standoffs are illustrated as 4 mm OD / 2.2 mm ID and 19.205 mm long. Length remains a visualization reference.
With this spacing, modeled components extend about 35.95 mm behind the panel's front face.
Available component models only: ten obsolete/custom model references were missing when generating the STEP.
Actual rear component clearances, rail clearances, sheet thicknesses, spacer heights and screw lengths must be checked.
Illustrative stack: base 2 mm, LED 8 mm, front sheet 2 mm. LED is ABOVE the base and BELOW the front sheet.

Clearance guides are separate in reference/modular_clearances.dxf; excluded from the two laser DXFs.

LED MATRIX CABLE PASSAGE
Rounded 15 x 9 mm cable slot at center (18.25, 116.5) mm, moved 1.5 mm up from the previous center with X unchanged.
Cable-slot bounds x=10.75..25.75, y=112.0..121.0 mm; end radius 4.5 mm.
It intentionally joins the upper-left base clamp slot. SCHNITT contains their single union perimeter, not crossing cuts.
The front clamping sheet remains unchanged. The cable slot extends 0.5 mm above its top edge.

USB-C ABOVE-RIGHT OF LINE-IN
USB-C panel port at (136.5, 18) mm uses the existing 11.5 mm opening (CY CN-015-4P-HX, Amazon B0DDPS9RV6, 4Pin with Nut).
Supplier drawing: M11x1 barrel, 13.8 mm bezel, 16.5 mm overall body, 14 mm AF x 3 mm nut.
The 11.5 mm nominal cut diameter gives 0.5 mm diametral clearance over M11.
Lower SC-column bore at (62, 13) mm enlarged to 8.5 mm, matching the upper SC bore.

LABEL ALIGNMENT
Centres are measured from actual glyph bounds, not text-frame anchors. MIDI A=(36,20.5), CLCK=(49,20.5), SC=(62,20.5) mm.
MIDI A, CLCK and SC share y=20.5 mm, centred between the paired 8.5 mm bores.
PHONES=(83,28.5), LINE-OUT=(101,28.5), LINE-IN=(119,28.5) mm. Original glyph sizes, logo and arrow geometry are preserved.

CONNECTOR FIT AUDIT: six PJ392A M8 mounting holes diameter 8.5 mm; three audio holes diameter 12.5 mm. DIN B0CPS3NHKH body diameter 23.6 mm uses diameter 24 mm cutout and two diameter 3.2 mm screw holes at the unchanged 24 x 19 mm diagonal spacing. USB-C remains diameter 11.5 mm for M11. Audio supplier dimensions are approximate: verify physical parts before fabrication. Sixth lower SC jack is an unassigned spare.

Matrix cable slot moved another 0.5 mm downward: centre (18.25, 116.5) mm; size 15 x 9 mm; bounds x=10.75–25.75, y=112.0–121.0 mm. Upper-left clamp position unchanged; contour remains their clean union.

USB-HOST layout: one Ø11.5 mm opening at (136.5,18) mm, aligned with the audio socket centres. The former lower 11 x 12 mm slot is removed. USB-HOST lettering is centred at (136.5,28.5) mm and matches the native PHONES font, style and measured letter height. Viewer harness: J34.1=5V-HOST, J34.2=D−, J34.3=D+, J34.4=GND; both host selectors must select J34 (2–3).

DIN edge notch: 4 mm high x 4 mm deep, opening through the RIGHT panel edge at X=182.5 mm, centred at Y=20.5 mm to match DIN.MOD. Bounds X=178.5–182.5 mm, Y=18.5–22.5 mm; R2 rounded inner end. The former bottom notch is closed.
