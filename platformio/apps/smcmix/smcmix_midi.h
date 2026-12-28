#pragma once
#include <stdint.h>

namespace smcmix {
constexpr uint8_t cable = 0;
constexpr uint8_t buttonChannel = 1;
constexpr uint8_t soloFirst = 0x08;
constexpr uint8_t muteFirst = 0x10;
constexpr uint8_t encoderFirst = 0x10;
constexpr uint8_t shift = 0x46;
constexpr uint8_t rewind = 0x5B;
constexpr uint8_t pause = 0x5D;
constexpr uint8_t play = 0x5E;
constexpr uint8_t record = 0x5F;

enum class Action { None, Volume, FastFilter, Mute, Solo, Play, Pause, RecHold, FnHold };

struct Event {
  Action action;
  uint8_t voice = 0;
  int value = 0;
};

inline Event decode(uint8_t port, uint8_t type, uint8_t channel, uint8_t number, uint8_t value) {
  if (port != cable || number > 127 || value > 127) return {Action::None};
  if (type == 0xE0 && channel >= 1 && channel <= 8) {
    const int position = (int(value) << 7) | number;
    return {Action::Volume, channel, (position * 16 + 8191) / 16383};
  }
  if (channel != buttonChannel) return {Action::None};
  if (type == 0xB0 && number >= encoderFirst && number < encoderFirst + 8) {
    const int magnitude = value & 0x3F;
    if (magnitude) {
      return {Action::FastFilter, uint8_t(number - encoderFirst + 1),
              value & 0x40 ? -magnitude : magnitude};
    }
  }
  if (type != 0x90 && type != 0x80) return {Action::None};
  const bool held = type == 0x90 && value != 0;
  if (number == record) return {Action::RecHold, 0, held};
  if (number == shift || number == rewind) return {Action::FnHold, number, held};
  if (!held) return {Action::None};
  if (number >= muteFirst && number < muteFirst + 8) return {Action::Mute, uint8_t(number - muteFirst + 1)};
  if (number >= soloFirst && number < soloFirst + 8) return {Action::Solo, uint8_t(number - soloFirst + 1)};
  if (number == play) return {Action::Play};
  if (number == pause) return {Action::Pause};
  return {Action::None};
}
}
