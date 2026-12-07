# SD-wall cable slits

Run `CableSlits.py` in Fusion with the cloud housing source `toern_final_v3_v118` active. It applies the final slit repositioning with 0.85 mm radius bottoms to both `16_16` and `32_16`, preserves engraving, and exports the native archive and `fusion_geometry.json`. A document attribute makes the operation idempotent. A pre-edit Fusion backup is saved at `/tmp/toern_before_cable_slit_reposition.f3d`.

The outside-view slit centres are 34.8, 38.8 and 42.8 mm from the panel's leftmost edge. Drawing width is **1.7 mm**, explicitly requested for clearance around a 1.5 mm cable; no second kerf correction is baked into the drawing. Retain the cutter's existing kerf setting. All bottoms are **8 mm below the lower/recessed top edge** (3.2 mm below the finger-joint tips). All three cuts open from the recessed edge, clear of the finger-joint tabs. `plan.json` stores the exact line replacements and geometry checks.

Regenerate desktop DXFs with `../export_single_layers.py`, the four-set sheet with `../nest_plate.py`, and the explorer with `tools/board-explorer/build-housing.py` and `scripts/sync-website.py`.
