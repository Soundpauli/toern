#pragma once
#include <stdint.h>

struct Note {
  uint8_t channel;      // 0 = no note; otherwise, channel / voice id
  uint8_t velocity;     // velocity (0-127)
  uint8_t probability;  // 0-100
  uint8_t condition;    // condition encoding (see codebase)
  uint8_t midiPitch;    // 0..127 = preserved MIDI input pitch; 255 = derive from grid row
} __attribute__((packed));
static_assert(sizeof(Note) == 5, "Note persistence layout must remain packed");

static constexpr uint8_t NOTE_MIDI_PITCH_NONE = 0xFF;
static constexpr uint8_t NOTE_CONDITION_FILL = 21;
static constexpr uint8_t NOTE_CONDITION_GLIDE = 22;
static constexpr uint8_t NOTE_CONDITION_STEP_COUNT = 11;
enum FilterType : uint8_t {
  NULL_,
  HCUT,     // was PASS — same storage slot
  LOWCUT,   // was FREQUENCY — same storage slot
  REVERB,
  BITCRUSHER,
  DETUNE,
  OCTAVE,
  RES,
  RATE,
  AMOUNT,
  OFFSET,
  SPEED,
  PITCH,
  ACTIVE,
  EFX,
  FILTER_WAVEFORM,
};  // Define filter types

constexpr unsigned APP_PATTERN_ROWS=16,APP_PATTERN_STEPS=256,APP_PATTERN_COLUMNS=258;
constexpr uint8_t APP_DEFAULT_VELOCITY=127;
