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
