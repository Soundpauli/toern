"""Exercise the actual minimal app and foreground touch-dispatch boundary."""
from pathlib import Path
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[2]
host = (root / 'platformio/toern_apps.ino').read_text()
start = host.index('FLASHMEM bool toernAppHandleTouches()')
dispatch = host[start:host.index('\n}', start) + 2]
code = r'''
#include "toern_app_api.h"
#include <cassert>
#include <string>
#include <vector>
bool touches[5] = {}, buttons[4] = {}, active = false;
bool playing = true;
ToernApp *registered = nullptr;
unsigned notes = 0, exits = 0, frames = 0;
int lastVoice = -1, lastRow = -1, lastVelocity = -1;
std::vector<std::string> labels;
std::vector<int> indicators;
bool toernRegisterApp(ToernApp *app) { registered = app; return true; }
ToernApp *toernActiveApp() { return active ? registered : nullptr; }
bool handleTouchFillChord(bool, bool) { return false; }
bool appReadTouch(int pad) { assert(pad >= 0 && pad < 5); return touches[pad]; }
bool appButtonHeld(int enc) { return buttons[enc]; }
bool appIsPlaying() { return playing; }
void appPause() { playing = false; }
void appSyncTouch(int pad, bool held) { assert(pad == 3 && held == touches[3]); }
int appVoicePitchRow(int voice) { assert(voice == 13); return 14; }
void appPlayVoice(int voice, int row, int velocity) {
  assert(active); ++notes; lastVoice = voice; lastRow = row; lastVelocity = velocity;
}
void appExitToApps() { ++exits; active = false; }
void appClearLeds() { labels.clear(); indicators.clear(); }
void appDrawText(const char *text, int, int, CRGB) { labels.push_back(text); }
void appDrawIndicator(char, char, int enc) { indicators.push_back(enc); }
void appShowLeds() { ++frames; }
DISPATCH
#include "apps/4demo/toern_app_4demo.ino"
void enter() { active = true; registered->onEnter(); }
void button(int state) { uint8_t states[4] = {0, 0, 0, (uint8_t)state}; registered->onButtons(states); }
int main() {
  assert(registered == &fourDemoApp);
  assert(std::string(registered->menuLabel) == "4Demo");
  assert(registered->flags & APP_FLAG_SHOW_IN_APPS_MENU);
  assert(registered->flags & APP_FLAG_OWN_TOUCH_PADS);
  assert(registered->flags & APP_FLAG_PAUSE_SEQUENCER);
  assert(!registered->onBackgroundLoop && !registered->onEditorLoop);
  // Inactive apps do not receive touch callbacks.
  touches[3] = true; assert(!toernAppHandleTouches()); assert(notes == 0);
  // Entry with a held pad must not trigger until a fresh press.
  enter(); assert(!playing); assert(toernAppHandleTouches()); assert(notes == 0);
  touches[3] = false; toernAppHandleTouches();
  for (int pad : {0, 1, 2, 4}) {
    touches[pad] = true; toernAppHandleTouches();
    touches[pad] = false; toernAppHandleTouches();
  }
  assert(notes == 0);
  touches[3] = true; toernAppHandleTouches();
  assert(notes == 1 && lastVoice == 13 && lastRow == 14 && lastVelocity == 127);
  for (int i = 0; i < 10; ++i) toernAppHandleTouches();
  assert(notes == 1);
  touches[3] = false; toernAppHandleTouches();
  touches[3] = true; toernAppHandleTouches(); assert(notes == 2);
  registered->onDraw();
  assert(frames == 1 && (labels == std::vector<std::string>{"4Demo", "13C4"}));
  assert(indicators == std::vector<int>{4});
  // Swallow the launcher press/release, then E4 exits into APPS.
  buttons[3] = true; button(1); assert(exits == 0);
  buttons[3] = false; button(9); assert(exits == 0);
  button(0); button(1); assert(exits == 1 && !active);
  touches[3] = false; assert(!toernAppHandleTouches());
  touches[3] = true; assert(!toernAppHandleTouches()); assert(notes == 2);
  enter(); toernAppHandleTouches(); assert(notes == 2);
  touches[3] = false; toernAppHandleTouches();
  touches[3] = true; toernAppHandleTouches(); assert(notes == 3);
  button(0); button(2); assert(exits == 2 && !active);
}
'''.replace('DISPATCH', dispatch)
with tempfile.TemporaryDirectory() as folder:
    tmp = Path(folder)
    (tmp / 'test.cpp').write_text(code)
    flags = ['-isystem', '/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1'] if sys.platform == 'darwin' else []
    subprocess.run(['c++', '-std=c++17', '-fsanitize=address,undefined', *flags,
                    '-I', str(root / '_debug/tests/fixtures/backing_track'),
                    '-I', str(root / 'platformio'), str(tmp / 'test.cpp'), '-o', str(tmp / 'test')], check=True)
    subprocess.run([str(tmp / 'test')], check=True)
print('PASS: 4Demo foreground-only touch 4, channel 13/C4, press edges, entry holds, single indicator and APPS exit.')
