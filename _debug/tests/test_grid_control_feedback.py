"""Verify that grid RGB and meter locations use the same encoder assignments as input."""

import subprocess
import sys
import tempfile
from pathlib import Path

firmware = Path(__file__).resolve().parents[2] / "platformio"
ui = (firmware / "toern_ui.ino").read_text()


def section(start, end):
    offset = ui.index(start)
    return ui[offset:ui.index(end, offset)]


harness = r"""
#include <algorithm>
#include <cassert>
#include "src/toern_grid_defaults.h"

#define FLASHMEM
using std::max;
constexpr int NUM_ENCODERS = 4;
struct CRGB {
  int r, g, b;
  CRGB(int red, int green, int blue) : r(red), g(green), b(blue) {}
  static const CRGB Black;
};
const CRGB CRGB::Black(0, 0, 0);
struct CHSV : CRGB { using CRGB::CRGB; };
uint32_t CRGBToUint32(CRGB color) {
  return (uint32_t(color.r) << 16) | (uint32_t(color.g) << 8) | uint32_t(color.b);
}
CRGB getIndicatorColor(char code) {
  switch (code) {
    case 'W': return {255, 255, 255};
    case 'M': return {255, 0, 255};
    case 'X': return {0, 0, 255};
    case 'G': return {0, 255, 0};
    case 'P': return {50, 0, 50};
    case 'C': return {0, 255, 255};
    case 'Y': return {255, 255, 0};
    case 'R': return {255, 0, 0};
    default: return {255, 255, 255};
  }
}
struct EncoderStub {
  uint32_t rgb = 0;
  unsigned writes = 0;
  void writeRGBCode(uint32_t color) { rgb = color; ++writes; }
};
EncoderStub Encoder[NUM_ENCODERS];
struct Mode { uint32_t knobcolor[4] = {0, 0, 0x00ff00, 0}; } draw, singleMode;
Mode *currentMode = &draw;
struct { int currentChannel = 1; int y = 2; bool activeCopy = false; } GLOB;
CRGB col[] = {{0, 0, 0}, {2, 4, 8}};
const int maxX = 16;
int beatForUI = 1;
int drawMode = 0;
int recMode = 1;
int inputMonitoringState = 1;
bool externalOneBlinkActive, isNowPlaying, fnHeld, muteModeActive;
bool inputGainOverlayActive, ctrlVolumeOverlayActive;
bool subpatternsEnabled, subpatternSelector;
unsigned long millis() { return 100; }
unsigned long inputGainOverlayUntil, ctrlVolumeOverlayUntil;
bool i2cAllowed = true;
int hintMask, firstMeterX, lastMeterX;
char indicatorColors[5]{};
bool muteModeRingsDirty;
bool fullMuteIsActive() { return false; }
bool childLockEnabled, isRecording, imageMode;
bool sampleReady = true;
bool canTurnSampleDirection() { return sampleReady; }
bool canEditPageClipboard() { return true; }
bool canEditGridNote() { return GLOB.y >= 2 && GLOB.y <= 15; }
bool encoderI2cWritesAllowed() { return i2cAllowed; }
bool toernI2cReady() { return true; }
uint32_t toernI2cErrors() { return 0; }
uint32_t toernI2cSkipped() { return 0; }
bool isVolumeVoiceChannel(int) { return true; }
bool appPerformanceActive() { return false; }
int appPerformanceVolume(int) { return 16; }
int editVoiceVolume(int) { return 16; }
void drawIndicator(char, char color, int encoder, bool = false, bool = false) {
  indicatorColors[encoder] = color;
  if (encoder > 0) hintMask |= 1 << (encoder - 1);
}
void getIndicatorXPositions(int encoder, int &x1, int &x2, int &x3) {
  x1 = encoder * 4 - 3;
  x2 = x1 + 1;
  x3 = x1 + 2;
}
void light(int x, int, CRGB) {
  firstMeterX = std::min(firstMeterX, x);
  lastMeterX = std::max(lastMeterX, x);
}
int constrain(int value, int lo, int hi) { return std::clamp(value, lo, hi); }
float mapf(float value, float lo, float hi, float loOut, float hiOut) {
  return loOut + (hiOut - loOut) * (value - lo) / (hi - lo);
}
"""
main = (firmware / "toern.ino").read_text()
harness += main[main.index("static int gridFnFastFilterEncoder("):main.index("static bool fnEncoder2Held();")]
harness += section("static uint32_t gridEncoderRgb", "FLASHMEM void drawFullMuteIndicators")
harness += section("FLASHMEM static void drawGridControlFeedback", "FLASHMEM void drawStatus")
harness += section("FLASHMEM void drawCtrlVolumeOverlay", "FLASHMEM void drawChannelNrOverlay")
normalize_start = ui.index("CRGB normalizeToMaxBrightness(")
normalize_end = ui.index("\n}", normalize_start) + 2
solo_start = main.index("  drawIndicator('L', 'W', 0);", main.index("FLASHMEM void switchSubPattern() {"))
solo_end = main.index("  // Draw fast-filter overlay", solo_start)
harness += ui[normalize_start:normalize_end] + "\n"
harness += "void soloFeedback() {\n" + main[solo_start:solo_end] + "}\n"
harness += r"""
int main() {
  muteModeRingsDirty = true;
  soloFeedback();
  assert(Encoder[3].rgb == 0xff00ff && indicatorColors[4] == 'P');
  assert(Encoder[2].rgb == 0 && indicatorColors[3] == 0);
  fnHeld = true;
  soloFeedback();
  assert(Encoder[3].rgb == 0x00ff00 && indicatorColors[4] == 'G');
  assert(Encoder[2].rgb == 0 && indicatorColors[3] == 0);
  const auto soloWrites = Encoder[3].writes;
  soloFeedback();
  assert(Encoder[3].writes == soloWrites);
  fnHeld = false;

  auto turns = toern_grid::defaults.turns[0];
  auto buttons = toern_grid::feedbackButtons(toern_grid::defaults, false, 2);
  assert(turns.page == 2 && turns.volume == 1 && turns.micGain == 1 && turns.lineGain == 1);
  drawGridControlFeedback(turns, buttons);
  assert(Encoder[1].rgb == 0xff0400);  // Full volume saturates the red channel.
  const auto writes = Encoder[1].writes;
  drawGridControlFeedback(turns, buttons);
  assert(Encoder[1].writes == writes);

  assert(Encoder[2].rgb == 0);
  fnHeld = true;
  buttons = toern_grid::feedbackButtons(toern_grid::defaults, false, 2, true);
  drawGridControlFeedback(turns, buttons);
  assert(Encoder[0].rgb == 0x00ff00 && Encoder[2].rgb == 0);
  assert(indicatorColors[1] == 'W'); // FN+E1 press still offers Full Mute.
  assert(Encoder[3].rgb == 0x00ffff && indicatorColors[4] == 'C');
  sampleReady = false;
  drawGridControlFeedback(turns, buttons);
  assert(Encoder[3].rgb != 0x00ffff);
  sampleReady = true;
  subpatternSelector = true;
  drawGridControlFeedback(turns, buttons);
  assert(Encoder[2].rgb == 0);
  subpatternSelector = fnHeld = false;
  buttons = toern_grid::feedbackButtons(toern_grid::defaults, false, 2);
  drawGridControlFeedback(turns, buttons);

  GLOB.activeCopy = true;
  drawGridControlFeedback(turns, buttons);
  assert(Encoder[3].rgb == 0 && Encoder[0].rgb == 0x0000ff);
  GLOB.y = 16;
  drawGridControlFeedback(turns, toern_grid::feedbackButtons(toern_grid::defaults, false, 16));
  assert(Encoder[3].rgb == 0x00ff00);
  toern_grid::Config custom{};
  custom.snapshots[custom.snapshotCount++] = {toern_grid::Action::PastePage, 3, 3, false, 16};
  drawGridControlFeedback(turns, toern_grid::feedbackButtons(custom, false, 16));
  assert(Encoder[2].rgb == 0x00ff00 && Encoder[3].rgb == 0);
  GLOB.activeCopy = false;
  GLOB.y = 2;
  drawGridControlFeedback(turns, buttons);

  const auto writesBeforeSwap = Encoder[1].writes;
  std::swap(turns.page, turns.volume);
  buttons.transport = 0;
  isNowPlaying = true;
  i2cAllowed = false;
  drawGridControlFeedback(turns, buttons);
  assert(Encoder[1].writes == writesBeforeSwap);
  i2cAllowed = true;
  drawGridControlFeedback(turns, buttons);
  assert(Encoder[0].rgb == 0xff0000 && Encoder[2].rgb == 0xff0400);
  assert(Encoder[1].rgb == 0);
  firstMeterX = 99;
  lastMeterX = 0;
  drawCtrlVolumeOverlay(16, turns.volume);
  assert(firstMeterX == 10 && lastMeterX == 11);

  buttons.transport = 2;
  drawGridControlFeedback(turns, buttons);
  assert(Encoder[2].rgb == 0xff0000);
  ctrlVolumeOverlayActive = true;
  ctrlVolumeOverlayUntil = 150;
  drawGridControlFeedback(turns, buttons);
  assert(Encoder[2].rgb == 0xff0400);
  ctrlVolumeOverlayUntil = 90;
  drawGridControlFeedback(turns, buttons);
  assert(Encoder[2].rgb == 0xff0000);
  buttons.transport = 0;

  GLOB.y = 1;
  drawGridControlFeedback(turns, buttons);
  assert(Encoder[1].rgb == 0x370000 && Encoder[2].rgb == 0);
  recMode = -1;
  drawGridControlFeedback(turns, buttons);
  assert(Encoder[1].rgb == 0x000037);
  firstMeterX = 99;
  lastMeterX = 0;
  drawInputGainOverlay(15, 15, turns.lineGain);
  assert(firstMeterX == 6 && lastMeterX == 7);

  fnHeld = true;
  buttons.fnGenerate = 3;
  buttons.fnUndo = 3;
  drawGridControlFeedback(turns, buttons);
  assert((hintMask & (1 << 3)) && Encoder[3].rgb == 0x00ffff);
  fnHeld = false;
  buttons.fnGenerate = buttons.fnUndo = -1;
  drawGridControlFeedback(turns, buttons);
  assert(Encoder[3].rgb == 0x020408);
  uint8_t pressed[4] = {1, 0, 0, 0};
  assert(toern_grid::exactButton(pressed, buttons.transport, 1));
  pressed[2] = 2;
  assert(!toern_grid::exactButton(pressed, buttons.transport, 1));
}
"""

with tempfile.TemporaryDirectory(prefix="toern-grid-feedback-") as directory:
    source = Path(directory) / "feedback.cpp"
    executable = Path(directory) / "feedback"
    source.write_text(harness)
    sdk = Path("/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1")
    flags = ["-isystem", str(sdk)] if sys.platform == "darwin" and sdk.is_dir() else []
    subprocess.run(
        ["c++", "-std=c++17", *flags, "-I", str(firmware), str(source), "-o", str(executable)],
        check=True,
    )
    subprocess.run([executable], check=True)

print("PASS: grid binding feedback and matching solo matrix/ring colors on E4")
