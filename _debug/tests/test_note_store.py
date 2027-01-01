"""Host checks for the fixed 512-note pattern store."""
from pathlib import Path
import subprocess, sys, tempfile

root = Path(__file__).resolve().parents[2] / "platformio" / "src"
harness = r'''
#include <cassert>
#include <cstdint>
#include <cstdio>
struct Note { uint8_t channel, velocity, probability, condition, midiPitch; };
#include "toern_note_store.h"
uint8_t noteDisplayFocus = 0;

static Note make(uint8_t ch, uint8_t vel = 100) {
  return Note{ch, vel, 100, 1, 255};
}

int main() {
  NoteBank bank{};
  assert(noteBankPut(bank, 1, 2, make(3)));
  assert(noteBankCount(bank) == 1);
  assert(noteBankHasVoice(bank, 1, 2, 3));

  // Different voices may share a step and row. The same voice replaces its note.
  assert(noteBankPut(bank, 1, 2, make(5, 80)));
  assert(noteBankCount(bank) == 2);
  assert(noteBankPut(bank, 1, 2, make(3, 40)));
  assert(noteBankCount(bank) == 2);
  Note same{};
  assert(noteBankVoice(bank, 1, 2, 3, same) && same.velocity == 40);

  noteDisplayFocus = 5;
  assert(noteBankCell(bank, 1, 2, noteDisplayFocus).channel == 5);
  noteDisplayFocus = 9;
  assert(noteBankCell(bank, 1, 2, noteDisplayFocus).channel == 3);

  // DRAW erase removes every voice; SINGLE erase removes only the focused voice.
  assert(noteBankEraseVoice(bank, 1, 2, 5));
  assert(noteBankCount(bank) == 1 && noteBankHasVoice(bank, 1, 2, 3));
  assert(noteBankPut(bank, 1, 2, make(5)));
  assert(noteBankEraseCell(bank, 1, 2) == 2);
  assert(noteBankCount(bank) == 0);

  // A full store refuses a new note and still allows an edit of an existing one.
  for (uint16_t i = 0; i < NOTE_STORE_CAP; ++i) {
    const uint16_t step = (uint16_t)(1 + i / 16);
    const uint8_t row = (uint8_t)(1 + i % 16);
    assert(noteBankPut(bank, step, row, make(1)));
  }
  assert(noteBankFull(bank));
  assert(!noteBankPut(bank, 40, 1, make(2)));
  assert(noteBankPut(bank, 1, 1, make(1, 55)));
  Note edited{};
  assert(noteBankVoice(bank, 1, 1, 1, edited) && edited.velocity == 55);

  // Old dense cells convert one occupied cell to one stored note.
  NoteBank loaded{};
  assert(noteBankLoadCell(loaded, 4, 6, make(8, 70)));
  assert(noteBankLoadCell(loaded, 4, 7, Note{}));
  assert(noteBankCount(loaded) == 1 && noteBankHasVoice(loaded, 4, 6, 8));
  NoteBank overflow{};
  for (uint16_t i = 0; i < NOTE_STORE_CAP; ++i)
    assert(noteBankLoadCell(overflow, (uint16_t)(1 + i / 16), (uint8_t)(1 + i % 16), make(1)));
  assert(!noteBankLoadCell(overflow, 40, 2, make(2)));

  // Extra shared-cell notes stay out of the primary file prefix.
  NoteBank shared{};
  assert(noteBankPut(shared, 2, 3, make(4)));
  assert(noteBankPut(shared, 2, 3, make(7)));
  Note primary{};
  assert(noteBankPrimary(shared, 2, 3, primary) && primary.channel == 4);
  assert(noteBankExtraCount(shared) == 1);

  // A leftover count past the store must not walk or copy off the bank.
  NoteBank stale{};
  stale.count = 0xA5A5;
  assert(noteBankLen(stale) == 0 && noteBankCount(stale) == 0);
  assert(!noteBankHasVoice(stale, 1, 1, 1));
  NoteBank copied{};
  noteBankCopy(copied, stale);
  assert(copied.count == 0);
  assert(noteBankPut(stale, 1, 2, make(4)));
  assert(stale.count == 1 && noteBankHasVoice(stale, 1, 2, 4));

  puts("note store insert, shared voices, limit, erase and conversion passed");
}
'''

with tempfile.TemporaryDirectory(prefix="toern-note-store-") as tmp:
    cpp = Path(tmp) / "test.cpp"
    exe = Path(tmp) / "test"
    cpp.write_text(harness)
    flags = ["-isystem", "/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1"] if sys.platform == "darwin" else []
    subprocess.run(["c++", "-std=c++17", "-fsanitize=address,undefined", *flags, "-I", str(root), str(cpp), "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
