"""Check the mixer MIDI protocol and transient solo masks."""
from pathlib import Path
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[2] / 'platformio'
controller = (root / 'toern_app_controller.ino').read_text()
solo = controller[controller.index('static bool mixerSoloExcludes('):
                  controller.index('FLASHMEM void appMixerSetVolume(')]
navigation = controller[controller.index('static void stepFilterPage(int delta);'):
                        controller.index('FLASHMEM void appMixerSetRecordHeld(')]
filter_ui = (root / 'toern_filterUI.ino').read_text()
filter_page = filter_ui[filter_ui.index('FLASHMEM static void stepFilterPage('):
                        filter_ui.index('extern bool readTouch2Pressed(void);')]
source = r'''
#include <cassert>
#include <initializer_list>
#include "apps/smcmix/smcmix_midi.h"
using namespace smcmix;

#define FLASHMEM
static constexpr unsigned maxY = 15;
static volatile uint8_t mixerSoloMask = 0;
int stopped[maxY];
void stopMutedVoiceAudio(int ch) { ++stopped[ch]; }

SOLO_CODE

struct Mode {} draw, singleMode, filterMode, menu;
Mode *currentMode = &draw;
constexpr unsigned NUM_CHANNELS = 9;
uint8_t filterPage[NUM_CHANNELS] = {};
const uint8_t filterPageCount[NUM_CHANNELS] = {0, 4, 4, 4, 4, 4, 4, 4, 4};
struct { unsigned currentChannel = 1, y = 2; } GLOB;
bool childLockEnabled = false, fastRecordActive = false, isRecording = false;
bool menuEnteredFromSingleMode = false, filterDrawActive = true;
unsigned filterDrawEndTime = 500;
int turned = -1, movedX = 0, movedY = 0, initializedPage = -1, colorRefreshes = 0;
int queuedEncoder = -1, queuedDelta = 0, menuExits = 0, buttonPulses = 0;
bool toernAppPausesSequencer() { return false; }
bool isChildVoiceDisabled(unsigned) { return false; }
void switchMode(Mode *target) { currentMode = target; }
void turnVoiceFastFilter(int ch, int) { turned = ch; }
void appMixerQueueEncoderTurn(int encoder, int delta) {
  queuedEncoder = encoder;
  queuedDelta = delta;
}
bool appControllerInDrawMode() { return currentMode == &draw || currentMode == &singleMode; }
void appControllerNudgeCursor(int x, int y) { movedX = x; movedY = y; }
void appOpenFilterScreen(unsigned ch) {
  GLOB.currentChannel = ch;
  switchMode(&filterMode);
}
void exitActiveSubmenuToParentPage() { ++menuExits; }
void appInjectPanelButtons(unsigned mask) { if (mask == 8) ++buttonPulses; }
void initSliders(uint8_t page, uint8_t) { initializedPage = page; }
void updateFilterEncoderColors() { ++colorRefreshes; }

NAVIGATION_CODE
FILTER_PAGE_CODE

int main() {
  for (uint8_t strip = 0; strip < 8; ++strip) {
    const uint8_t voice = strip + 1;
    const auto minimum = decode(0, 0xE0, voice, 0, 0);
    const auto center = decode(0, 0xE0, voice, 0, 64);
    const auto maximum = decode(0, 0xE0, voice, 127, 127);
    assert(minimum.action == Action::Volume && minimum.voice == voice && minimum.value == 0);
    assert(center.action == Action::Volume && center.voice == voice && center.value == 8);
    assert(maximum.action == Action::Volume && maximum.voice == voice && maximum.value == 16);
    const auto right = decode(0, 0xB0, 1, 0x10 + strip, 0x03);
    const auto left = decode(0, 0xB0, 1, 0x10 + strip, 0x42);
    assert(right.action == Action::Turn && right.voice == voice && right.value == 3);
    assert(left.action == Action::Turn && left.voice == voice && left.value == -2);
    const auto mute = decode(0, 0x90, 1, 0x10 + strip, 127);
    const auto solo = decode(0, 0x90, 1, 0x18 + strip, 127);
    assert(mute.action == Action::Mute && mute.voice == voice);
    assert(solo.action == Action::Solo && solo.voice == voice);
    const auto filter = decode(0, 0x90, 1, strip, 127);
    assert(filter.action == Action::Filter && filter.voice == voice);
    assert(decode(0, 0x90, 1, 0x08 + strip, 127).action == Action::None);
    assert(decode(0, 0x80, 1, strip, 0).action == Action::None);
    assert(decode(0, 0x80, 1, 0x10 + strip, 64).action == Action::None);
    assert(decode(0, 0x90, 1, 0x18 + strip, 0).action == Action::None);
  }

  assert(decode(0, 0x90, 1, 0x2E, 127).action == Action::Back);
  assert(decode(0, 0x90, 1, 0x2F, 127).action == Action::Confirm);
  assert(decode(0, 0x90, 1, 0x5B, 127).action == Action::FnHold);
  assert(decode(0, 0x90, 1, 0x5C, 127).action == Action::Menu);
  for (uint8_t note = 0x60; note <= 0x63; ++note) {
    const auto arrow = decode(0, 0x90, 1, note, 127);
    assert(arrow.action == (note <= 0x61 ? Action::CursorY : Action::CursorX));
    assert(arrow.value == (note == 0x61 || note == 0x62 ? -1 : 1));
  }
  assert(decode(0, 0x90, 1, 0x5D, 127).action == Action::Pause);
  assert(decode(0, 0x90, 1, 0x5E, 127).action == Action::Play);
  assert(decode(0, 0x90, 1, 0x5E, 0).action == Action::None);
  assert(decode(1, 0x90, 1, 0x5E, 127).action == Action::None);
  assert(decode(0, 0x90, 2, 0x5E, 127).action == Action::None);
  assert(decode(0, 0xE0, 9, 127, 127).action == Action::None);
  assert(decode(0, 0xB0, 1, 0x10, 0x40).action == Action::None);

  for (uint8_t number : {0x46, 0x5B, 0x5F}) {
    const auto press = decode(0, 0x90, 1, number, 127);
    const auto zero = decode(0, 0x90, 1, number, 0);
    const auto release = decode(0, 0x80, 1, number, 64);
    const auto expected = number == 0x5F ? Action::RecHold : Action::FnHold;
    assert(press.action == expected && press.value == 1);
    assert(zero.action == expected && zero.value == 0);
    assert(release.action == expected && release.value == 0);
  }

  appMixerSetSoloMask(1u << 7);
  assert(!appMixerSoloExcludes(8) && !appMixerSoloExcludes(0));
  assert(appMixerSoloExcludes(1) && appMixerSoloExcludes(11));
  assert(stopped[8] == 0 && stopped[1] == 1 && stopped[11] == 1);
  appMixerSetSoloMask((1u << 7) | 1);
  assert(!appMixerSoloExcludes(1) && !appMixerSoloExcludes(8));
  assert(stopped[11] == 1);
  appMixerSetSoloMask(1);
  assert(appMixerSoloExcludes(8) && stopped[8] == 1);
  appMixerSetSoloMask(0);
  for (unsigned ch = 1; ch < maxY; ++ch) assert(!appMixerSoloExcludes(ch));

  assert(appMixerMoveCursor(0, 1) && movedY == 1 && movedX == 0);
  assert(appMixerMoveCursor(-1, 0) && movedX == -1 && movedY == 0);
  assert(!appMixerTurnEncoder(7, 1) && turned == 7);
  appMixerOpenVoiceFilter(8);
  assert(appMixerFilterVoice() == 8);
  assert(appMixerMoveCursor(-1, 0));
  assert(initializedPage == 3 && filterPage[8] == 3 && filterPage[1] == 0);
  assert(!filterDrawActive && filterDrawEndTime == 0 && colorRefreshes == 1);
  assert(appMixerTurnEncoder(4, 1) && filterPage[8] == 0 && colorRefreshes == 2);
  assert(!appMixerMoveCursor(0, 1) && movedY == 0);
  assert(!appMixerTurnEncoder(3, 1) && turned == 7);
  for (unsigned knob = 5; knob <= 8; ++knob) {
    assert(appMixerTurnEncoder(knob, -2) && queuedEncoder == int(knob - 5) && queuedDelta == -2);
  }
  filterPage[2] = 2;
  appMixerOpenVoiceFilter(2);
  assert(initializedPage == 2 && colorRefreshes == 3 && GLOB.y == 3 && appMixerFilterVoice() == 2);
  appMixerOpenMenu();
  assert(appMixerMenuOpen() && !appMixerFilterVoice());
  assert(appMixerTurnEncoder(4, 1) && queuedEncoder == 3 && queuedDelta == 1);
  assert(appMixerMoveCursor(0, 1) && queuedEncoder == 3 && queuedDelta == -1);
  appMixerConfirmMenu();
  assert(buttonPulses == 1);
  appMixerBackToDraw();
  assert(currentMode == &draw && menuExits == 1);
  appMixerConfirmMenu();
  assert(buttonPulses == 1);
}
'''
with tempfile.TemporaryDirectory() as folder:
    cpp = Path(folder) / 'smcmix.cpp'
    binary = Path(folder) / 'smcmix'
    cpp.write_text(source.replace('SOLO_CODE', solo).replace('NAVIGATION_CODE', navigation)
                   .replace('FILTER_PAGE_CODE', filter_page))
    cmd = ['c++', '-std=c++17', '-Wall', '-Wextra', '-I', str(root)]
    if sys.platform == 'darwin':
        sdk = subprocess.check_output(['xcrun', '--show-sdk-path'], text=True).strip()
        cmd += ['-isystem', str(Path(sdk) / 'usr/include/c++/v1')]
    subprocess.run(cmd + [str(cpp), '-o', str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
print('PASS: all eight strips, transport, solo, editor navigation and filter page wrapping.')
