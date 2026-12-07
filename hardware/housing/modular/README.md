# 36 HP modular housing

Use `modular_laser_files.zip` for the laser shop. It contains the base panel, front clamp, combined two-part layout, Space Grotesk font and instructions. The separate manufacturing files are `modular.dxf` and `modular_front.dxf`; `modular_2parts.dxf` combines the two. Select either the combined layout or the separate sheets for a job.

`modular_clearances.dxf` is reference geometry. See [LASER_README.txt](LASER_README.txt) for dimensions, layer operations and mounting details.

The base panel includes a rounded 15 × 9 mm LED cable passage at centre (18.25, 116.5) mm: at the current requested height with its horizontal position unchanged. Cable-slot bounds are x=10.75–25.75 mm, y=112.0–121.0 mm. It intentionally joins the upper-left clamp slot; the laser contour is their clean union. The front clamping sheet is unchanged.

The complete native source, including all modular sketches, is [toern_default.f3d](../32_16/toern_default.f3d). Modular generation scripts and audit data remain under `../exports/ModularPanel/`.

All six labels use their measured Fusion glyph centres. MIDI A, CLCK and SC share y=20.5 mm, centred between the paired holes. The audio labels sit at y=28.5 mm and align with their jack centres. Manufacturing labels use exact native glyph outlines; the Fusion text remains editable.

Connector fit: six PJ392A M8 holes Ø8.5 mm; three nominal 12 mm audio-barrel holes Ø12.5 mm; DIN body Ø23.6 mm in Ø24 mm cutout with Ø3.2 mm mounting holes. The DIN flange follows Amazon B0CPS3NHKH (31 × 26 mm, diagonal 24 × 19 mm screw centres). The sixth jack below SC is a spare with no electrical assignment. Verify the approximate generic 6.35 mm jack dimensions against the purchased parts.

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
