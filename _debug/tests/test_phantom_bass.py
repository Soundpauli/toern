"""Phantom bass leaves a disabled path untouched and lifts a 60 Hz tone into the speaker band."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
code = r'''
#include "src/toern_phantom_bass.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>

static double bandEnergy(const std::vector<int16_t>& pcm, double lo, double hi) {
  const double n = (double)pcm.size();
  double energy = 0;
  for (int k = 1; k < (int)pcm.size() / 2; ++k) {
    const double hz = k * 44100.0 / n;
    if (hz < lo || hz > hi) continue;
    double re = 0, im = 0;
    for (size_t i = 0; i < pcm.size(); ++i) {
      const double w = 0.5 - 0.5 * std::cos(2.0 * 3.141592653589793 * (double)i / (n - 1.0));
      const double a = 2.0 * 3.141592653589793 * k * (double)i / n;
      const double s = pcm[i] * w;
      re += s * std::cos(a);
      im -= s * std::sin(a);
    }
    energy += re * re + im * im;
  }
  return energy;
}

int main() {
  constexpr unsigned n = 4096;
  std::vector<int16_t> dry(n), wet(n), bypass(n);
  for (unsigned i = 0; i < n; ++i) {
    dry[i] = (int16_t)lrintf(12000.0 * std::sin(2.0 * 3.141592653589793 * 60.0 * i / 44100.0));
  }

  PhantomBassKernel off;
  off.process(dry.data(), bypass.data(), n);
  assert(bypass == dry);

  PhantomBassKernel on;
  on.setEnabled(true);
  // Settle the filters, then measure a later window.
  std::vector<int16_t> warm(n);
  on.process(dry.data(), warm.data(), n);
  on.process(dry.data(), wet.data(), n);

  const double dryBand = bandEnergy(dry, 700.0, 2800.0);
  const double wetBand = bandEnergy(wet, 700.0, 2800.0);
  std::printf("dry band %.1f wet band %.1f\n", dryBand, wetBand);
  assert(wetBand > dryBand * 8.0);
  assert(wetBand > 1.0e8);
  for (int16_t s : wet) assert(s > -32768 && s <= 32767);

  on.setEnabled(false);
  on.process(dry.data(), bypass.data(), n);
  assert(bypass == dry);
  return 0;
}
'''
with tempfile.TemporaryDirectory(prefix="toern-phantom-bass-") as tmp:
    src = Path(tmp) / "phantom.cpp"
    exe = Path(tmp) / "phantom"
    src.write_text(code)
    cmd = ["c++", "-std=c++17", "-O2", "-I", str(root / "platformio")]
    sdk = Path("/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1")
    if sdk.exists():
        cmd += ["-isystem", str(sdk)]
    subprocess.run(cmd + [str(src), "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
print("PASS: phantom bass bypass and 60 Hz harmonics in the speaker band.")
