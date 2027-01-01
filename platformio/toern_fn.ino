// FN is an input modifier. It never changes an encoder's limits or step size.
static int8_t fnDirection = 0;
static unsigned long fnDirectionUntil = 0;
// Release is latched through the encoder read so FN+encoder 2 cannot fall
// through into the page (CTRL page) or volume (CTRL vol) handler.
static bool fnReleaseLatch = false;
static bool fnReleaseWork = false;
static bool plainFnTap = false;

// SMP maps physical encoder 2 to pos[2] (Seek End), and encoder 3 to pos[1].
// FN restores physical counters, so it must use the same mapping as normal polling.
static int fnEncoderPosition(int index) {
  if (currentMode == &set_Wav) {
    if (index == 1) index = 2;
    else if (index == 2) index = 1;
  }
  return (int)currentMode->pos[index];
}

static void updateFnState() {
  if (toernAppIsExclusive()) {
    fnHeld = fnReleaseLatch = fnReleaseWork = plainFnTap = false;
    return;
  }
  const bool wasHeld = fnHeld;
  const bool fillChord = pollTouchFillChord();
  fnHeld = !fillChord && !toernAppOwnsTouchPads() && currentMode != &recordMode && readDebouncedTouch(4);
  const bool inGrid = currentMode == &draw || currentMode == &singleMode;
  if (fnHeld && !wasHeld) {
    plainFnTap = inGrid && appPerformanceActive();
#if TOERN_APP_SCRIBE
    plainFnTap |= inGrid && toern_scribe::gridEnabled();
#endif
  }
  if (fillChord) plainFnTap = false;
  bool tapHandled = false;
  if (wasHeld && !fnHeld) {
    if (plainFnTap && inGrid) {
#if TOERN_APP_SCRIBE
      tapHandled = toern_scribe::toggleFromFn();
#endif
      if (!tapHandled && appPerformanceActive()) {
        appTogglePerformanceView();
        tapHandled = true;
      }
    }
    plainFnTap = false;
  }
  if (tapHandled) { fnReleaseLatch = false; fnReleaseWork = false; }
  if (fillChord) { subpatternSelector = false; subpatternReady = false; subpatternCancelPreview(); }
  if (wasHeld && !fnHeld && !tapHandled && (inGrid || (currentMode == &subpatternMode && muteModeActive))) {
    fnReleaseLatch = true;
    fnReleaseWork = currentMode == &draw;
  } else if (toernAppOwnsTouchPads() || currentMode == &recordMode) {
    fnReleaseLatch = false;
    fnReleaseWork = false;
  }
  if (fnHeld) noteUserActivity();
}

static bool fnEncoder2Held() {
  return fnHeld || fnReleaseLatch || subpatternSelector;
}

static int fnFastFilterEncoder() {
  if (currentMode == &draw || currentMode == &singleMode) return gridFnFastFilterEncoder(gridTurnsForMode());
  if (currentMode == &subpatternMode && muteModeActive) return 3;
  return -1;
}

static bool finishFnSubpatternRelease(bool allowWrite) {
  bool switched = false;
  if (fnReleaseLatch && allowWrite && currentMode) {
    Encoder[1].writeCounter((int32_t)fnEncoderPosition(1));
    Encoder[2].writeCounter((int32_t)fnEncoderPosition(2));
  }
  if (fnReleaseWork) {
    switched = subpatternFnRelease();
    if (fnReleaseLatch && allowWrite && fnFastFilterEncoder() == 3) {
      Encoder[3].writeCounter((int32_t)fnEncoderPosition(3));
    }
    fnReleaseWork = false;
  }
  if (fnReleaseLatch && allowWrite && currentMode) {
    Encoder[1].writeCounter((int32_t)fnEncoderPosition(1));
    Encoder[2].writeCounter((int32_t)fnEncoderPosition(2));
  }
  if (allowWrite) fnReleaseLatch = false;
  return switched;
}

// Keep the physical button FSM unchanged. Modified events have their own codes:
// 1=short, 2=long, 9=release; FN: 4=short, 3=long, 8=release.
static uint8_t fnButtonEvent(int index, uint8_t physicalState) {
  if (toernAppOwnsTouchPads() || currentMode == &recordMode) return physicalState;
  if (physicalState == 2 && fnHeld) fnButtonHeld[index] = true;
  const bool modified = fnButtonHeld[index] || fnHeld;
  if(modified&&physicalState)plainFnTap=false;
  uint8_t event = physicalState;
  if (modified) {
    if (physicalState == 1) event = 4;
    else if (physicalState == 2) event = 3;
    else if (physicalState == 9) event = 8;
  }
  if (physicalState == 1 || physicalState == 9) fnButtonHeld[index] = false;
  return event;
}

static bool fnGridPageEncoder(int index) {
  return index == 2 && !subpatternSelector && (currentMode == &draw || currentMode == &singleMode)
      && gridTurnsForMode().page == index && fnFastFilterEncoder() != index;
}

static bool canTurnSampleDirection() {
  const unsigned channel = GLOB.currentChannel;
  return !fastRecordActive && !isRecording && channel >= 1 && channel <= 8 && loadedSampleLen[channel] > 1;
}

static bool dispatchFnTurn(const EncoderTurnEvent &event) {
  if (!event.fn || event.delta == 0) return false;
  plainFnTap=false;
  extern bool subpatternsEnabled;
  if (event.encoder == 1 && currentMode == &draw && subpatternsEnabled)
    return subpatternTurn(event.delta);
  if (event.encoder == 2 && currentMode == &draw && subpatternSelector) return subpatternPageTurn(event.delta);
  if (event.encoder == fnFastFilterEncoder()) {
    // Encoder 1 counts the opposite way from encoders 2–4, so its fast-filter
    // turn is inverted to keep clockwise increasing the value.
    return turnFastFilter(event.encoder == 0 ? -event.delta : event.delta);
  }
  if (fnGridPageEncoder(event.encoder)) {
    // Defer selection until all four counters have been read and restored.
    fnPageTicks += event.delta;
    return true;
  }
  const int directionEncoder = (currentMode == &draw || currentMode == &singleMode)
      ? gridFnDirectionEncoder(gridTurnsForMode()) : 0;
  if (event.encoder != directionEncoder || !canTurnSampleDirection()) return false;
  const uint8_t channel = GLOB.currentChannel;
  fnDirection = event.delta < 0 ? -1 : 1;
  applyChannelDirection(channel, fnDirection);
  fnDirectionUntil = millis() + 350;
  return true;
}

static bool handleFnEncoder(int index, int &rawValue, bool allowWrite) {
  static Mode *pendingRestore[NUM_ENCODERS] = {};
  if (pendingRestore[index] && pendingRestore[index] != currentMode) pendingRestore[index] = nullptr;
  const bool consumeFn = fnHeld || fnReleaseLatch;
  if (toernAppOwnsTouchPads() || currentMode == &recordMode || (!consumeFn && !pendingRestore[index])) return false;
  const int previous = (currentMode == &subpatternMode && muteModeActive && index == 0)
      ? 0 : fnEncoderPosition(index);
  // A MODULR fader may defer restoring the counter. Do not count the same
  // unrecovered absolute delta on every scan while writes are suspended.
  const bool deferredPage = !allowWrite && rawValue != previous && fnGridPageEncoder(index);
  if (fnHeld && deferredPage) plainFnTap = false;
  if (fnHeld && !deferredPage) {
    const uint8_t status = Encoder[index].readStatus();
    const uint8_t rotationBits = i2cEncoderLibV2::RINC | i2cEncoderLibV2::RDEC |
        i2cEncoderLibV2::RMAX | i2cEncoderLibV2::RMIN;
    int delta = rawValue - previous;
    if (status != 0xFF && (status & rotationBits)) {
      if (delta == 0) {
        const bool right = status & (i2cEncoderLibV2::RINC | i2cEncoderLibV2::RMAX);
        const bool left = status & (i2cEncoderLibV2::RDEC | i2cEncoderLibV2::RMIN);
        if (right != left) delta = right ? 1 : -1;
      }
      const EncoderTurnEvent event = {index, delta, true};
      dispatchFnTurn(event);
    } else if (delta != 0 && (index == 1 || index == fnFastFilterEncoder() ||
                              (index == 2 && subpatternSelector) || fnGridPageEncoder(index))) {
      // Keep real turns even when the status bit was missed.
      const EncoderTurnEvent event = {index, delta, true};
      dispatchFnTurn(event);
    }
  }
  // Consume ALL FN input, including unmapped actions and invalid sample voices.
  // Rewind only the counter; retain the mode's limits, step and logical value.
  if (rawValue != previous) {
    if (allowWrite) {
      Encoder[index].writeCounter((int32_t)previous);
      pendingRestore[index] = nullptr;
    } else pendingRestore[index] = currentMode;
  } else pendingRestore[index] = nullptr;
  rawValue = fnEncoderPosition(index);
  return true;
}
