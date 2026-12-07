# 36 HP modular housing

Use `modular_laser_files.zip` for the laser shop. It contains the base panel, front clamp, combined two-part layout, Space Grotesk font and instructions. The separate manufacturing files are `modular.dxf` and `modular_front.dxf`; `modular_2parts.dxf` combines the two. Select either the combined layout or the separate sheets for a job.

`modular_clearances.dxf` is reference geometry. See [LASER_README.txt](LASER_README.txt) for dimensions, layer operations and mounting details.

The base panel includes a rounded 15 × 9 mm LED cable passage at centre (18.25, 116.5) mm: at the current requested height with its horizontal position unchanged. Cable-slot bounds are x=10.75–25.75 mm, y=112.0–121.0 mm. It intentionally joins the upper-left clamp slot; the laser contour is their clean union. The front clamping sheet is unchanged.

The complete native source, including all modular sketches, is [toern_default.f3d](../32_16/toern_default.f3d). Modular generation scripts and audit data remain under `../exports/ModularPanel/`.

The hole beside LINE-IN, aligned with its centre at (136.5, 18) mm is Ø11.5 mm for the CY CN-015-4P-HX USB-C panel port (Amazon B0DDPS9RV6, 4Pin with Nut). The lower SC hole at (62, 13) mm is Ø8.5 mm, matching the upper SC hole. Its M11×1 barrel, Ø13.8 mm bezel and 14 mm AF × 3 mm nut follow the supplier drawing.

All six labels use their measured Fusion glyph centres. MIDI A, CLCK and SC share y=20.5 mm, centred between the paired holes. The audio labels sit at y=28.5 mm and align with their jack centres. Manufacturing labels use exact native glyph outlines; the Fusion text remains editable.

Connector fit: six PJ392A M8 holes Ø8.5 mm; three nominal 12 mm audio-barrel holes Ø12.5 mm; DIN body Ø23.6 mm in Ø24 mm cutout with Ø3.2 mm mounting holes. The DIN flange follows Amazon B0CPS3NHKH (31 × 26 mm, diagonal 24 × 19 mm screw centres). The sixth jack below SC is a spare with no electrical assignment. Verify the approximate generic 6.35 mm jack dimensions against the purchased parts.

Matrix cable slot moved another 0.5 mm downward: centre (18.25, 116.5) mm; size 15 x 9 mm; bounds x=10.75–25.75, y=112.0–121.0 mm. Upper-left clamp position unchanged; contour remains their clean union.

USB-HOST layout: one Ø11.5 mm opening at (136.5,18) mm, aligned with the audio socket centres. The former lower 11 x 12 mm slot is removed. USB-HOST lettering is centred at (136.5,28.5) mm and matches the native PHONES font, style and measured letter height. Viewer harness: J34.1=5V-HOST, J34.2=D−, J34.3=D+, J34.4=GND; both host selectors must select J34 (2–3).

DIN edge notch: 4 mm high x 4 mm deep, opening through the RIGHT panel edge at X=182.5 mm, centred at Y=20.5 mm to match DIN.MOD. Bounds X=178.5–182.5 mm, Y=18.5–22.5 mm; R2 rounded inner end. The former bottom notch is closed.
