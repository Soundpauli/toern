#pragma once

// Keep the panel's absolute page counter and all programmatic page writes in
// page units. Accumulate only physical motion, before injecting MIDI turns.
struct PageDetents {
  static constexpr int perPage = 2;
  int reference = 0;
  int remainder = 0;

  void reset() { reference = remainder = 0; }

  int advance(int page, int delta) {
    if (page != reference || (delta < 0 && remainder > 0) || (delta > 0 && remainder < 0))
      remainder = 0;
    remainder += delta;
    reference = page + remainder / perPage;
    remainder %= perPage;
    return reference;
  }
};
