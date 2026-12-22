#pragma once

namespace toern_rec {
// Keep the EEPROM ids of existing options. CLEAR 2 and 3 are retired.
constexpr int On1 = 5;
constexpr int Sync = 5;
constexpr int clearOptions[] = {0, 1, Sync, 4};
inline int clearIndex(int mode) {
  return mode == 4 ? 3 : mode == Sync ? 2 : mode == 1 ? 1 : 0;
}

template<class Grid>
bool placeTrigger(Grid &grid, int mode, unsigned channel, unsigned step,
                  unsigned width, unsigned length, unsigned rows,
                  int velocity, int noPitch) {
  if ((mode != 1 && mode != Sync) || !channel || channel > 8 ||
      channel >= rows || !width || !step || step > length) return false;
  const unsigned first = step - (step - 1) % width;
  auto &target = grid[mode == Sync ? step : first][channel + 1];
  // Never erase another voice or clear a page if its new trigger cannot fit.
  if (target.channel && target.channel != channel) return false;
  for (unsigned x = first; x < first + width && x <= length; ++x) {
    for (unsigned y = 1; y <= rows; ++y) {
      auto &cell = grid[x][y];
      if (cell.channel == channel) cell.channel = 0;
    }
  }
  target.velocity = velocity;
  target.probability = 100;
  target.condition = 1;
  target.midiPitch = noPitch;
  target.channel = channel;
  return true;
}
}
