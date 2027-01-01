#pragma once
#include <type_traits>

namespace toern_rec {
// Keep the EEPROM ids of existing options. CLEAR 2 and 3 are retired.
constexpr int On1 = 5;
constexpr int Sync = 5;
constexpr int clearOptions[] = {0, 1, Sync, 4};
inline int clearIndex(int mode) {
  return mode == 4 ? 3 : mode == Sync ? 2 : mode == 1 ? 1 : 0;
}

template<class T, class = void>
struct GridHasBank : std::false_type {};
template<class T>
struct GridHasBank<T, std::void_t<decltype(std::declval<T>().bank)>> : std::true_type {};

template<class Grid>
bool placeTrigger(Grid &grid, int mode, unsigned channel, unsigned step,
                  unsigned width, unsigned length, unsigned rows,
                  int velocity, int noPitch) {
  if ((mode != 1 && mode != Sync) || !channel || channel > 8 ||
      channel >= rows || !width || !step || step > length) return false;
  const unsigned first = step - (step - 1) % width;
  const unsigned dest = mode == Sync ? step : first;
  const unsigned destRow = channel + 1;
  auto &&target = grid[dest][destRow];
  // Never erase another voice or clear a page if its new trigger cannot fit.
  if (target.channel && target.channel != channel) {
    bool blocked = true;
    if constexpr (GridHasBank<Grid>::value) {
      if (grid.bank) {
        blocked = false;
        for (int i = noteBankLowerBound(*grid.bank, (uint16_t)dest);
             i < grid.bank->count && grid.bank->notes[i].step == dest; ++i) {
          if (grid.bank->notes[i].row == destRow && grid.bank->notes[i].channel
              && grid.bank->notes[i].channel != channel) blocked = true;
        }
        if (!blocked && noteBankFull(*grid.bank)
            && noteBankFindVoice(*grid.bank, (uint16_t)dest, (uint8_t)destRow, (uint8_t)channel) < 0)
          return false;
      }
    }
    if (blocked) return false;
  }
  if constexpr (GridHasBank<Grid>::value) {
    if (grid.bank) {
      for (int i = grid.bank->count - 1; i >= 0; --i) {
        const auto &item = grid.bank->notes[i];
        if (item.channel == channel && item.step >= first && item.step < first + width && item.step <= length)
          noteBankEraseAt(*grid.bank, i);
      }
    } else {
      for (unsigned x = first; x < first + width && x <= length; ++x) {
        for (unsigned y = 1; y <= rows; ++y) {
          auto &&cell = grid[x][y];
          if (cell.channel == channel) cell.channel = 0;
        }
      }
    }
  } else {
    for (unsigned x = first; x < first + width && x <= length; ++x) {
      for (unsigned y = 1; y <= rows; ++y) {
        auto &&cell = grid[x][y];
        if (cell.channel == channel) cell.channel = 0;
      }
    }
  }
  auto &&placed = grid[dest][destRow];
  placed.velocity = velocity;
  placed.probability = 100;
  placed.condition = 1;
  placed.midiPitch = noPitch;
  placed.channel = channel;
  return true;
}
}
