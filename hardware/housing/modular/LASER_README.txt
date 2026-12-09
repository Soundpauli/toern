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
Rear standoffs: 4 mm OD / 2.2 mm ID, 10 mm long. PCB underside at z=-12 mm.
Current revJ PCB is exported separately under hardware/PCB/toern_revJ/toern_pcb_3d.f3d and .step.
Actual rear component clearances, rail clearances, sheet thicknesses, spacer heights and screw lengths must be checked.
Stack: base z=-2..0 mm; LED z=0.4..1.71 mm; front cover z=2..5.2 mm.
Cover material: 3.2 mm PLEXIGLAS LED Black & White II 9H04 SC.

Clearance guides are separate in reference/modular_clearances.dxf; excluded from the two laser DXFs.

LED MATRIX CABLE PASSAGE
Rounded rectangular 15 x 9 mm cable passage at center (18.25, 115.4) mm; R1 corners.
Bounds x=10.75..25.75, y=110.9..119.9 mm.
Cable passage and unchanged upper-left clamp slot share one clean union cut contour.
The front clamping sheet remains unchanged.

LABEL ALIGNMENT
Centres are measured from actual glyph bounds, not text-frame anchors. MIDI A=(36,20.5), CLCK=(49,20.5), SC=(62,20.5) mm.
MIDI A, CLCK and SC share y=20.5 mm, centred between the paired 8.5 mm bores.
PHONES=(83,28.5), LINE-OUT=(101,28.5), LINE-IN=(119,28.5) mm. Original glyph sizes, logo and arrow geometry are preserved.

CONNECTOR FIT AUDIT: six PJ392A M8 mounting holes diameter 8.5 mm; three audio holes diameter 12.5 mm. DIN B0CPS3NHKH body diameter 23.6 mm uses diameter 24 mm cutout and two diameter 3.2 mm screw holes at the unchanged 24 x 19 mm diagonal spacing. USB-C uses two 13.6 × 6.3 mm rounded rectangular latch cutouts (R1.3). Audio supplier dimensions are approximate: verify physical parts before fabrication. Sixth lower SC jack is an unassigned spare.

DIN edge notch: 4 mm high x 4 mm deep, opening through the RIGHT panel edge at X=182.5 mm, centred at Y=20.5 mm to match DIN.MOD. Bounds X=178.5–182.5 mm, Y=18.5–22.5 mm; R2 rounded inner end. The former bottom notch is closed.


DUAL LATCH-MOUNT USB-C
Two CN-025-4P-XY sockets at centres (136.5,27.5) and (136.5,13.5) mm. Their group is centred vertically at y=20.5 mm alongside DIN.MOD. Each opening is 13.6 × 6.3 mm with four R1.3 corners, following the provided supplier drawing. Bezels are 16.7 × 10.3 mm, rear bodies 12 × 5.3 mm, 14 mm deep; latch panel thickness is 2 mm. The prior round M11 opening and USB-HOST engraving are removed.
Upper socket: host → J34 pins 1/2/3/4. Lower: POWER → J35 pins 1/2/3/4 (5V-HOST/D−/D+/GND), on the J33 host branch. Pigtail colors: red/white/blue/black. Viewer harness only; PCB copper unchanged.
Drawing: https://m.media-amazon.com/images/I/51RVA61c5iL._SL1000_.jpg
Native Fusion contains cutting sketches only, synchronized with the current DXFs.
Frontplate and matrix cover are side by side with a 4 mm gap; no 3D components.
The complete archive is ../32_16/toern_default.f3d.


USB MARKINGS
Icons only on the frontplate, beside each bezel at the lower-right angle: home above, lightning below. No HOST/POWER text or component markings.

WARFT_LABS BRANDING
Native filled logo and wordmark, rotated 90 degrees clockwise, on the exposed frontplate strip left of the matrix cover. Bounds x=1.13669..4.11331 mm, y=105.756..122 mm; top aligned with the cover and centered in the 5.25 mm strip.
