#include "src/toern_field_debug.h"

// Shared state survives screen changes; a held pad never becomes a fresh touch.
static uint8_t appCapturedTouchHolds = 0;
bool readDebouncedTouchRaw(int index) {
  static TouchDebouncer pads[5];
  if (index < 0 || index >= 5) return false;
  static const int pins[5] = {SWITCH_1, SWITCH_2, SWITCH_3, SWITCH_4, SWITCH_5};
  bool raw;
  // Remote panel: grounded buttons on J13/J14. Cap pads false-trigger under EMI.
  if (exttouch) {
    if (index == 0) raw = digitalReadFast(BUTTON_A) == LOW;       // SINGLE
    else if (index == 1) raw = digitalReadFast(BUTTON_B) == LOW;  // MENU
    else if (index == 2) raw = digitalReadFast(BUTTON_C) == LOW;  // REC / touch3
    else if (index == 4) {
      // A grounded D at startup must not divert every VOL/PAGE turn to SUBP.
      // Require a release before accepting the first physical FN press.
      static bool seenReleased = false;
      const bool down = digitalReadFast(BUTTON_D) == LOW;
      if (!down) seenReleased = true;
      raw = seenReleased && down;
    } else raw = false;  // touch4 — no external button on this panel
  } else {
    raw = fastTouchRead(pins[index]) > touchThreshold;
  }
#if TOERN_REMOTE_CONTROL
  raw = raw || remoteTouchHeld(index);
#endif
  // An external panel already debounces its physical pads before sending.
  // Debounce local hardware only; avoid adding another 10/30 ms over the link.
  const bool held = pads[index].update(raw, (uint32_t)millis()) || appPanelTouchHeld(index);
  const uint8_t bit = 1u << index;
  if (held && toernAppClaimsTouch(index)) appCapturedTouchHolds |= bit;
  if (!held) appCapturedTouchHolds &= ~bit;
#if TOERN_FIELD_DEBUG
  fieldDebugNoteTouch((uint8_t)index, held);
#endif
  return held;
}

// Stock gestures never see a reserved press, including its held-input handover
// when an overlay is disabled. App readers still get the physical held state.
bool readDebouncedTouch(int index) {
  if (index < 0 || index > 4) return false;
  return readDebouncedTouchRaw(index) && !(appCapturedTouchHolds & (1u << index));
}
