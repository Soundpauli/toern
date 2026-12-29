#pragma once
#include <stdint.h>

namespace smcmix {
constexpr uint8_t cable = 0;
constexpr uint8_t buttonChannel = 1;
constexpr uint8_t filterFirst = 0x00;  // R row
constexpr uint8_t singleFirst = 0x08;   // S row
constexpr uint8_t squareFirst = 0x18;
constexpr uint8_t muteFirst = 0x10;
constexpr uint8_t encoderFirst = 0x10;
constexpr uint8_t bankLeft = 0x2E;   // <<
constexpr uint8_t bankRight = 0x2F;  // >>
constexpr uint8_t shift = 0x46;
constexpr uint8_t rewind = 0x5B;
constexpr uint8_t fastForward = 0x5C;
constexpr uint8_t pause = 0x5D;
constexpr uint8_t play = 0x5E;
constexpr uint8_t record = 0x5F;

constexpr uint8_t up = 0x60;
constexpr uint8_t down = 0x61;
constexpr uint8_t left = 0x62;
constexpr uint8_t right = 0x63;

enum class Action {
  None, Volume, Turn, Mute, Single, Filter, Play, Pause, RecHold, FnHold,
  CursorX, CursorY, Menu, Back,
  EncoderPress, EncoderTurn, Touch, PlayPause, MuteAll, Page, PageStep, ToggleNote
};

struct Event {
  Action action;
  uint8_t voice = 0;
  int value = 0;
};

inline Event decode(uint8_t port, uint8_t type, uint8_t channel, uint8_t number, uint8_t value) {
  if (port != cable || number > 127 || value > 127) return {Action::None};
  if (type == 0xE0 && channel >= 1 && channel <= 8) {
    const int position = (int(value) << 7) | number;
    const int level = (position * 16 + 8191) / 16383;
    return {Action::Volume, channel, position && !level ? 1 : level};
  }
  if (channel != buttonChannel) return {Action::None};
  if (type == 0xB0 && number >= encoderFirst && number < encoderFirst + 8) {
    const int magnitude = value & 0x3F;
    if (magnitude) {
      return {Action::Turn, uint8_t(number - encoderFirst + 1),
              value & 0x40 ? -magnitude : magnitude};
    }
  }
  if (type != 0x90 && type != 0x80) return {Action::None};
  const bool held = type == 0x90 && value != 0;
  if (number == record) return {Action::RecHold, 0, held};
  if (number == shift || number == rewind) return {Action::FnHold, number, held};
  if (!held) return {Action::None};
  if (number < filterFirst + 8) return {Action::Filter, uint8_t(number - filterFirst + 1)};
  if (number >= muteFirst && number < muteFirst + 8) return {Action::Mute, uint8_t(number - muteFirst + 1)};
  if (number >= singleFirst && number < singleFirst + 8) return {Action::Single, uint8_t(number - singleFirst + 1)};
  if (number == play) return {Action::Play};
  if (number == pause) return {Action::Pause};
  if (number == bankLeft) return {Action::Back};
  if (number == bankRight) return {Action::Menu};
  if (number == left || number == right) return {Action::CursorX, 0, number == left ? -1 : 1};
  if (number == up || number == down) return {Action::CursorY, 0, number == down ? -1 : 1};
  return {Action::None};
}
}
