"""Check the mixer MIDI protocol and transient solo masks."""
from pathlib import Path
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[2] / 'platformio'
controller = (root / 'toern_app_controller.ino').read_text()
solo = controller[controller.index('static bool mixerSoloExcludes('):
                  controller.index('FLASHMEM void appMixerSetVolume(')]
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
    assert(right.action == Action::FastFilter && right.voice == voice && right.value == 3);
    assert(left.action == Action::FastFilter && left.voice == voice && left.value == -2);
    const auto mute = decode(0, 0x90, 1, 0x10 + strip, 127);
    const auto solo = decode(0, 0x90, 1, 0x08 + strip, 127);
    assert(mute.action == Action::Mute && mute.voice == voice);
    assert(solo.action == Action::Solo && solo.voice == voice);
    assert(decode(0, 0x80, 1, 0x10 + strip, 64).action == Action::None);
    assert(decode(0, 0x90, 1, 0x08 + strip, 0).action == Action::None);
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
}
'''
with tempfile.TemporaryDirectory() as folder:
    cpp = Path(folder) / 'smcmix.cpp'
    binary = Path(folder) / 'smcmix'
    cpp.write_text(source.replace('SOLO_CODE', solo))
    cmd = ['c++', '-std=c++17', '-Wall', '-Wextra', '-I', str(root)]
    if sys.platform == 'darwin':
        sdk = subprocess.check_output(['xcrun', '--show-sdk-path'], text=True).strip()
        cmd += ['-isystem', str(Path(sdk) / 'usr/include/c++/v1')]
    subprocess.run(cmd + [str(cpp), '-o', str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
print('PASS: all eight strips, transport, hold edges and temporary solo.')
