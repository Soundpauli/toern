"""FIREWORK launches straight and curved rockets and bangs a sample on each burst."""
from pathlib import Path
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[2]
engine = root / "platformio/apps/firework/firework_engine.ino.h"
app = (root / "platformio/apps/firework/toern_app_firework.ino").read_text()
assert "FIREWORK" in app
assert "appTriggerVoice" in app
assert "fireworkBang" in engine.read_text()
assert "RefreshTime = kFireworkRefreshMs" in app
assert "RefreshTime = kUiRefreshMs" in app
assert "kFireworkRefreshMs = 15" in app
assert "fwSplat" in engine.read_text()
assert "appStartScratchRecord" in app
assert "appChopScratchToVoices" in app
assert "appScratchRecordActive()" in app
record = (root / "platformio/toern_record.ino").read_text()
assert "FASTREC_MAX_SAMPLES / 2" in record
assert "samplePolyStopAll(ch)" in record
assert "setInputMonitorGain(0.0)" in record
chop = root / "platformio/apps/firework/firework_chop.h"

code = r'''
#include <cassert>
#include <cstdint>
#include <cstdio>
#include "firework_engine.ino.h"

static uint32_t rng = 1;
static int bangs = 0;
static int lastVoice = 0;
static int plots = 0;
static int outside = 0;

int fireworkRandom(int limit) {
  rng = rng * 1664525u + 1013904223u;
  if (limit <= 1) return 0;
  return (int)(rng % (uint32_t)limit);
}
void fireworkPlot(int x, int y, uint8_t, uint8_t, uint8_t) {
  plots++;
  if (x < 1 || y < 1 || x > 32 || y > 16) outside++;
}
void fireworkBang(int voice, int velocity) {
  assert(voice >= 1 && voice <= 8);
  assert(velocity >= 1 && velocity <= 127);
  bangs++;
  lastVoice = voice;
}

int main() {
  fireworkSetMatrix(32, 16);
  fireworkSetControls(16, 3);
  fireworkReset();
  int sawLeft = 0, sawRight = 0, sawMid = 0;
  int sawRing = 0, sawSpokes = 0;
  int maxTogether = 0;
  for (int frame = 0; frame < 480; ++frame) {
    fireworkTick();
    fireworkDraw();
    const int together = fwActiveRockets();
    if (together > maxTogether) maxTogether = together;
    if (fwLastOrigin == 0) sawLeft = 1;
    if (fwLastOrigin == 1) sawRight = 1;
    if (fwLastOrigin == 2) sawMid = 1;
    for (int i = 0; i < FW_BURSTS; ++i) {
      if (!fwBursts[i].active) continue;
      if (fwBursts[i].spokes) sawSpokes = 1;
      else sawRing = 1;
    }
  }
  assert(sawRing && sawSpokes);
  assert(sawLeft && sawRight && sawMid);
  assert(fwStraightLaunches > 0 && fwCurvedLaunches > 0);
  for (int i = 0; i < FW_ROCKETS; ++i) {
    if (!fwRockets[i].active || fwRockets[i].curved) continue;
    assert(fwRockets[i].vx == 0 && fwRockets[i].curve == 0);
  }
  assert(maxTogether >= 2 && maxTogether <= FW_ACTIVE_CAP);
  for (int i = 0; i < FW_ROCKETS; ++i) {
    if (!fwRockets[i].active || !fwRockets[i].curved) continue;
    assert(fwRockets[i].vx >= -5 && fwRockets[i].vx <= 5);
  }
  assert(fwExplosions > 8);
  assert(bangs == (int)fwExplosions);
  assert(fwClipped > 0 && fwClipped < fwExplosions);
  assert(plots > 0 && outside == 0);
  // Re-run drawing checks against live bursts: contained rings stay on the matrix.
  for (int frame = 0; frame < 80; ++frame) {
    fireworkTick();
    for (int i = 0; i < FW_BURSTS; ++i) {
      if (!fwBursts[i].active || fwBursts[i].clipped) continue;
      const int cx = fwCell(fwBursts[i].cx);
      const int cy = fwCell(fwBursts[i].cy);
      const int reach = fwBursts[i].reach;
      assert(cx - reach >= 1 && cx + reach <= 32);
      assert(cy - reach >= 1 && cy + reach <= 16);
    }
    fireworkDraw();
  }
  assert(outside == 0);
  assert(lastVoice >= 1 && lastVoice <= 8);
  // A contained burst stays inside; a clipped burst is allowed to aim at an edge.
  int contained = 0, edge = 0;
  for (int i = 0; i < FW_BURSTS; ++i) {
    if (!fwBursts[i].active) continue;
    const int cx = fwCell(fwBursts[i].cx);
    const int cy = fwCell(fwBursts[i].cy);
    if (!fwBursts[i].clipped) {
      assert(cx - fwBursts[i].reach >= 1);
      assert(cx + fwBursts[i].reach <= 32);
      assert(cy - fwBursts[i].reach >= 1);
      assert(cy + fwBursts[i].reach <= 16);
      contained++;
    } else {
      edge++;
    }
  }
  (void)contained;
  (void)edge;
  // A full burst opens as a round ring. The square corners stay dark.
  fireworkReset();
  fwBursts[0].active = 1;
  fwBursts[0].clipped = 0;
  fwBursts[0].cx = 16 * FW_SCALE;
  fwBursts[0].cy = 8 * FW_SCALE;
  fwBursts[0].hue = 20;
  fwBursts[0].age = 12;
  fwBursts[0].reach = 6;
  fwBursts[0].spokes = 0;
  fireworkDraw();
  auto level = [](int x, int y) {
    return (int)fwPix[y][x][0] + fwPix[y][x][1] + fwPix[y][x][2];
  };
  assert(level(22, 8) > 40);
  assert(level(10, 8) > 40);
  assert(level(16, 14) > 40);
  assert(level(16, 2) > 40);
  assert(level(22, 14) < 24);
  assert(level(10, 2) < 24);
  assert(level(22, 2) < 24);
  assert(level(10, 14) < 24);
  int lit = 0;
  int far = 0;
  for (int y = 1; y <= 16; ++y) {
    for (int x = 1; x <= 32; ++x) {
      if (level(x, y) <= 12) continue;
      lit++;
      const int dx = x - 16;
      const int dy = y - 8;
      if (dx * dx + dy * dy > 8 * 8) far++;
    }
  }
  assert(lit > 20 && lit < 110);
  assert(far == 0);
  const int young = level(22, 8);
  fwBursts[0].age = 20;
  fireworkDraw();
  assert(level(26, 8) > 12);
  assert(level(26, 8) < young);
  // Spokes stay on their rays and leave the gaps between them dark.
  fwBursts[0].age = 12;
  fwBursts[0].spokes = 1;
  fireworkDraw();
  assert(level(22, 8) > 40);
  assert(level(20, 12) > 20);
  assert(level(22, 11) < 24);
  // 2027 stays hidden after reset, then draws as white digits with a red halo.
  assert(fwYearAge == 0);
  fwBursts[0].active = 0;
  fwYearAge = 40;
  fwYearX = 4;
  fwYearY = 6;
  fireworkDraw();
  int white = 0, red = 0;
  for (int y = 1; y <= 16; ++y) {
    for (int x = 1; x <= 32; ++x) {
      if (fwPix[y][x][0] > 180 && fwPix[y][x][1] > 180 && fwPix[y][x][2] > 180) white++;
      else if (fwPix[y][x][0] > 40 && fwPix[y][x][1] == 0 && fwPix[y][x][2] == 0) red++;
    }
  }
  assert(white > 12 && red > 12);
  puts("PASS");
  return 0;
}
'''

with tempfile.TemporaryDirectory() as tmp:
    src = Path(tmp) / "firework.cpp"
    exe = Path(tmp) / "firework"
    src.write_text(code)
    flags = ["-isystem", "/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1"] if sys.platform == "darwin" else []
    subprocess.run(
        ["c++", "-std=c++17", *flags, "-I", str(engine.parent), str(src), "-o", str(exe)],
        check=True,
    )
    subprocess.run([str(exe)], check=True)

chop_code = r'''
#include <cassert>
#include <cstdint>
#include <cstdio>
#include "firework_chop.h"

static void tone(int16_t *pcm, uint32_t start, uint32_t frames) {
  for (uint32_t i = 0; i < frames; ++i) pcm[start + i] = (i & 1) ? 12000 : -12000;
}

static void decay(int16_t *pcm, uint32_t start, uint32_t frames) {
  int32_t level = 14000 * 256;
  for (uint32_t i = 0; i < frames; ++i) {
    const int16_t sample = (int16_t)(level / 256);
    pcm[start + i] = (i & 1) ? sample : (int16_t)-sample;
    level -= level / 3500;
    if (level < 40 * 256) level = 40 * 256;
  }
}

int main() {
  static int16_t pcm[44100];
  FireworkSlice slices[8];
  assert(fireworkChopSilence(pcm, 44100, slices, 8) == 0);

  tone(pcm, 4000, 3000);
  tone(pcm, 16000, 2500);
  tone(pcm, 28000, 4000);
  const int count = fireworkChopSilence(pcm, 44100, slices, 8);
  assert(count == 3);
  assert(slices[0].start <= 4000 && slices[0].start + 200 >= 4000);
  assert(slices[1].start <= 16000 && slices[1].start + 200 >= 16000);
  assert(slices[2].start <= 28000 && slices[2].start + 200 >= 28000);
  assert(slices[0].start + slices[0].frames < 16000);
  assert(slices[1].start + slices[1].frames < 28000);
  assert(slices[0].frames > 3000 && slices[0].frames < 7000);

  static int16_t tail[44100];
  decay(tail, 2000, 16000);
  const int tailCount = fireworkChopSilence(tail, 44100, slices, 8);
  assert(tailCount == 1);
  assert(slices[0].start <= 2000 && slices[0].start + 200 >= 2000);
  // Sample 12000 is below the old loud cutoff and still part of the decay.
  assert(slices[0].start + slices[0].frames > 14000);
  const uint32_t late = 12000;
  assert(late >= slices[0].start && late < slices[0].start + slices[0].frames);
  assert(fireworkAbsSample(tail[late]) > 600);
  assert(fireworkAbsSample(tail[late]) < 1100);

  static int16_t pair[44100];
  decay(pair, 1500, 9000);
  decay(pair, 22000, 9000);
  const int pairCount = fireworkChopSilence(pair, 44100, slices, 8);
  assert(pairCount == 2);
  assert(slices[0].start + slices[0].frames < slices[1].start);
  assert(slices[0].start + slices[0].frames > 12000);
  assert(slices[1].start <= 22000 && slices[1].start + 200 >= 22000);
  puts("PASS");
  return 0;
}
'''
with tempfile.TemporaryDirectory() as tmp:
    src = Path(tmp) / "chop.cpp"
    exe = Path(tmp) / "chop"
    src.write_text(chop_code)
    flags = ["-isystem", "/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1"] if sys.platform == "darwin" else []
    subprocess.run(
        ["c++", "-std=c++17", *flags, "-I", str(chop.parent), str(src), "-o", str(exe)],
        check=True,
    )
    subprocess.run([str(exe)], check=True)
print("PASS: FIREWORK launches from both sides and the middle, curves some rockets, and triggers a sample on each explosion.")
