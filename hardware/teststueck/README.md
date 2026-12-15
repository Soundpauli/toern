# TestStück – standalone fit preview

Open **[teststueck.html](teststueck.html)** directly in a modern browser. All code and geometry are embedded; no server or internet connection is needed. This is separate from the website and inside.toern.live.

The snapshot comes from the live `TestStück` sketch in Fusion document `toern_final_v3_v118` on 2026-12-15. The document already had unsaved changes. Inspection did not change or save sketch geometry. `source.json` and `teststueck.dxf` preserve that inspected state, independently of the production housing release.

## Findings

The four parts form a sensible corner-joint test: two perpendicular walls with a 20 mm central finger joint, and two triangular end plates with 10 mm fingers. The inferred assembly has a 60 mm wall length. The preview retains the original profiles, including deviations.

- 54 non-construction lines form four closed profiles, with no dangling, unused or invalid lines when endpoints are rounded to 0.0001 mm. Fusion independently reports four profiles. The sketch is **not fully constrained**.
- **Target finger depth is 3.2 mm, matching the housing** (user clarification). This is separate from the actual sheet thickness. Most engagement steps already match that target. One end-plate D tab is only 3.0 mm deep. The corresponding diagonal/edge positions differ by approximately 0.2 mm from C; one nominally straight edge drifts by approximately 0.0006 mm.
- **Flush assembly:** A's end notches run from 13 to 23 mm; C's corresponding tab runs from 13.2 to 23.2 mm. That 0.2 mm offset causes interference. At 3 mm material, the intersection is 1.800 mm³. At 3.2 mm, it is 2.048 mm³; B and D additionally intersect by 6.400 mm³.
- **Possible assembly at 3.0 mm:** moving C by −0.2 mm along Y aligns its tab with A and removes all computed solid intersections. Its other tab then projects 0.2 mm past B's outer surface. The HTML includes this positioning option; it does not alter any contour. This means the parts can geometrically assemble at 3 mm, but are not consistently flush as drawn.
- Tab/notch widths match exactly at 10 and 20 mm: no designed lateral allowance. A 3.2 mm step against a 3.0 mm sheet also leaves up to 0.2 mm overhang or gap. Therefore the design does not establish a repeatable press fit without checking actual material thickness and cutting process.

For a coupon matching the housing, retain the intended **3.2 mm finger depth**, bring D's 3.0 mm feature to that target, align A/C's mating intervals, and make the two triangular profiles agree. Check the resulting assembly against the actual sheet thickness; do not silently change the intended finger depth to 3.0 mm. Apply the laser service's kerf compensation once, then cut a sample. The live Fusion sketch has deliberately been left unchanged for review.

## Model and check method

Wall B lies in XZ with thickness along Y; A lies in YZ at X=30. C and D close the ends at Z=0 and Z=60. D is rotated 180° in its plane. These assembly transforms are inferred from the matching edges, not stored Fusion joints. Flat mode shows these oriented original profiles, not their original sketch nesting.

`build.py` polygonizes the source lines and computes pairwise solid intersections by integrating XY cross-section intersections over every wall-profile Z breakpoint and every end-plate surface. This is exact for these straight, orthogonal wall steps, subject to the 0.0001 mm endpoint rounding. It checks final assembled geometry, not an insertion path, material strength or manufacturing tolerances. `analysis.json` records the resulting polygons and collision volumes for both thicknesses and positioning options.

Regenerate using Python with Shapely installed:

```sh
python hardware/teststueck/build.py
```

The generator embeds the repository's existing Three.js vendor files and MIT license into the HTML. `viewer.template.html` is the editable UI source. `FusionInspect` is a read-only geometry-export script that can be run in Fusion with the housing document active; it changes only sketch visibility/camera for inspection and exports the snapshot/DXF. Re-exporting replaces this snapshot.
