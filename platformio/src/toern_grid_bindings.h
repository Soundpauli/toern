#pragma once

#include <stdint.h>

namespace toern_grid {

struct TurnBindings {
  int8_t page;
  int8_t volume;
  int8_t micGain;
  int8_t lineGain;
  int8_t fastFilter;

  int inputGain(bool mic) const { return mic ? micGain : lineGain; }
};

struct ButtonBindings {
  int8_t transport = -1;
  int8_t fnGenerate = -1;
  int8_t fnUndo = -1;
  int8_t cancelCopy = -1;
  int8_t copyOrPaste = -1;
  int8_t copyPage = -1;
  int8_t pastePage = -1;
  int8_t clearPage = -1;
  int8_t noteShift = -1;
  int8_t setNote = -1;
  int8_t deleteNote = -1;
  int8_t recordLiveNote = -1;
  int8_t fnFullMute = -1;
  uint8_t fullMuteCh12 = 1;
  uint8_t fullMuteCustom = 2;
  uint8_t fullMuteUnmuteAll = 3;
};

constexpr ButtonBindings stockButtons{};

inline bool exactButton(const uint8_t states[4], int encoder, uint8_t digit) {
  if (encoder < 0 || encoder >= 4) return false;
  for (int i = 0; i < 4; ++i) {
    if (states[i] != (i == encoder ? digit : 0)) return false;
  }
  return true;
}

inline uint32_t volumeColor(int level) {
  const int value = level < 0 ? 0 : level > 16 ? 16 : level;
  const int red = value == 16 ? 255 : value * value;
  return (uint32_t(red) << 16) | (uint32_t(20 - value) << 8);
}

} // namespace toern_grid
