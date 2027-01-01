"""CURSOR COLOR persists as style 2 and lights only the cursor voice row."""
from pathlib import Path
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[2]
ui = (root / "platformio/toern_ui.ino").read_text()
menu = (root / "platformio/toern_menu.ino").read_text()
main = (root / "platformio/toern.ino").read_text()
config = (root / "platformio/src/toern_settings_config.h").read_text()
screens = (root / "tools/sim/src/firmware/screens.js").read_text()
device = (root / "tools/sim/src/firmware/device.js").read_text()

assert "bool cursorColorFollow = false;" in main
assert "cursorColorFollow = (cursorStyle == 2);" in menu
assert 'cursorColorFollow ? "COLOR"' in menu
assert "Encoder[2].writeMax((int32_t)2);" in menu
assert "cursorMode = (uint8_t)((cursorMode + 1) % 3);" in menu
assert "b[19] <= 2" in config
assert "return y == GLOB.y && isPaintableDrawRow(GLOB.y);" in ui
assert "drawBaseColorMode && !imageMode && cursorBaseWashAllowed(y)" in ui
assert "colorFocus >= 0 && thisNote != colorFocus" in ui
assert "The selected COLOR row stays base colour where another voice's note lies." in ui
assert "The selected COLOR row stays base colour where another voice's note lies." in screens
assert "SINGLE + COLOR shows only the current voice." in ui
assert "SINGLE + COLOR shows only the current voice." in screens
assert "SINGLE + COLOR: the cursor follows only the current voice." in ui
assert "SINGLE + COLOR: the cursor follows only the current voice." in screens
assert "colorFocus >= 0 && voice != colorFocus" in ui
assert "COLOR dims every voice except the focused one." in ui
assert "COLOR dims every voice except the focused one." in screens
assert "Leave the stored row as the base wash." in ui
assert "light(ix, bank->notes[i].row, CRGB(0, 0, 0));" not in ui
assert "matrix.light(ix, item.row, [0, 0, 0]);" not in screens
assert "cursorMutedRowPulse" not in ui
assert "mutedCursorRow = cursorColorFollow && useColor && rowMuted" in ui
assert "easyStepHasVoice(note.bank, cursorStep, (int)GLOB.y - 1)" in ui
assert "(s.mute[voice] || cursorColorDimsNote(s, voice)) ? baseCol[voice] : col[voice]" in screens
assert "Stored pitch rows keep the base wash." in screens
assert "lastUpdate = 0;" in main
assert "colorFollowY != GLOB.y" in main
assert 'opts: ["NORM", "CHNR", "COLOR"]' in device
assert "s.cursorType === 2" in screens
assert "cursorType === 2) {" not in screens

code = r'''
#include <cassert>
#include <cstdint>
#include "toern_settings_config.h"
int main() {
  uint8_t b[60] = {
    1,1,2,255,255,2,0,70,1,10,24,1,0,4,2,13,8,70,0,0,
    0,0,0,0,2,0,64,1,1,0,12,0,0,5,6,0,0,1,10,10,
    10,10,0,0,8,1,0,8,0,1,0xA5,1,0,2,0,0xA5,1,0,0xA5,0
  };
  b[19] = 0; assert(toern_config::valid(b));
  b[19] = 1; assert(toern_config::valid(b));
  b[19] = 2; assert(toern_config::valid(b));
  b[19] = 3; assert(!toern_config::valid(b));
}
'''
with tempfile.TemporaryDirectory() as tmp:
    src = Path(tmp) / "cursor.cpp"
    exe = Path(tmp) / "cursor"
    src.write_text(code)
    flags = ["-isystem", "/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1"] if sys.platform == "darwin" else []
    subprocess.run(["c++", "-std=c++17", *flags, "-I", str(root / "platformio/src"), str(src), "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
print("PASS: CURSOR COLOR stores style 2 and the base wash follows the cursor voice row.")
