"""Check the card schema and exercise the real grid button dispatcher on a host."""

import json
import subprocess
import sys
import tempfile
from pathlib import Path

root = Path(__file__).resolve().parents[2]
firmware = root / "platformio"
main = (firmware / "toern.ino").read_text()
dispatch = main[
    main.index("FLASHMEM static bool openFocusedFilter("):
    main.index("// UI button dispatch is not an audio")
]
copy_paste = main[main.index("static void editPageClipboard(bool paste) {"):main.index("void clearNoteChannel(")]
erase_start = main.index("    if ((currentMode == &draw || currentMode == &singleMode) && pressed[0] == true")
erase_down = main[erase_start:main.index("  } else if (!childLockEnabled)", erase_start)]
harness = r"""
#include <cassert>
#include <cstdio>
#include <initializer_list>
#include "src/toern_grid_config_reader.h"
#include "src/toern_grid_defaults.h"

#define FLASHMEM
using namespace toern_grid;
struct Mode {} draw, singleMode, filterMode, noteShift, menu;
Mode *currentMode = &draw;
struct {
  int currentChannel = 1, y = 2;
  unsigned edit = 1;
  int copyChannel = 0, shiftX = 0, shiftY = 0, shiftY1 = 0;
  bool activeCopy = false, singleMode = false;
} GLOB;
constexpr unsigned maxX = 1, maxY = 16;
constexpr int defaultVelocity = 127, NOTE_MIDI_PITCH_NONE = 255;
bool childLockEnabled, isNowPlaying, isRecording, preventPaintUnpaint;
bool imageMode, freshPaint, performanceView, fastRecordActive, copyCancelHeld[4];
bool paintMode, unpaintMode, pressed[4], deferredNotePress[4], e1NoteActionHeld;
constexpr int NUM_ENCODERS = 4;
int drawMode, copies, paints, erases, liveWrites, auditionRow;
bool previewBank;
struct { int channel, velocity, probability, condition, midiPitch; } note[3][17], tmp[2][17], original[3][17];
int lastPage = 2;
struct TestEncoder { void writeCounter(int32_t) {} } Encoder[4];
bool SMP_PATTERN_MODE;
bool ctrlPageActive() { return true; }
bool ctrlVolumeActive() { return true; }
void syncCtrlPageEncoderMax() {}
void refreshCtrlEncoderConfig() {}
void updateLastPage() { copies++; }
bool appViewingPerformance() { return performanceView; }
unsigned cursorNoteStep() { return 1; }
void paint() { paints++; note[1][GLOB.y].channel = GLOB.currentChannel; }
void unpaint() { erases++; note[1][GLOB.y].channel = 0; }
bool canPaintOverShadowed(unsigned, unsigned, unsigned) { return false; }
unsigned long playStartTime;
unsigned long clockNow = 1000;
int fxType, generated, undone, cleared, inputMonitoringState;
uint8_t oldButtons[4];
Config card;
const Config *active = &defaults;
namespace toern_grid { const Config &activeConfig() { return *active; } }
bool isSingleModeChannelAllowed(int voice) { return voice >= 1 && voice <= 8; }
bool subpatternPreviewVisible() { return previewBank; }
bool subpatternSelector = false;
bool subpatternOverlayVisible() { return false; }
bool isPaintableDrawRow(unsigned row) { return row >= 2 && row <= 15; }
bool isChildVoiceDisabled(int) { return false; }
int basePitchRowForChannel(int ch) { return ch + 1; }
void triggerCurrentVoiceAudition(int row) { auditionRow = row; }
bool placeLiveGridNote(uint8_t, uint8_t row, uint8_t, uint8_t, bool protectOther, bool) {
  assert(protectOther && row >= 1 && row <= 15);
  liveWrites++;
  return true;
}
bool was_buttons_0000(const uint8_t states[4]) { return snapshotIndex(states) == 0; }
void switchMode(Mode *next) { currentMode = next; }
void play(bool) { isNowPlaying = true; playStartTime = clockNow; }
void pause(bool) { isNowPlaying = false; }
unsigned long millis() { return clockNow; }
void drawRandoms() { generated++; }
void drawRandomsMultiPage() { generated++; }
bool undoLastGeneration() { undone++; return true; }
void deleteActiveCopy() { GLOB.activeCopy = false; }
void clearPage() { cleared++; }
bool fullMute;
bool fullMuteIsActive() { return fullMute; }
void fullMuteEnter() { if (!childLockEnabled) fullMute = true; }
void fullMuteExitRestore() { fullMute = false; }
enum class FullMuteView { AllMuted, Ch12, Custom, UnmuteAll };
void fullMuteToggleView(FullMuteView) {}
int readByte(void *file) {
  return fgetc(static_cast<FILE *>(file));
}
bool load(const char *path, Config &out) {
  FILE *file = fopen(path, "rb");
  assert(file);
  const bool valid = ConfigReader(readByte, file).parse(out);
  fclose(file);
  return valid;
}
"""
harness += "static void editPageClipboard(bool paste);\nvoid toggleCopyPaste();\n" + dispatch + copy_paste
harness += "void gridEraseDown() {\n" + erase_down + "}\n"
harness += r"""
bool sameBinding(const Binding &a, const Binding &b) {
  return a.action == b.action && a.selector == b.selector && a.modes == b.modes
      && a.fromIdle == b.fromIdle && a.row == b.row && a.cancelCopy == b.cancelCopy;
}
int main(int argc, char **argv) {
  assert(argc >= 5);
  Config fromJson{};
  assert(load(argv[1], fromJson));
  for (unsigned mode = 0; mode < gridModes; ++mode) {
    auto a = fromJson.turns[mode];
    auto b = defaults.turns[mode];
    assert(a.page == 2 && a.volume == 1 && a.fastFilter == 0);
    assert(a.page == b.page && a.volume == b.volume && a.micGain == b.micGain && a.lineGain == b.lineGain
        && a.fastFilter == b.fastFilter);
  }
  assert(fromJson.snapshotCount == defaults.snapshotCount && fromJson.fnCount == defaults.fnCount);
  for (int i = 0; i < defaults.snapshotCount; ++i) assert(sameBinding(fromJson.snapshots[i], defaults.snapshots[i]));
  for (int i = 0; i < defaults.fnCount; ++i) assert(sameBinding(fromJson.fn[i], defaults.fn[i]));

  const uint8_t e2Short[4] = {0, 1, 0, 0};
  assert(defaults.turns[0].inputGain(true) == 1 && defaults.turns[0].inputGain(false) == 1);
  GLOB.y = 1;
  for (int expected : {1, 2, 0}) {
    assert(dispatchGridButtons(e2Short, false));
    assert(inputMonitoringState == expected);
  }
  childLockEnabled = true;
  assert(!dispatchGridButtons(e2Short, false) && inputMonitoringState == 0);
  childLockEnabled = false;
  isRecording = true;
  assert(!dispatchGridButtons(e2Short, false) && inputMonitoringState == 0);
  isRecording = false;
  currentMode = &singleMode;
  assert(!dispatchGridButtons(e2Short, false) && inputMonitoringState == 0);
  currentMode = &draw;
  GLOB.y = 2;
  assert(!dispatchGridButtons(e2Short, false) && inputMonitoringState == 0);

  const uint8_t e2e3Hold[4] = {0, 2, 2, 0};
  assert(!dispatchGridButtons(e2e3Hold, false));
  drawMode = 0;
  const uint8_t copyCancelShort[4] = {1, 0, 0, 0};
  const uint8_t copyCancelRelease[4] = {9, 0, 0, 0};
  GLOB.activeCopy = true;
  copyCancelHeld[0] = hasCancelCopyRelease(defaults, false, GLOB.y, 0);
  pressed[0] = true;
  gridEraseDown();
  assert(!pressed[0] && erases == 0 && GLOB.activeCopy && copyCancelHeld[0]);
  assert(dispatchGridButtons(copyCancelRelease, false) && !GLOB.activeCopy);
  copyCancelHeld[0] = false;
  assert(!dispatchGridButtons(copyCancelShort, false));
  pressed[0] = true;
  gridEraseDown();
  assert(erases == 1);
  GLOB.activeCopy = true;
  assert(dispatchGridButtons(copyCancelShort, false) && !GLOB.activeCopy);

  const uint8_t e4Idle[4] = {0, 0, 0, 0};
  const uint8_t e4Short[4] = {0, 0, 0, 1};
  const uint8_t e4Long[4] = {0, 0, 0, 2};
  for (auto *grid : {&draw, &singleMode}) {
    currentMode = grid;
    for (int style : {0, 1}) {
      drawMode = style;
      for (bool img : {false, true}) {
        imageMode = img;
        GLOB.y = 16;
        const int before = copies;
        assert(!dispatchGridButtons(e4Idle, false));
        assert(!dispatchGridButtons(e4Long, false));
        assert(copies == before);
        assert(dispatchGridButtons(e4Short, false));
        assert(copies == before + 1 && paints == 0);
        performanceView = true;
        assert(dispatchGridButtons(e4Short, false));
        assert(copies == before + 1);
        performanceView = false;
        fastRecordActive = true;
        toggleCopyPaste(); // FN+T2 calls the same operation directly.
        assert(copies == before + 1);
        fastRecordActive = false;
      }
    }
  }
  GLOB.activeCopy = false;
  GLOB.edit = 2;
  note[2][2].channel = 3;
  assert(runGridAction({Action::PastePage}) && note[2][2].channel == 3);
  GLOB.edit = 1;
  GLOB.singleMode = false;
  note[1][2].channel = 1;
  assert(runGridAction({Action::CopyPage}) && GLOB.activeCopy);
  GLOB.edit = 2;
  assert(runGridAction({Action::PastePage}) && !GLOB.activeCopy && note[2][2].channel == 1);
  GLOB.edit = 1;

  imageMode = false;
  currentMode = &singleMode;
  GLOB.y = 16;
  assert(dispatchGridButtons(e2Short, false) && currentMode == &noteShift);
  currentMode = &draw;
  GLOB.y = 2;
  assert(!dispatchGridButtons(e4Short, false));
  childLockEnabled = true;
  assert(!openFocusedFilter() && currentMode == &draw);
  childLockEnabled = false;
  assert(openFocusedFilter() && currentMode == &filterMode);
  currentMode = &draw;

  const uint8_t e1Short[4] = {1, 0, 0, 0};
  const uint8_t e1Hold[4] = {2, 0, 0, 0};
  const uint8_t fnE1Short[4] = {4, 0, 0, 0};
  const uint8_t fnE1Long[4] = {3, 0, 0, 0};
  for (auto *grid : {&draw, &singleMode}) {
    currentMode = grid;
    for (unsigned row : {1u, 2u, 16u}) {
      GLOB.y = row;
      assert(!dispatchGridButtons(e1Short, false) && !fullMute);
      assert(!dispatchGridButtons(fnE1Long, true) && !fullMute);
      assert(dispatchGridButtons(fnE1Short, true) && fullMute);
      assert(dispatchGridButtons(fnE1Short, true) && !fullMute);
    }
  }
  childLockEnabled = true;
  assert(dispatchGridButtons(fnE1Short, true) && !fullMute);
  childLockEnabled = false;
  currentMode = &menu;
  assert(!dispatchGridButtons(fnE1Short, true) && !fullMute);
  currentMode = &draw;
  GLOB.y = 2;

  // DRAW = R opens and closes full mute with a plain E1 short click.
  // The dispatcher itself still leaves that click unused.
  drawMode = 0;
  assert(!handleFullMuteOverlayButtons(e1Short, false) && !fullMute);
  drawMode = 1;
  for (auto *grid : {&draw, &singleMode}) {
    currentMode = grid;
    for (unsigned row : {1u, 2u, 16u}) {
      GLOB.y = row;
      assert(handleFullMuteOverlayButtons(e1Short, false) && fullMute);
      assert(handleFullMuteOverlayButtons(e1Short, false) && !fullMute);
    }
  }
  currentMode = &draw;
  GLOB.y = 2;
  assert(!handleFullMuteOverlayButtons(e1Hold, false) && !fullMute);
  GLOB.activeCopy = true;
  assert(!handleFullMuteOverlayButtons(e1Short, false) && !fullMute && GLOB.activeCopy);
  GLOB.activeCopy = false;
  childLockEnabled = true;
  assert(handleFullMuteOverlayButtons(e1Short, false) && !fullMute);
  childLockEnabled = false;
  isRecording = true;
  assert(handleFullMuteOverlayButtons(e1Short, false) && !fullMute);
  isRecording = false;
  assert(dispatchGridButtons(fnE1Short, true) && fullMute);
  assert(handleFullMuteOverlayButtons(fnE1Short, true) && !fullMute);
  fullMute = true;
  const int paintsBeforeOverlay = paints;
  assert(handleFullMuteOverlayButtons(e4Short, false) && paints == paintsBeforeOverlay && fullMute);
  const uint8_t overlayE3Hold[4] = {0, 0, 2, 0};
  assert(handleFullMuteOverlayButtons(overlayE3Hold, false) && currentMode == &draw && fullMute);
  assert(handleFullMuteOverlayButtons(e1Short, false) && !fullMute);
  drawMode = 0;

  const uint8_t e3Hold[4] = {0, 0, 2, 0};
  oldButtons[0] = 2;
  assert(!dispatchGridButtons(e3Hold, false)); // Stock filter requires previous idle.
  oldButtons[0] = 0;
  assert(dispatchGridButtons(e3Hold, false) && currentMode == &filterMode);
  currentMode = &draw;
  assert(!dispatchGridButtons(e1Hold, false) && cleared == 0);
  GLOB.y = 16;
  assert(dispatchGridButtons(e1Hold, false) && cleared == 1);
  GLOB.y = 2;
  assert(load(argv[2], card));
  active = &card;
  currentMode = &draw;
  assert(!dispatchGridButtons(e3Hold, false) && currentMode == &draw);
  const uint8_t fnE4[4] = {0, 0, 0, 4};
  assert(dispatchGridButtons(fnE4, true) && currentMode == &filterMode);
  currentMode = &singleMode;
  assert(dispatchGridButtons(fnE4, true) && currentMode == &filterMode);
  currentMode = &menu;
  assert(!dispatchGridButtons(fnE4, true) && currentMode == &menu);
  const uint8_t setNoteFn[4] = {0, 0, 0, 3};
  const uint8_t eraseNoteFn[4] = {3, 0, 0, 0};
  const uint8_t recordNoteFn[4] = {0, 0, 4, 0};
  currentMode = &draw;
  GLOB.y = 3;
  const int editsBefore = erases;
  assert(dispatchGridButtons(setNoteFn, true) && note[1][3].channel == 1 && paints == 1);
  assert(dispatchGridButtons(setNoteFn, true) && paints == 1);
  assert(dispatchGridButtons(eraseNoteFn, true) && note[1][3].channel == 0 && erases == editsBefore + 1);
  assert(dispatchGridButtons(recordNoteFn, true) && liveWrites == 0);
  isNowPlaying = true;
  assert(dispatchGridButtons(recordNoteFn, true) && liveWrites == 1 && auditionRow == 2);
  currentMode = &singleMode;
  assert(dispatchGridButtons(recordNoteFn, true) && liveWrites == 2 && auditionRow == 3);
  previewBank = true;
  assert(dispatchGridButtons(recordNoteFn, true) && liveWrites == 2);
  previewBank = false;
  GLOB.y = 16;
  assert(dispatchGridButtons(eraseNoteFn, true) && erases == editsBefore + 1);
  assert(dispatchGridButtons(recordNoteFn, true) && liveWrites == 2);
  isNowPlaying = false;
  GLOB.y = 2;

  auto drawTurns = activeConfig().turns[0];
  auto singleTurns = activeConfig().turns[1];
  assert(drawTurns.page == 1 && drawTurns.micGain == 1 && drawTurns.lineGain == 1 && drawTurns.volume == 2);
  assert(singleTurns.page == 1 && singleTurns.volume == 2 && singleTurns.micGain < 0 && singleTurns.lineGain < 0);

  currentMode = &draw;
  const uint8_t playButton[4] = {0, 0, 1, 0};
  assert(dispatchGridButtons(playButton, false) && isNowPlaying);
  clockNow += 100;
  assert(dispatchGridButtons(playButton, false) && isNowPlaying);
  clockNow += 101;
  assert(dispatchGridButtons(playButton, false) && !isNowPlaying);

  currentMode = &singleMode;
  const uint8_t fnLong[4] = {0, 3, 0, 0};
  assert(dispatchGridButtons(fnLong, true) && generated == 1);
  const uint8_t fnShort[4] = {0, 4, 0, 0};
  assert(dispatchGridButtons(fnShort, true) && undone == 1);

  Config releaseConfig{};
  assert(load(argv[3], releaseConfig));
  active = &releaseConfig;
  assert(releaseConfig.turns[0].micGain == 1 && releaseConfig.turns[0].lineGain == 2);
  assert(releaseConfig.turns[0].fastFilter == 0);  // Legacy file without this role.
  assert(releaseConfig.turns[0].page == 2 && releaseConfig.turns[0].volume == 1);
  assert(hasCancelCopyRelease(releaseConfig, false, 1, 0));
  assert(feedbackButtons(releaseConfig, false, 16).copyOrPaste == 3);
  assert(feedbackButtons(releaseConfig, true, 16).noteShift == 1);
  assert(releaseConfig.turns[1].fastFilter == -1); // Explicit opt-out.
  const uint8_t e4Release[4] = {0, 0, 0, 9};
  currentMode = &draw;
  GLOB.y = 1;
  assert(!dispatchGridButtons(e2Short, false) && inputMonitoringState == 0);
  assert(dispatchGridButtons(e4Short, false) && inputMonitoringState == 1);
  assert(!dispatchGridButtons(e4Release, false) && currentMode == &draw);
  currentMode = &singleMode;
  assert(dispatchGridButtons(e4Release, false) && currentMode == &filterMode);
  currentMode = &draw;
  assert(defersNotePress(releaseConfig, false, 2, 0));
  assert(!defersNotePress(releaseConfig, true, 2, 0));
  assert(!defersNotePress(releaseConfig, false, 3, 0));
  deferredNotePress[0] = true;
  preventPaintUnpaint = false;
  pressed[0] = true;
  const int before = erases;
  gridEraseDown();
  assert(!pressed[0] && erases == before);
  GLOB.y = 2;
  assert(dispatchGridButtons(e1Short, false) && erases == before + 1 && !deferredNotePress[0]);
  assert(!dispatchGridButtons(e2e3Hold, false)); // Retired rule is ignored on old cards.

  for (int i = 4; i < argc; ++i) {
    Config rejected{};
    assert(!load(argv[i], rejected));
  }
}
"""

with tempfile.TemporaryDirectory(prefix="toern-grid-config-") as directory:
    work = Path(directory)
    source = work / "test.cpp"
    binary = work / "test"
    source.write_text(harness)
    sdk = Path("/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1")
    flags = ["-isystem", str(sdk)] if sys.platform == "darwin" and sdk.is_dir() else []
    subprocess.run(["c++", "-std=c++17", *flags, "-I", str(firmware), str(source), "-o", str(binary)], check=True)
    defaults_path = firmware / "controls_defaults.json"
    stock = defaults_path.read_text()
    release_example = json.loads(stock)
    release_example["snapshots"]["0001"] = release_example["snapshots"]["0100"][:1]
    release_example["release_snapshots"]["9000"] = []
    release_example["snapshots"]["0100"] = []
    release_example["release_snapshots"]["0009"] = [{"action": "open_filter", "mode": "SINGLE"}]
    release_example["snapshots"]["1000"] = [{"action": "delete_note", "mode": "DRAW", "row": 2}]
    release_example["snapshots"]["0220"] = [{"action": "open_bpm"}]
    legacy_draw = release_example["turns"]["DRAW"]
    legacy_single = release_example["turns"]["SINGLE"]
    legacy_draw["line_gain"] = "E3"
    del legacy_draw["fast_filter"]
    legacy_single["fast_filter"] = "OFF"
    release_example["turns"] = {
        "DRAW": {
            "PAGE": {"page": "E2", "fast_filter": "E3"},
            "VOLUME": {"voice_volume": "E2", "mic_gain": "E2"},
            "V+PAGE": legacy_draw,
        },
        "SINGLE": {
            "PAGE": {"page": "E2"},
            "VOLUME": {"voice_volume": "E2"},
            "V+PAGE": legacy_single,
        },
    }
    # The version can appear after the turn definitions.
    del release_example["format_version"]
    release_example["format_version"] = 4
    release_path = work / "release.json"
    release_path.write_text(json.dumps(release_example))
    invalid = [
        stock.replace('"0020"', '"0010"'),
        stock.replace('"0021": [],', ''),
        stock.replace('"0021": [],', '"0029": [],'),
        stock.replace('"page": "E3"', '"page": "E2"'),
        stock.replace('"open_filter"', '"unsupported"'),
        stock.replace('"from_idle": true', '"from_idle": t r u e'),
        stock.replace('"format_version": 6', '"format_version": 3'),
        stock.replace('"format_version": 6', '"format_version": 4'),
        json.dumps({**release_example, "format_version": 5}),
        stock[:-3],
        stock + "x",
    ]
    paths = []
    for index, content in enumerate(invalid):
        file = work / f"bad-{index}.json"
        file.write_text(content)
        paths.append(str(file))
    subprocess.run(
        [str(binary), str(defaults_path), str(root / "docs/plans/controls-example.json"), str(release_path), *paths],
        check=True,
    )

screens = (root / "tools/sim/src/firmware/screens.js").read_text()
assert "if (!s.fullMute) drawCursor(matrix, s, now);" in screens
assert "&& !fullMuteIsActive()) {\n    drawCursor();" in main
assert "else if (volumeEncoder >= 0 && (currentMode == &draw || currentMode == &singleMode) && fullMuteIsActive())" in main
assert "not change channel volume or input gain, unmute the voice, or show the bar." in main
assert "if (freshStatus & (1u << volumeEncoder)) (void)Encoder[volumeEncoder].readStatus();" in main

print("PASS: grid defaults, legacy migration, clipboard/Note Shift bindings, shared filter entry, copy cancel priority, retired BPM shortcut, remappable monitoring cycle, FN+E1 filter, DRAW=R full mute click, overlay click swallow, E2/E3 swap, scoped release and off-grid ownership")
