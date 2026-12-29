"""Compile the stock DRAW/SINGLE settings into firmware data."""

import json
from pathlib import Path

ACTIONS = {
    "open_filter": "OpenFilter",
    "start_transport": "StartTransport",
    "pause_transport": "PauseTransport",
    "generate_edit_page": "Generate",
    "undo_page_generation": "UndoGeneration",
    "clear_page": "ClearPage",
    "copy_page": "CopyPage",
    "paste_page": "PastePage",
    "copy_or_paste_page": "CopyOrPastePage",
    "cancel_copy": "CancelCopy",
    "open_note_shift": "OpenNoteShift",
    "toggle_full_mute": "ToggleFullMute",
    "cycle_input_monitoring": "CycleInputMonitoring",
    "set_note": "SetNote",
    "delete_note": "DeleteNote",
    "record_live_note": "RecordLiveNote",
}
if "__file__" in globals():
    ROOT = Path(__file__).resolve().parents[1]
else:
    Import("env")
    ROOT = Path(env.subst("$PROJECT_DIR"))
SOURCE = ROOT / "controls_defaults.json"
OUTPUT = ROOT / "src" / "toern_grid_defaults.h"


def generate():
    data = json.loads(SOURCE.read_text())
    assert data["format"] == "toern-grid-controls" and data["format_version"] == 6
    rows = []
    for mode in ("DRAW", "SINGLE"):
        slots = data["turns"][mode]
        roles = ("page", "voice_volume", "mic_gain", "line_gain")
        encoders = [int(slots.get(role, "E0")[1:]) - 1 for role in roles]
        fast_filter = slots.get("fast_filter", "E1")
        encoders.append({"OFF": -1, "E1": 0, "E2": 1, "E3": 3, "E4": 3}[fast_filter])
        rows.append("    {" + ", ".join(map(str, encoders)) + "},")

    snapshots = [(int(code, 3), rule) for code, rules in data["snapshots"].items() for rule in rules]
    snapshots.extend((81 + int(code.replace("9", "3"), 4), rule)
                     for code, rules in data.get("release_snapshots", {}).items() for rule in rules)
    fn = [(10 * (int(rule["control"][1:]) - 1) + int(rule["digit"]), rule) for rule in data["fn"]]

    def render(entries):
        result = []
        for index, rule in entries:
            mode = {None: 3, "DRAW": 1, "SINGLE": 2}[rule.get("mode")]
            idle = str(rule.get("from_idle", False)).lower()
            row = rule.get("row", 0)
            cancel = str(rule.get("cancel_copy", False)).lower()
            result.append(f'    {{Action::{ACTIONS[rule["action"]]}, {index}, {mode}, {idle}, {row}, {cancel}}},')
        return "\n".join(result)

    content = """// Generated from controls_defaults.json by scripts/generate_grid_defaults.py.
#pragma once
#include "toern_grid_config.h"

namespace toern_grid {
constexpr Config defaults{
  {
""" + "\n".join(rows) + "\n  },\n  {\n" + render(snapshots) + "\n  },\n  {\n" + render(fn)
    content += f"\n  }},\n  {len(snapshots)}, {len(fn)}\n}};\n}} // namespace toern_grid\n"
    if not OUTPUT.exists() or OUTPUT.read_text() != content:
        OUTPUT.write_text(content)


generate()
