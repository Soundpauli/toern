# 36 HP modular housing

Use `modular_laser_files.zip` for the laser shop. It contains the base panel, front clamp, combined two-part layout, Space Grotesk font and instructions. The separate manufacturing files are `modular.dxf` and `modular_front.dxf`; `modular_2parts.dxf` combines the two. Select either the combined layout or the separate sheets for a job.

`modular_clearances.dxf` is reference geometry. See [LASER_README.txt](LASER_README.txt) for dimensions, layer operations and mounting details.

The base panel includes a 15 × 9 mm rounded rectangular LED cable passage with 1 mm corner radii, centered at (18.25, 115.4) mm. Its bounds are x=10.75–25.75 mm, y=110.9–119.9 mm. The cut contour joins the unchanged upper-left clamp mounting slot without crossing cuts. The matrix cover is unchanged.

The complete native source, including all modular sketches, is [toern_default.f3d](../32_16/toern_default.f3d). Modular generation scripts and audit data remain under `../exports/ModularPanel/`.

All six labels use their measured Fusion glyph centres. MIDI A, CLCK and SC share y=20.5 mm, centred between the paired holes. The audio labels sit at y=28.5 mm and align with their jack centres. Manufacturing labels use exact native glyph outlines; Fusion uses the same exact glyph outlines to preserve font geometry and size.

Connector fit: six PJ392A M8 holes Ø8.5 mm; three nominal 12 mm audio-barrel holes Ø12.5 mm; DIN body Ø23.6 mm in Ø24 mm cutout with Ø3.2 mm mounting holes. The DIN flange follows Amazon B0CPS3NHKH (31 × 26 mm, diagonal 24 × 19 mm screw centres). The sixth jack below SC is a spare with no electrical assignment. Verify the approximate generic 6.35 mm jack dimensions against the purchased parts.

The right-edge DIN notch is 4 × 4 mm, centered at y=20.5 mm. Two latch USB-C cutouts are 13.6 × 6.3 mm, R1.3, at (136.5, 27.5) and (136.5, 13.5) mm. Upper connects to J34; lower to J35. Their frontplate engravings contain only home/lightning icons at the lower-right of each bezel.

The filled warft_labs logo and wordmark sit on the exposed frontplate strip left of the cover, rotated 90° clockwise. They are centered in the 5.25 mm strip and top aligned with the cover at y=122 mm.

The native Fusion archive contains cutting sketches only. The modular frontplate and matrix cover sit side by side with a 4 mm gap, with the six exact original-font label outlines and current engraving preserved. There are no 3D components in the housing file.

The current revJ PCB is available separately as [toern_pcb_3d.f3d](../../PCB/toern_revJ/toern_pcb_3d.f3d) and [toern_pcb_3d.step](../../PCB/toern_revJ/toern_pcb_3d.step), for reuse in other CAD projects.
