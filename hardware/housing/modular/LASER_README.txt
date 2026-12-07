TOERN modular - 36 HP

modular.dxf: base panel 182.5 x 128.5 mm.
modular_front.dxf: front clamping sheet 172 x 86 mm.
modular_2parts.dxf: both sheets in one file, separate groups, 4 mm gap.
Millimetres, 1:1. SCHNITT = cut; GRAVUR = engrave.
Functional labels are horizontal native Fusion glyph outlines on GRAVUR.
Original TOERN SVG logo on the left, left edge x=5.25 mm, 26 mm high.
Logo rotation remains 270 degrees total, its latest orientation.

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

LABEL ALIGNMENT
Centres are measured from actual glyph bounds, not text-frame anchors. MIDI A=(36,20.5), CLCK=(49,20.5), SC=(62,20.5) mm.
MIDI A, CLCK and SC share y=20.5 mm, centred between the paired 8.5 mm bores.
PHONES=(83,28.5), LINE-OUT=(101,28.5), LINE-IN=(119,28.5) mm. Original glyph sizes, logo and arrow geometry are preserved.

CONNECTOR FIT AUDIT: six PJ392A M8 mounting holes diameter 8.5 mm; three audio holes diameter 12.5 mm. DIN B0CPS3NHKH body diameter 23.6 mm uses diameter 24 mm cutout and two diameter 3.2 mm screw holes at the unchanged 24 x 19 mm diagonal spacing. USB-C uses two 13.6 × 6.3 mm rounded rectangular latch cutouts (R1.3). Audio supplier dimensions are approximate: verify physical parts before fabrication. Sixth lower SC jack is an unassigned spare.

Matrix cable slot moved another 0.5 mm downward: centre (18.25, 116.5) mm; size 15 x 9 mm; bounds x=10.75–25.75, y=112.0–121.0 mm. Upper-left clamp position unchanged; contour remains their clean union.

DIN edge notch: 4 mm high x 4 mm deep, opening through the RIGHT panel edge at X=182.5 mm, centred at Y=20.5 mm to match DIN.MOD. Bounds X=178.5–182.5 mm, Y=18.5–22.5 mm; R2 rounded inner end. The former bottom notch is closed.


DUAL LATCH-MOUNT USB-C
Two CN-025-4P-XY sockets at centres (136.5,27.5) and (136.5,13.5) mm. Their group is centred vertically at y=20.5 mm alongside DIN.MOD. Each opening is 13.6 × 6.3 mm with four R1.3 corners, following the provided supplier drawing. Bezels are 16.7 × 10.3 mm, rear bodies 12 × 5.3 mm, 14 mm deep; latch panel thickness is 2 mm. The prior round M11 opening and USB-HOST engraving are removed.
Upper socket: host → J34 pins 1/2/3/4. Lower: POWER → J35 pins 1/2/3/4 (5V-HOST/D−/D+/GND), on the J33 host branch. Pigtail colors: red/white/blue/black. Viewer harness only; PCB copper unchanged.
Drawing: https://m.media-amazon.com/images/I/51RVA61c5iL._SL1000_.jpg
DXFs, panel specification and viewer are current. The older native F3D has not been regenerated for this USB change; do not overwrite these DXFs with its previous round-port layout.


USB markings: small HOST + home icon beside the upper J34 port; POWER + lightning icon beside the lower J35 port. Markings sit at 4:30 relative to each port, at (143,21) and (143,7) mm, with 1 mm text cap height. Geometry uses the Space Grotesk Bold font outlines and filled icon contours. J35 remains a host-branch connector; the requested POWER label does not change it into J4's device/power interface. Native F3D is unchanged.


USB markings are icons only: home on the upper J34 socket and lightning on the lower J35 socket. Each is 0.9 mm high, on the bezel’s lower-right corner, with no text. These are component bezel markings in the viewer; the panel DXFs have no HOST/POWER engraving beneath the sockets.


USB markings are icons only on the front plate: a 2.2 mm home icon beside the upper J34 port and a 2.2 mm lightning icon beside the lower J35 port. Each sits beyond the bezel at the same lower-right angle, offset +7.9/−4.655 mm from its port centre. These are panel engravings, with no text or markings on the components.
