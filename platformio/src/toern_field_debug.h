#pragma once
#include <stdint.h>

#ifndef TOERN_FIELD_DEBUG
#define TOERN_FIELD_DEBUG 0
#endif

#ifndef TOERN_BUILD_COMMIT
#define TOERN_BUILD_COMMIT "local"
#endif

#if TOERN_FIELD_DEBUG
struct ToernFieldDebug {
  volatile uint32_t analogPulses = 0;
  volatile uint32_t analogMissedEdges = 0;
  volatile uint32_t analogQueueDrops = 0;
  volatile uint32_t analogIsrMaxUs = 0;
  volatile uint32_t analogSteps = 0;
  uint32_t encoderPollMaxUs = 0;
  uint32_t faderOk[4] = {};
  uint32_t faderFail[4] = {};
  uint16_t faderRaw[4] = {0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF};
  uint16_t faderPos[4] = {};
  int16_t faderVol[4] = {-1, -1, -1, -1};
  uint32_t faderLastOkMs[4] = {};
  uint32_t enc3PressMs = 0;
  uint32_t enc3Short = 0;
  uint32_t enc3Long = 0;
  uint32_t pauseCalls = 0;
  uint32_t autosaveMaxUs = 0;
  uint8_t autosaveBusy = 0;
  uint8_t touch[5] = {};
  uint32_t touchCount[5] = {};
  int16_t encoderTurn[4] = {};
  uint8_t encoderPress[4] = {};
  uint8_t encoderPrimed[4] = {};
  uint32_t encoderMoves[4] = {};
  uint32_t encoderPresses[4] = {};
  volatile uint32_t clockInMidi = 0;
  volatile uint32_t clockOutMidi = 0;
  volatile uint32_t clockOutAnalog = 0;
  volatile uint32_t clockInAnalogLastUs = 0;
  volatile uint32_t clockInMidiLastUs = 0;
  volatile uint32_t clockOutMidiLastUs = 0;
  volatile uint32_t clockOutAnalogLastUs = 0;
  volatile uint32_t clockInAnalogPeriodUs = 0;
  volatile uint32_t clockInMidiPeriodUs = 0;
  volatile uint32_t clockOutMidiPeriodUs = 0;
  volatile uint32_t clockOutAnalogPeriodUs = 0;
};

extern ToernFieldDebug fieldDebug;

inline void fieldDebugNoteClock(volatile uint32_t &count, volatile uint32_t &lastUs,
                                volatile uint32_t &periodUs, uint32_t nowUs) {
  if (lastUs) periodUs = nowUs - lastUs;
  lastUs = nowUs ? nowUs : 1u;
  ++count;
}
inline void fieldDebugNoteAnalogPulse(bool missedEdge) {
  ++fieldDebug.analogPulses;
  if (missedEdge) ++fieldDebug.analogMissedEdges;
}
inline void fieldDebugNoteAnalogIn(uint32_t nowUs) {
  if (fieldDebug.clockInAnalogLastUs) {
    fieldDebug.clockInAnalogPeriodUs = nowUs - fieldDebug.clockInAnalogLastUs;
  }
  fieldDebug.clockInAnalogLastUs = nowUs ? nowUs : 1u;
}
inline void fieldDebugNoteMidiClockIn(uint32_t nowUs) {
  fieldDebugNoteClock(fieldDebug.clockInMidi, fieldDebug.clockInMidiLastUs,
                      fieldDebug.clockInMidiPeriodUs, nowUs);
}
inline void fieldDebugNoteMidiClockOut(uint32_t nowUs) {
  fieldDebugNoteClock(fieldDebug.clockOutMidi, fieldDebug.clockOutMidiLastUs,
                      fieldDebug.clockOutMidiPeriodUs, nowUs);
}
inline void fieldDebugNoteAnalogOut(uint32_t nowUs) {
  fieldDebugNoteClock(fieldDebug.clockOutAnalog, fieldDebug.clockOutAnalogLastUs,
                      fieldDebug.clockOutAnalogPeriodUs, nowUs);
}
inline void fieldDebugNoteAnalogQueueDrop() { ++fieldDebug.analogQueueDrops; }
inline void fieldDebugNoteAnalogIsrUs(uint32_t us) {
  if (us > fieldDebug.analogIsrMaxUs) fieldDebug.analogIsrMaxUs = us;
}
inline void fieldDebugNoteAnalogStep() { ++fieldDebug.analogSteps; }
inline void fieldDebugNoteEncoderPollUs(uint32_t us) {
  if (us > fieldDebug.encoderPollMaxUs) fieldDebug.encoderPollMaxUs = us;
}
inline void fieldDebugNoteFader(uint8_t index, bool ok, uint16_t raw, uint32_t nowMs) {
  if (index >= 4) return;
  if (ok) {
    ++fieldDebug.faderOk[index];
    fieldDebug.faderRaw[index] = raw;
    fieldDebug.faderPos[index] = raw > 1023 ? 0 : (uint16_t)(1023 - raw);
    fieldDebug.faderLastOkMs[index] = nowMs;
  } else {
    ++fieldDebug.faderFail[index];
  }
}
inline void fieldDebugNoteFaderVol(uint8_t index, int vol) {
  if (index >= 4) return;
  fieldDebug.faderVol[index] = (int16_t)vol;
}
inline void fieldDebugNoteTouch(uint8_t index, bool held) {
  if (index >= 5) return;
  const uint8_t next = held ? 1 : 0;
  if (next && !fieldDebug.touch[index]) ++fieldDebug.touchCount[index];
  fieldDebug.touch[index] = next;
}
inline void fieldDebugNoteEncoder(uint8_t index, int turn, bool pressed) {
  if (index >= 4) return;
  if (!fieldDebug.encoderPrimed[index]) fieldDebug.encoderPrimed[index] = 1;
  else if (fieldDebug.encoderTurn[index] != (int16_t)turn) ++fieldDebug.encoderMoves[index];
  if (pressed && !fieldDebug.encoderPress[index]) ++fieldDebug.encoderPresses[index];
  fieldDebug.encoderTurn[index] = (int16_t)turn;
  fieldDebug.encoderPress[index] = pressed ? 1 : 0;
}
inline void fieldDebugNoteEnc3Release(uint32_t pressMs, bool longPress) {
  fieldDebug.enc3PressMs = pressMs;
  if (longPress) ++fieldDebug.enc3Long;
  else ++fieldDebug.enc3Short;
}
inline void fieldDebugNoteEnc3Long() { ++fieldDebug.enc3Long; }
inline void fieldDebugNotePause() { ++fieldDebug.pauseCalls; }
inline void fieldDebugNoteAutosave(uint32_t us, bool busy) {
  if (us > fieldDebug.autosaveMaxUs) fieldDebug.autosaveMaxUs = us;
  fieldDebug.autosaveBusy = busy ? 1 : 0;
}
#endif
