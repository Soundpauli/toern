# SD-card grid controls

The firmware loads `/controls.json` from the SD card at startup. The current
runtime format is version 6, with `"format": "toern-grid-controls"`. Start with
[controls_defaults.json](../../platformio/controls_defaults.json) or copy the
[ready-to-use example](controls-example.json) to the card root as `controls.json`.

`controls_defaults.json` is the source of the embedded defaults for the
migrated controls. PlatformIO generates the compact C++ table from it, and
the Arduino build can use the generated header directly. A valid SD file
replaces that table as a whole. Firmware uses the embedded table if the file
is absent, too large, or invalid. Reloading currently requires a restart.

The earlier [version 3 inventory](controls.json) still documents the wider
stock gesture set and proposed feedback rules. Use the version 6 files on
the actual card.

## Turn and action bindings

- **Encoder turns.** The `turns` object has one direct set of bindings for
  DRAW and one for SINGLE. The defaults are E2 for voice volume, E3 for
  page selection, FN + E1 for fast filter, and FN + E4 for sample direction. Input gain belongs to DRAW
  and defaults to E2 for either input. Set page, voice volume, and input gain
  to E2 or E3. Fast filter can use E1, E2 or E4. Assigning it to E4 moves sample direction to E1. Holding FN highlights the direction encoder in cyan for a loaded sample. Turning it shows `<<` or `>>`. Set `"fast_filter": "OFF"` to
  disable it. When page and input gain share an encoder, the gain takes
  over on DRAW row 1 while input monitoring is ON or ALL.
- **Existing cards.** Versions 4 and 5 still load. For those versions, the firmware fills in the new clipboard and Note Shift defaults where the older file has no overlapping binding. For version 4, the firmware uses the
  `V+PAGE` turn definitions for both screens and reads their button rules as
  before. Older files containing the retired `open_bpm` action still load.
  That rule is ignored and the file on the card stays intact. Old `"fast_filter": "E3"`
  entries resolve to E4. The former CONTROL preference is still included
  in EEPROM and Settings Presets, but is no longer used to select turns.
- **Configured actions.** Bind `open_filter`, `start_transport`,
  `pause_transport`, `generate_edit_page`,
  `undo_page_generation`, or `clear_page` to an exact four-encoder snapshot,
  long release, or FN event. `toggle_full_mute` uses an FN event. A rule applies
  in both grid modes by default.
  Add `"mode": "DRAW"` or `"mode": "SINGLE"` to restrict it. Add `"row": 16`
  or another row from 1 to 16 to restrict the cursor position. With
  `"from_idle": true`, a snapshot requires the previous snapshot to be
  `0000`. The grid clear action can take `"cancel_copy": true`.
- **Clipboard and Note Shift.** `copy_page` captures the edit page in DRAW
  or the focused voice in SINGLE. `paste_page` applies that buffer if one is
  armed. `copy_or_paste_page` chooses between them. The default assigns this
  combined action to E4 short on row 16. `cancel_copy` is E1 short or long
  release by default. `open_note_shift` is E2 short on SINGLE row 16.
  FN + T2 remains a direct shortcut for the same combined clipboard action.
- **Note actions.** `set_note` places the selected voice at the cursor
  and preserves an existing note. It can replace an inaudible blocker,
  following the grid’s existing paint rules. `delete_note` erases at the
  cursor using the current grid view and excludes the page row.
  `record_live_note` writes at the quantized playback position while the
  sequencer is running. DRAW records the selected voice’s base pitch.
  SINGLE records the cursor pitch. Live recording protects cells held by
  other voices. All three actions work with snapshots, release bindings,
  or FN events in DRAW and SINGLE. Touch 4 auditions only.
- **Input monitoring.** The default binds `cycle_input_monitoring` to
  `"0100"` (E2 short), scoped to `"mode": "DRAW"` and `"row": 1`.
  It cycles OFF, ON, and ALL independently of the turn bindings. Input gain and page
  selection keep their existing turn bindings. Add the rule to an older
  SD config to enable the shortcut with its bindings.
- **Unbound input.** All 81 keys from `0000` to `2222` are present.
  `"0020": []` removes the configurable action on E3 long. Nothing copies
  the default E3 filter action back into the file. The default `fn` table
  binds `toggle_full_mute` to `E1` with digit `4` (short release). The action
  applies on every row in DRAW and SINGLE and can only be bound to an FN
  event. Add that entry when updating an older SD config if its FN table
  does not contain the action. The optional
  `release_snapshots` table supports codes containing a `9`.
- **Firmware-owned input.** Cursor turns on E1/E4, the remaining grid
  gestures such as paint, touch chords and fast recording, and
  app-owned input still use their native handlers. All off-grid screens
  use firmware controls. Full Mute's group buttons retain priority in its
  active overlay. Unassigned configurable actions do not disable those
  separate features. See the [control inventory](control-inventory.md) and
  [screen and app inventory](control-inventory-screens.md).

## Example

The ready-to-use example swaps the two middle encoders in DRAW and SINGLE. **E2 turns pages and E3 turns voice volume**. In DRAW on row 1, **E2 adjusts mic or line
gain** when monitoring is active. It also removes the old E3-long filter
rule and adds this FN event:

```json
{ "control": "E4", "digit": "4", "action": "open_filter" }
```

The example also binds `set_note` to FN + E4 long, `delete_note` to
FN + E1 long, and `record_live_note` to FN + E3 short. The firmware defaults
keep the existing E1/E4 drawing gestures and leave these extra bindings
available for SD customization.

FN digit `4` means short release, `3` means long hold, and `8` means long
release. Plain snapshot digits use `0` for no event, `1` for short
release, `2` for long hold and `9` for long release. The four positions
are E1 through E4. Retain leading zeroes.

## Feedback and verification

Grid input and feedback read the same active table. The meter and ring for
volume move with their encoder assignment. Mic and line gain use E2 in the
example, and the bank/page label keeps its right-edge location. If E3 both
turns volume and controls transport by pressing, the volume ring shows
during its meter display, then returns to the transport pulse. Simple
single-encoder transport and page-clear bindings supply the positions of
their cues.

The loader reads and validates the complete file once at startup. It uses
fixed-size tables and does no SD reads during gesture dispatch. Files are
limited to 8192 bytes and 32 entries each for the snapshot/release and FN
tables. The startup and firmware action guards remain active.

Run `python3 _debug/tests/test_grid_controls_config.py` and
`python3 _debug/tests/test_grid_control_feedback.py` to check the parser,
example routing and indicator positions on a host. Verify encoder timing
and LED appearance on a device before using a new layout live.
