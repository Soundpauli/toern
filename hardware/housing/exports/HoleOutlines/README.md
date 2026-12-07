# Merged clearance engraving contours

`layout-reference.json` records approved fixed engraving, native text geometry, and explicit icon circle centres and radii. Its current layout uses clock-face angles viewed from outside each assembled panel: MIDI chevrons at 4, clock chevrons at 7:30, chain at 4:30, ON/OFF at 3:40 and SD at 9:20, and SUN at about 1:30, matching mic and line-in. Chevron shapes share one mirrored template, centred by their bounds in equal circles. Mic, SUN and line-in have equal circular extents. TŒRN remains engraved without an outline; grille openings are never outlined.

Run `prepare.py` with the repository's CAD Python environment, then `verify-prepared.py`. Run `HoleOutlines.py` through Fusion's Scripts dialog with the housing document active. Source opening envelopes are in `opening-envelopes.json`. Each of the 11 pictograms on a desktop variant receives its explicit circular envelope, merging with nearby icon or connector outlines. HOST, POWER, ON/OFF and SD also receive circles. A first native stage moves the SD and ON/OFF text without changing their rotations; refresh reference text curves from the exported geometry before preparing contours.

The 0.2 mm engraving stroke normally starts 0.9 mm beyond the visible hardware envelope. Overlapping outer stroke envelopes become one smooth outer contour, with rounded inward junctions. Separate envelopes stay separate. Stroke portions approaching fixed symbols/text or a panel edge are removed, leaving at least 0.5 mm clearance. Symbols are treated as whole shapes so an outline does not weave through counters or between chain links. Curves are fitted with at most 0.003 mm fitting error (plus 0.0015 mm contour simplification); a 0.01 mm clipping allowance protects the specified clearance.

The generated `outlines.json` contains the reference artwork, merged icon/opening contour geometry and display regions. Fusion preserves matching source entities, removes superseded curves, applies approved artwork, then adds the fitted contours. Document and sketch attributes prevent duplication, and a backup archive is written before edits. `artwork-history-keys.json` prevents previous glyph positions from being mistaken for reusable outline segments.

The SD slot and SD text form a priority group. Its outline remains independent; the jack/SUN outline is clipped outside that group with at least 0.5 mm separation. S1 and ON/OFF form another merged priority envelope. The 3.5 mm jack-group stroke stops at least 0.5 mm outside that envelope.

Fusion exports the archive and geometry JSON. Verify native geometry with `verify-geometry.py` (the baseline argument defaults to the current session's pre-edit snapshot), then regenerate the single-layer DXFs, packed four-set layout, explorer housing JSON and website copy using the existing export/build/sync scripts. The explorer uses its white material and 0.2 mm recessed engraving geometry.

The latest refinement puts both clock chevrons and the chain on one horizontal centre line, 4.94975 mm below their jacks. SD moves 20 degrees counterclockwise and ON/OFF 40 degrees counterclockwise around their openings, retaining text orientation. Their radial distances are 9.45 mm and 8.48 mm respectively, preserving at least 0.5 mm between lettering and the opening corners.

CLOCK alone is subsequently translated 2.90304 mm to the outside-view left and 3.54816 mm upward (90% of its width and 110% of its height). Its circular envelope follows; all other icon and label positions remain unchanged.

CLOCK is then raised by a further 1.6128 mm, half its 3.2256 mm height, with no horizontal move. Its outline follows.

The next CLOCK-only refinement adds 0.64512 mm upward and 0.96768 mm leftward (20% height and 30% width), moving its circular envelope with it.

The following CLOCK-only refinement adds another 0.64512 mm upward and 0.64512 mm leftward (20% in each direction). The normal contour union rules apply where its envelope meets nearby outlines.

Four nautical glyphs on COMMON_1 use the supplied compass, rudder, wind and anchor references. `top-icons.json` stores normalized vector contours. `add-top-icons.py` installs or replaces the top icon set in the reference; prepare and apply the native script afterwards. Each glyph has a 6.4512 mm maximum dimension (twice CLOCK), a shared enclosing-circle radius, and a 16 mm radial offset from encoders 1–4. Assembled top-view angles are 320°, 230°, 180° and 60° (0° right, positive counterclockwise). Glyphs remain upright. Their circles merge into the respective knob outlines. Bitmap-derived contours are simplified by at most 0.012 mm before fitting. TŒRN and the grille remain without outlines.

The compass and wind references are subsequently replaced with the supplied compass rose and three-streak wind symbol. Relative to the first placement, compass rotates 180° around encoder 1 (to 140° in the documented convention) and wind rotates 90° CCW around encoder 3 (to 270°). Rudder and anchor are preserved. The compass screenshot’s hover tooltip is reconstructed from the opposite symmetric spoke before tracing; it is not part of the engraving. Glyph fitting checks edge midpoints as well as corners to prevent rectangular bars from being mistaken for circles.

The compass is then replaced by the supplied solid needle symbol with a round centre cutout. The diagonal silhouette is uniformly fitted to the existing circular envelope (5.41631 mm width/height, 7.53460 mm maximum radial diameter), preserving all four circle radii. Rudder moves to 240° and anchor to 75° at the existing 16 mm offset; compass remains at 140° and wind at 270°.

`touch-icons.json` stores the supplied menu (Touch 1), eye (Touch 2), wave (Touch 3), hook (Touch 4) and knot (Touch 5) vectors. `add-touch-icons.py` installs or replaces them while preserving other artwork. Every glyph uses SUN’s enclosing-circle radius of 1.613056 mm. Centres sit 8 mm from their studs at 35° above-right in each panel’s assembled view; glyphs stay upright. The common angle fits the narrow bezel and right-edge rear touch location with at least 0.5 mm panel and artwork clearance. Circles merge into their respective stud outlines. Both desktop variants receive Touch 3; shared COMMON panels receive the other four.

Touch 3 uses the spacing exception allowed by the request: 12° above-right at a 6.9 mm radius. This clears the rear-wall finger-joint step while keeping the full icon and circle inside the panel; the other four remain at 35° and 8 mm. Glyph clearance is checked against every actual cut segment, including finger joints, as well as the stud envelope.

Touch assignments are corrected to hook at the previous menu location (Touch 1), knot at the previous eye location (Touch 2), eye at the previous hook location (Touch 4), and menu at the previous knot location (Touch 5). Knot uses the mirrored 145° above-left placement at 8 mm. Wave uses 240°, matching the rudder, at its existing 6.9 mm radius. Glyph orientation stays upright; the angles describe placement around the touch studs.

Compass artwork is uniformly reduced by 10% around its existing centre, preserving its envelope and all outline geometry. Supplied flag and propeller references replace knot (Touch 2) and hook (Touch 1), respectively, fitted to the same SUN-sized enclosing radius. Every centre, circle size, and placement angle is preserved.

The supplied telescope silhouette replaces the propeller on the top-left touch stud (explorer Touch 4), using the same artwork enclosing radius, circle, centre and placement angle. Other glyphs are preserved.

The supplied chest silhouette replaces the three-bar menu artwork on the right angled-bezel touch stud (explorer Touch 2), preserving its circle, enclosing radius, centre, and placement angle. Titles and descriptions stay unchanged.

Supplied two-line sea waves replace encoder 1 compass artwork at its existing 4.874679 mm maximum dimension. Encoder 4 reuses the supplied flag at 6.4512 mm maximum dimension, replacing the anchor. The octopus replaces the FN flag (explorer Touch 5; source touch index 2); the message-in-a-bottle replaces Record waveform (Touch 3). Touch glyphs keep the 1.613056 mm artwork enclosing radius. All icon centres, placement angles, circular envelopes and generated merged outlines are unchanged.

The wave is subsequently replaced by the supplied crest-and-three-bands silhouette at the same 4.874679 mm maximum dimension. Encoder 4 flag artwork is reduced by 20% about its centre to 5.16096 mm, without changing its circular envelope or position. Octopus and bottle remain as prepared.

The supplied propeller replaces encoder 3 wind artwork at its existing 6.4512 mm maximum dimension. Encoder 4 flag moves from 75° to 50° (25° clockwise) around its encoder at the existing 16 mm offset; its circle follows and the artwork stays upright. `panel-symbols.json` stores the supplied hourglass fitted to the former clock envelope; `update-panel-symbols.py` replaces that glyph at the exact same centre and fills SUN by removing only its inner central circle, preserving the rays and outer disc. Prepare/apply/export as usual.

Rudder and its circular envelope are subsequently moved 10° clockwise around encoder 2, from 240° to 230°, preserving artwork orientation, size and the 16 mm offset.

Supplied starfish replaces the FN octopus with its enclosing radius and position preserved. The hourglass uses the revised supplied reference at its existing enclosing radius. Harpoons replace audio-in/out while retaining the existing arrowhead directions and circular envelopes. `update-io-icons.py` also reduces the existing MIDI lettering by 20% about its own centre and adds a circular envelope, merging/clipping by the usual rules. The rudder loses only its thin outer decorative ring; eight spokes and the thick wheel remain.

Line-in/out are restored exactly to their pre-harpoon arrows. MIDI and its circle move downward in the assembled right-panel view by 30% of the current MIDI lettering height (0.516458 mm for 16_16, 0.723040 mm for 32_16), keeping the 20% scale reduction and circle sizes. Canonical original line curves and MIDI source curves/placement are stored in `panel-symbols.json` and applied by `update-io-icons.py`.

MIDI lettering and circle lowered by another 100% of lettering height (1.72153 mm for 16_16; 2.41013 mm for 32_16). Size and circle radius retained.

MIDI IN/OUT chevrons and their circles move 20° clockwise around their respective holes (4:00 to 4:40), preserving glyph orientation, size and 6.4 mm radial distance.

COMMON_3 front wall carries the supplied two-wave circular logo followed by warft_labs in Space Grotesk Regular. The logo is 6 mm tall, lettering 3 mm tall, with an 8 mm left inset and 2 mm logo/text gap. Both are centred vertically and engraved 0.2 mm deep without another outline. front-branding.json stores the vector geometry and font metadata.

Front logo reduced 20% about its centre to 4.8 mm. Logo and unchanged lettering then shifted left 4.8 mm (one resized logo width).
