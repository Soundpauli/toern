#pragma once

// Keep the panel's absolute page counter and all programmatic page writes in
// page units. Accumulate only physical motion, before injecting MIDI turns.
struct PageDetents {
  static constexpr int perPage = 2;
  int reference = 0;
  int remainder = 0;

  void reset() { reference = remainder = 0; }

  int advance(int page, int delta, int count, const bool *occupied) {
    if (page != reference || (delta < 0 && remainder > 0) || (delta > 0 && remainder < 0))
      remainder = 0;
    remainder += delta;
    int steps = remainder / perPage;
    reference = page;
    const int direction = steps < 0 ? -1 : 1;
    // Scan the cached page flags once, including for multi-detent turns.
    // A null mask includes empty pages. Never wrap or land on a skipped page.
    for (int p = page + direction; steps && p >= 1 && p <= count; p += direction) {
      if (occupied && !occupied[p]) continue;
      reference = p;
      steps -= direction;
    }
    if (steps) remainder = 0;
    remainder %= perPage;
    return reference;
  }
};
