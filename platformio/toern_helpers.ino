// Shared LED/FastLED helpers, screensaver, page/project reset, and logo/demo animations.

// External variables from menu
extern int genreType;
extern int genreLength;

// External variables from main system
extern Device SMP;
extern GlobalVars GLOB;
extern Mode* currentMode;
extern i2cEncoderLibV2 Encoder[];
extern Mode bpmMode;
extern IntervalTimer playTimer;
extern double playNoteInterval;
extern float detune[13]; // Global detune array for channels 1-12
extern float channelOctave[9]; // Global octave array for channels 1-8
extern int8_t channelDirection[maxFiles];
extern volatile unsigned int recordingStartBeat;  // Beat where recording started
extern unsigned int RefreshTime;  // Display refresh timing (30 FPS = 33ms per frame)

FLASHMEM void FastLEDclear() {
  // Clear ALL LEDs in the buffer to prevent flickering from uninitialized LEDs
  // Even if only 1 module is active, we must clear the entire buffer
  for (unsigned int i = 0; i < NUM_LEDS; i++) {
    leds[i] = CRGB::Black;
  }
}

extern bool isNowPlaying;
extern uint32_t lastUserActivityMs;
extern int ledModules;

void light_single(unsigned int matrixId, unsigned int x, unsigned int y, CRGB color);
void clearLedStripForScreensaver();

// Flag to track if encoder LEDs were turned off by screensaver
static bool screensaverEncodersOff = false;

// Comical eyes screensaver: eyes look around and blink, after 30s more they close and dim
// Helper to draw pixel for screensaver (handles matrix addressing)
FLASHMEM static void ssLight(int x, int y, CRGB color) {
  if (x < 1 || y < 1) return;
  unsigned int matrixNum = (x - 1) / MATRIX_WIDTH;
  unsigned int localX = ((x - 1) % MATRIX_WIDTH) + 1;
  light_single(matrixNum, localX, y, color);
}

FLASHMEM static void drawScreensaverEye(int baseX, int baseY, bool closed,
                                        CRGB color, CRGB pColor,
                                        int pupilOffX, int pupilOffY) {
  if (closed) {
    for (int dx = 0; dx < 5; dx++) {
      ssLight(baseX + dx, baseY + 3, color);
    }
    ssLight(baseX + 1, baseY + 4, color);
    ssLight(baseX + 2, baseY + 4, color);
    ssLight(baseX + 3, baseY + 4, color);
    return;
  }

  ssLight(baseX + 1, baseY + 6, color);
  ssLight(baseX + 2, baseY + 6, color);
  ssLight(baseX + 3, baseY + 6, color);
  ssLight(baseX + 0, baseY + 5, color);
  ssLight(baseX + 4, baseY + 5, color);
  for (int dy = 1; dy <= 4; dy++) {
    ssLight(baseX + 0, baseY + dy, color);
    ssLight(baseX + 4, baseY + dy, color);
  }
  ssLight(baseX + 1, baseY + 0, color);
  ssLight(baseX + 2, baseY + 0, color);
  ssLight(baseX + 3, baseY + 0, color);

  int pupilX = baseX + 1 + pupilOffX;
  int pupilY = baseY + 2 + pupilOffY;
  if (pupilX < baseX + 1) pupilX = baseX + 1;
  if (pupilX > baseX + 2) pupilX = baseX + 2;
  if (pupilY < baseY + 1) pupilY = baseY + 1;
  if (pupilY > baseY + 3) pupilY = baseY + 3;

  ssLight(pupilX, pupilY, pColor);
  ssLight(pupilX + 1, pupilY, pColor);
  ssLight(pupilX, pupilY + 1, pColor);
  ssLight(pupilX + 1, pupilY + 1, pColor);
}

FLASHMEM static void drawScreensaverMatrix() {
  // Turn off encoder LEDs when screensaver is active (only write once on entry)
  if (!screensaverEncodersOff) {
    for (int i = 0; i < 4; i++) {
      Encoder[i].writeRGBCode(0x000000);
    }
    screensaverEncodersOff = true;
  }
  
  FastLEDclear();
  clearLedStripForScreensaver();

  const uint32_t idleMs = millis() - lastUserActivityMs;
  const bool asleep = (idleMs >= 90000UL);  // After 90s total (60s to start + 30s more)
  
  // Eye outline dimmer than pupils - pupils are bright white
  // Asleep: closed lids dimmed further for less glare
  const uint8_t outlineBrightness = asleep ? 7 : 15;
  const uint8_t pupilBrightness = asleep ? 7 : 80;
  const CRGB eyeColor = CRGB(outlineBrightness, outlineBrightness, outlineBrightness);
  const CRGB pupilColor = CRGB(pupilBrightness, pupilBrightness, pupilBrightness);
  
  // Eye positioning - centered on display
  const int displayWidth = (ledModules == 2) ? 32 : 16;
  const int eyeWidth = 5;
  const int gap = 2;
  const int totalWidth = eyeWidth * 2 + gap;  // 12 pixels
  const int leftEyeX = (displayWidth - totalWidth) / 2 + 1;
  const int rightEyeX = leftEyeX + eyeWidth + gap;
  int eyeY = 5;  // Base Y position (bottom of eyes)
  
  uint32_t now = millis();
  
  // Dream movement: slow up/down drift when asleep (0 → +1 → 0 → -1 → 0)
  static int8_t dreamOffsetY = 0;
  static uint8_t dreamPhase = 0;  // 0=center, 1=up, 2=center, 3=down
  static uint32_t lastDreamMs = 0;
  
  if (asleep) {
    // Cycle through positions every 3 seconds
    if (now - lastDreamMs >= 3000) {
      lastDreamMs = now;
      dreamPhase = (dreamPhase + 1) % 4;
      switch (dreamPhase) {
        case 0: dreamOffsetY = 0; break;   // center
        case 1: dreamOffsetY = 1; break;   // up
        case 2: dreamOffsetY = 0; break;   // center
        case 3: dreamOffsetY = -1; break;  // down
      }
    }
    eyeY += dreamOffsetY;
  } else {
    dreamOffsetY = 0;
    dreamPhase = 0;
  }
  
  // Peek disabled - eyes stay closed while asleep
  static bool isPeeking = false;
  static bool peekLeftEye = false;
  
  // Blink state: blink every ~3-5 seconds for ~150ms (when awake)
  static uint32_t lastBlinkMs = 0;
  static uint32_t nextBlinkInterval = 3000;
  static bool isBlinking = false;
  
  if (!asleep) {
    if (!isBlinking && (now - lastBlinkMs >= nextBlinkInterval)) {
      isBlinking = true;
      lastBlinkMs = now;
    }
    if (isBlinking && (now - lastBlinkMs >= 150)) {
      isBlinking = false;
      nextBlinkInterval = 2500 + (now % 2500);
    }
  } else {
    isBlinking = false;
  }
  
  // Pupil movement: smooth random looking around (when awake)
  static int8_t targetPupilX = 0;
  static int8_t targetPupilY = 0;
  static int8_t currentPupilX = 0;
  static int8_t currentPupilY = 0;
  static uint32_t lastMoveMs = 0;
  static uint32_t nextMoveInterval = 1500;
  static uint32_t lastInterpMs = 0;
  
  if (!asleep) {
    if (now - lastMoveMs >= nextMoveInterval) {
      lastMoveMs = now;
      targetPupilX = -1 + (int8_t)(now % 3);
      targetPupilY = -1 + (int8_t)((now / 7) % 3);
      nextMoveInterval = 800 + (now % 1200);
    }
    if (now - lastInterpMs >= 100) {
      lastInterpMs = now;
      if (currentPupilX < targetPupilX) currentPupilX++;
      else if (currentPupilX > targetPupilX) currentPupilX--;
      if (currentPupilY < targetPupilY) currentPupilY++;
      else if (currentPupilY > targetPupilY) currentPupilY--;
    }
  } else {
    // When peeking, look to the side
    if (isPeeking) {
      currentPupilX = peekLeftEye ? 1 : -1;
      currentPupilY = 0;
    } else {
      currentPupilX = 0;
      currentPupilY = 0;
    }
  }
  
  // Determine eye states
  bool leftClosed = isBlinking || (asleep && !(isPeeking && peekLeftEye));
  bool rightClosed = isBlinking || (asleep && !(isPeeking && !peekLeftEye));
  
  // Peeking eye: dim outline, brighter pupil
  CRGB peekColor = CRGB(12, 12, 12);
  CRGB peekPupil = CRGB(40, 40, 40);
  
  CRGB leftColor = (isPeeking && peekLeftEye) ? peekColor : eyeColor;
  CRGB leftPupil = (isPeeking && peekLeftEye) ? peekPupil : pupilColor;
  CRGB rightColor = (isPeeking && !peekLeftEye) ? peekColor : eyeColor;
  CRGB rightPupil = (isPeeking && !peekLeftEye) ? peekPupil : pupilColor;
  
  drawScreensaverEye(leftEyeX, eyeY, leftClosed, leftColor, leftPupil, currentPupilX, currentPupilY);
  drawScreensaverEye(rightEyeX, eyeY, rightClosed, rightColor, rightPupil, currentPupilX, currentPupilY);
}

FLASHMEM void FastLEDshow() {
  // Capture uses a separate, rate-limited matrix-only path.
  if (isRecording || fastRecordActive) return;
  if (millis() - lastUpdate > RefreshTime) {
    lastUpdate = millis();
    extern bool sdSerialServerClientConnected();
    extern bool imageMode;
    extern bool fullMuteIsActive();
    extern bool eyesScreensaverEnabled();
    extern uint32_t eyesScreensaverIdleMs();
    extern Mode draw;
    extern Mode singleMode;
    extern Mode filterMode;
    // While playing, keep the grid visible in draw / single / filter / IMG / fullMute.
    // Screensaver may still run during playback in other contexts (e.g. menu).
    const bool playingGridFocus = isNowPlaying && (
      currentMode == &draw ||
      currentMode == &singleMode ||
      currentMode == &filterMode ||
      imageMode ||
      fullMuteIsActive());
    // SD retries call noteUserActivity(), so idle timeout covers that case.
    // Do not gate on drawNoSD_hasRun — switchMode() clears it, which permanently
    // blocked the screensaver after any mode change.
    const uint32_t eyesIdleMs = eyesScreensaverIdleMs();
    bool screensaverActive = !toernAppOwnsTouchPads() && !playingGridFocus
      && !storageTransferVisible()
      && !recordingBorderArmed
      && !fastRecordActive
      && eyesScreensaverEnabled()
      && eyesIdleMs > 0
      && !sdSerialServerClientConnected()
      && (millis() - lastUserActivityMs >= eyesIdleMs);
    if (screensaverActive) {
      drawScreensaverMatrix();
    } else if (screensaverEncodersOff) {
      // Screensaver just ended - reset flag so encoders can be controlled again
      screensaverEncodersOff = false;
    }
    // Don't change global brightness - matrix is dimmed in software (light_single)
    // Strip stays at full brightness (set in setup() and not modified)
    const bool showFn = !toernAppOwnsTouchPads() && fnDirection != 0
      && (int32_t)(fnDirectionUntil - millis()) > 0;
    if (recordingBorderArmed) feedbackDuration = 0;
    const bool feedback = transientFeedbackVisible();
    if (uint32_t(millis()-saveNoticeStart) >= 1200) saveNotice = nullptr;
#if TOERN_APP_MIDIMAP
    const bool mixerFader = mixerFaderOverlayVisible();
#else
    constexpr bool mixerFader = false;
#endif
    const bool full = noteFullVisible();
    if (full || mixerFader || saveNotice || feedback || appPerformanceStatusVisible() || showFn || neoSliderOverlayVisible() || fillRequestOverlayVisible() || subpatternOverlayVisible() || storageTransferVisible()) {
      CRGB saved[NUM_LEDS];
      memcpy(saved, leds, sizeof(saved));
      appDrawPerformanceStatus();
      drawNeoSliderOverlay();
#if TOERN_APP_MIDIMAP
      if (mixerFader) drawMixerFaderOverlay();
#endif
      if (showFn) drawText(fnDirection < 0 ? "<<" : ">>", 7, 8, UI_WHITE);
      drawFillRequestOverlay();
      if (subpatternOverlayVisible()) drawSubpatternOverlay();
      if (storageTransferVisible()) drawStorageTransferOverlay();
      if (feedback) drawTransientFeedback();
      if (saveNotice) drawText(saveNotice, 1, 8, UI_RED);
      if (full) drawCenteredOverlayLabel("FULL", UI_RED);
#if TOERN_REMOTE_CONTROL
      remoteCaptureDisplay();
#endif
      FastLED.show();
      memcpy(leds, saved, sizeof(saved));
    } else {
#if TOERN_REMOTE_CONTROL
      remoteCaptureDisplay();
#endif
      FastLED.show();  // Shows both matrix (PIN 17) and strip (PIN 24)
    }
  }
}

static void presentGridThenRecordingOverlay(bool dotted) {
  lastUserActivityMs = millis();
  if (currentMode == &draw || currentMode == &singleMode) {
    extern void drawBase();
    extern void drawTriggers();
    drawBase();
    drawTriggers();
    if (isNowPlaying && (dotted || !pendingStartFastRecord)) drawTimer();
  }
  if (dotted) {
    extern void drawRecordingBorderDotted();
    drawRecordingBorderDotted();
  } else {
    extern void drawRecordingBorder();
    drawRecordingBorder();
    if (pendingStartFastRecord) {
      memcpy(recordingGrid, leds, sizeof(leds));
      recordingCursor = maxX + 1;
      recordingFill = 0;
    }
  }
  lastUpdate = 0;
  FastLEDshow();
}

// One-shot present: bypass FPS throttle so the red border is actually on the LEDs
// before capture starts (throttled FastLEDshow() was the missing-border case).
void presentRecordingBorder() {
  presentGridThenRecordingOverlay(false);
}

void presentRecordingStopped() {
  if (fastRecordActive || isRecording || (SCB_ICSR & 0x1ffu) != 0) return;
  if (currentMode != &draw && currentMode != &singleMode) return;
  lastUserActivityMs = millis();
  // Restore the grid beneath the recording border, then overlay the clock.
  drawBase();
  drawTriggers();
  if (isNowPlaying) drawTimer();
  // The clock glyph occupies 7x7 pixels inside the shared 12x7 icon canvas.
  const int clockX = ((int)maxX - 7) / 2 + 1;
  const int clockY = ((int)maxY - 7) / 2;
  const int clockTop = (int)maxY - clockY;
  for (int x = clockX - 1; x <= clockX + 7; ++x)
    for (int y = clockTop - 7; y <= clockTop + 1; ++y)
      light(x, y, CRGB::Black);
  showIconsAt(ICON_CLOCK, UI_BLUE, clockX, clockY);
  // A short take can end inside the normal frame interval. Force exactly this
  // release frame through the existing show path rather than waiting on SD.
  lastUpdate = millis() - RefreshTime - 1;
  FastLEDshow();
}

int getPage(int x) {
  //updateLastPage();
  return (x - 1) / maxX + 1;  // Calculate page number
}

// Harmonic analysis structure for musical random generation (moved to top of file)

FLASHMEM void clearPage() {
  if(appViewingPerformance())return;
  extern bool voiceMode;
  extern bool songModeActive;
  extern bool isNowPlaying;
  extern unsigned int beatForUI;
  extern uint8_t voiceEditPage[16];
  extern unsigned int voicePageFor(int channel, unsigned int globalPage);

  // VMOD draw is a composite of per-voice pages — a global page wipe is meaningless.
  if (!appPerformanceActive() && voiceMode && !songModeActive && !GLOB.singleMode) {
    return;
  }

  unsigned int page = GLOB.edit < 1 ? 1 : GLOB.edit;
  if (!appPerformanceActive() && voiceMode && !songModeActive && GLOB.singleMode) {
    int ch = (int)GLOB.currentChannel;
    if (isNowPlaying && beatForUI > 0 && maxX > 0) {
      unsigned int gPage = ((beatForUI - 1) / maxX) + 1;
      page = voicePageFor(ch, gPage);
    } else if (ch >= 0 && ch < 16 && voiceEditPage[ch] >= 1) {
      page = voiceEditPage[ch];
    }
  }
  if (page < 1) page = 1;

  unsigned int start = ((page - 1) * maxX) + 1;
  unsigned int end = start + maxX;
  unsigned int channel = GLOB.currentChannel;
  bool singleMode = GLOB.singleMode;

  for (unsigned int c = start; c < end; c++) {
    clearNoteChannel(c, 1, maxY + 1, channel, singleMode);
  }
  if(appPerformanceActive())appClearPerformanceSource(singleMode?channel:0);
  updateLastPage();
  
  // Reset paint/unpaint prevention flag after clearPage operation
  extern bool preventPaintUnpaint;
  preventPaintUnpaint = false;
}

// Reset all audio effects/filters to clean defaults
FLASHMEM void resetAllAudioEffects() {
  
  extern const int ALL_CHANNELS[];
  extern const int NUM_ALL_CHANNELS;
  
  // Step 1: Reset all filter mixer gains and audio objects to clean state
  for (int i = 0; i < NUM_ALL_CHANNELS; ++i) {
    int idx = ALL_CHANNELS[i];
    setFilterDefaults(idx);  // Resets mixers, filters, reverbs, bitcrushers to default
  }
  
  // Step 2: Force all mixer gains to target (ensures smooth transitions are off)
  forceAllMixerGainsToTarget();
  
  // Step 3: Apply reset data from SMP to audio hardware
  const int channels[] = {1, 2, 3, 4, 5, 6, 7, 8, 11, 13, 14};
  const int numChannels = sizeof(channels) / sizeof(channels[0]);
  
  for (int i = 0; i < numChannels; i++) {
    int ch = channels[i];
    applySampleVoiceGain(ch);
    
    // Apply filters to hardware (setFilters reads from SMP.filter_settings and applies)
    setFilters(HCUT, ch, true);
    setFilters(LOWCUT, ch, true);
    setFilters(REVERB, ch, true);
    setFilters(BITCRUSHER, ch, true);
    setFilters(DETUNE, ch, true);
    setFilters(OCTAVE, ch, true);
    
    // Apply parameters to hardware (setParams reads from SMP.param_settings and applies)
    setParams(DELAY, ch);
    setParams(ATTACK, ch);
    setParams(DECAY, ch);
    setParams(SUSTAIN, ch);
    setParams(RELEASE, ch);
    
    // Update synth voice (only for channel 11)
    if (ch == 11) {
      updateSynthVoice(11);
    }
  }

  // Commit post-reset filter routing immediately.
  forceAllMixerGainsToTarget();
  
}

// Complete reset for NEW start - clears everything and loads fresh defaults
FLASHMEM void startNew() {
  if(patternFamilyBusy())return;
  extern bool subpatternsEnabled;
  subpatternsEnabled = false;
  resetFileSubpattern();
  // Declare all external variables at the beginning
  extern unsigned int samplePackID;
  extern double playNoteInterval;
  extern IntervalTimer playTimer;
  extern bool globalMutes[maxY];
  extern bool pageMutes[maxPages][maxY];
  extern bool songModeActive;
  extern bool preventPaintUnpaint;
  extern int patternMode;
  extern Mode draw;
  extern Mode bpmMode;
  extern Mode *currentMode;
  extern i2cEncoderLibV2 Encoder[NUM_ENCODERS];
  extern CRGB col[];
  extern bool isNowPlaying;
  extern CachedSample previewCache;
  
  // FULL reset: clear dynamic sample browser state
  sampleBrowserClearAll();
  // Clear any preview/cache state as well
  previewCache.valid = false;
  previewCache.lengthBytes = 0;
  previewCache.plen = 0;
  
  // 0. STOP PLAYBACK FIRST (if playing)
  if (isNowPlaying) {
    isNowPlaying = false;
    applyStereoChannelRouting();
  }
  
  // Visual feedback - clear display and show message
  FastLEDclear();
  drawText("NEW", 6, 8, CRGB(0, 255, 255));
  FastLEDshow();
  
  // 1. CLEAR ALL NOTES (all pages, all channels, all velocities, all probabilities)
  extern void clearPatternNotes();
  clearPatternNotes();
  
  // 2. RESET GLOBAL VARIABLES FIRST (before using GLOB.currentChannel)
  SMP.bpm = 100.0;
  GLOB.vol = 70;  // 0-100 range, default MAIN volume
  GLOB.velocity = 10;
  GLOB.currentChannel = 1;  // Set this FIRST before using it
  GLOB.page = 1;
  GLOB.edit = 1;
  GLOB.singleMode = false;
  GLOB.x = 1;
  GLOB.y = 1;
  
  // 2b. RESET ALL EEPROM SETTINGS TO DEFAULTS
  // Write defaults to EEPROM - globals will be reloaded on next boot
  // SETT>LEDS (panel count / rotation) stays — full reset should not undress the hardware.
  uint8_t preserveLedMode = EEPROM.read(EEPROM_DATA_START + 13);
  if (preserveLedMode < 1 || preserveLedMode > 4) preserveLedMode = DEFAULT_LED_MODE;
  EEPROM.write(EEPROM_DATA_START + 0,  1);    // recMode (MIC)
  EEPROM.write(EEPROM_DATA_START + 1,  1);    // clockMode (INT)
  EEPROM.write(EEPROM_DATA_START + 2,  2);    // transportMode (SEND)
  EEPROM.write(EEPROM_DATA_START + 3,  (uint8_t)-1);  // patternMode (OFF)
  EEPROM.write(EEPROM_DATA_START + 4, (uint8_t)-1);  // voiceSelect (OFF)
  EEPROM.write(EEPROM_DATA_START + 5,  2);    // fastRecMode (SENS)
  EEPROM.write(EEPROM_DATA_START + 58, 0xA5); // TRIG default already SENS
  EEPROM.write(EEPROM_DATA_START + 6,  0);    // recChannelClear (OFF)
  EEPROM.write(EEPROM_DATA_START + 7,  70);   // previewVol (0-100)
  EEPROM.write(EEPROM_DATA_START + 8,  1);    // flowMode (ON)
  EEPROM.write(EEPROM_DATA_START + 9,  10);   // micGain
  EEPROM.write(EEPROM_DATA_START + 10, (6 << 2)); // PPQN pulse: OFF, +, 24, CONT
  EEPROM.write(EEPROM_DATA_START + 30, 12);   // PPQN pulse width ms
  EEPROM.write(EEPROM_DATA_START + 11, 1);    // simpleNotesView (EASY)
  EEPROM.write(EEPROM_DATA_START + 12, 0);    // loopLength (OFF)
  EEPROM.write(EEPROM_DATA_START + 13, preserveLedMode);  // ledMode: keep SETT>LEDS
  EEPROM.write(EEPROM_DATA_START + 14, 2);    // Stored CONTROL default (P+VOL)
  EEPROM.write(EEPROM_DATA_START + 15, 13);   // lineOutLevelSetting (loudest clean)
  EEPROM.write(EEPROM_AUDIO_TWEAK_ADDR, 0);   // preview/line-out scale already current
  EEPROM.update(EEPROM_OUTPUT_DRIVE_ADDR,0);
  EEPROM.update(EEPROM_CODEC_BASS_ADDR,0);
  EEPROM.write(EEPROM_DATA_START + 16, 8);    // lineInLevel
  EEPROM.write(EEPROM_DATA_START + 17, 70);   // GLOB.vol
  EEPROM.write(EEPROM_DATA_START + 18, 0);    // cursorType
  EEPROM.write(EEPROM_DATA_START + 19, 0);    // cursor style (NORM)
  EEPROM.write(EEPROM_DATA_START + 20, 0);    // previewTriggerMode
  EEPROM.write(EEPROM_DATA_START + 21, 0);    // drawMode
  EEPROM.write(EEPROM_DATA_START + 22, 0);    // colorScheme
  EEPROM.write(EEPROM_DATA_START + 23, 0);    // stereoChannel
  EEPROM.write(EEPROM_DATA_START + 24, 2);    // midiSendMode (BOTH)
  EEPROM.write(EEPROM_DATA_START + 25, 0);    // ledStripEnabled (OFF)
  EEPROM.update(EEPROM_DATA_START+EEPROM_LGHT,6);
  EEPROM.update(EEPROM_DATA_START+EEPROM_LGHT+1,0);
  EEPROM.update(EEPROM_DATA_START+EEPROM_LGHT+2,1);
  EEPROM.update(EEPROM_DATA_START+EEPROM_LGHT+3,0xA5);
  EEPROM.write(EEPROM_DATA_START + 26, 64);   // ledBrightness
  EEPROM.write(EEPROM_DATA_START + 27, 1);    // spkrEnabled (ON)
  EEPROM.write(EEPROM_DATA_START + 55, 0xA5); // SPKR polarity migrate done
  EEPROM.write(EEPROM_DATA_START + 56, 1);   // REC HPF default (library high-pass ON)
  EEPROM.write(EEPROM_DATA_START + 57, 0);   // VOL USB preview default (OFF)
  EEPROM.write(EEPROM_DATA_START + 28, 1);    // midiNoteReceive
  EEPROM.write(EEPROM_DATA_START + 29, 0);    // transportSendDelayMs
  EEPROM.write(EEPROM_DATA_START + 31, 0);    // transportRcveDelayMs
  EEPROM.write(EEPROM_DATA_START + 32, 0);  // codecHfCut
  EEPROM.write(EEPROM_DATA_START + 33, 5);    // HFC format
  EEPROM.put(EEPROM_DATA_START + 34, (uint16_t)0x0006);  // drawRFullMuteCustomUnmuteMask
  EEPROM.write(EEPROM_DATA_START + 36, 0);    // childLockEnabled (OFF)
  EEPROM.write(EEPROM_DATA_START + 37, 1);    // MIDI pitch clamp (ON)
  EEPROM.write(EEPROM_DATA_START + 38, 10);   // mixGain14 (unity)
  EEPROM.write(EEPROM_DATA_START + 39, 10);   // mixGain58 (unity)
  EEPROM.write(EEPROM_DATA_START + 40, 10);   // mixGainSynth (unity)
  EEPROM.write(EEPROM_DATA_START + 41, 10);   // mixGainMaster (unity)
  EEPROM.write(EEPROM_DATA_START + 42, 0);     // voiceMode (OFF)
  EEPROM.write(EEPROM_DATA_START + 43, 0);     // fireVoice (OFF)
  EEPROM.write(EEPROM_DATA_START + 44, 8);     // fireLevel (8 particles)
  EEPROM.write(EEPROM_DATA_START + 45, 1);     // fireSize (1 cell)
  EEPROM.write(EEPROM_DATA_START + 46, 0);     // fireGravity (float up)
  EEPROM.write(EEPROM_DATA_START + 47, 8);     // fireColor (full voice colour)
  EEPROM.write(EEPROM_DATA_START + 48, 0);     // imageMode (OFF)
  EEPROM.write(EEPROM_DATA_START + 49, 1);     // eyesMode (1 min)
  EEPROM.write(EEPROM_DATA_START + 51, 1);     // SIDE voice (CH1)
  EEPROM.write(EEPROM_DATA_START + 52, 0);     // EXT clock source MIDI (not analog)
  EEPROM.write(EEPROM_DATA_START + 59, 0);     // PQ-I enabled, positive edge
  EEPROM.write(EEPROM_DATA_START + 53, 2);     // PQ-I: 4 PPQN, 1 ms hold-off
  EEPROM.write(EEPROM_DATA_START + 54, 0);     // MIDI WRTE (OFF)
  
  // Reload settings from EEPROM and apply to hardware
  extern void loadMenuFromEEPROM();
  extern void applyAudioSettingsFromGlobals();
  loadMenuFromEEPROM();
  applyAudioSettingsFromGlobals();
  
  // 3. RESET ALL FILTER/PARAMETER DATA (just data, no audio hardware yet)
  const int channels[] = {1, 2, 3, 4, 5, 6, 7, 8, 11, 13, 14};
  const int numChannels = sizeof(channels) / sizeof(channels[0]);
  
  for (int i = 0; i < numChannels; i++) {
    int ch = channels[i];
    
    // Reset filter data (no hardware calls)
    SMP.filter_settings[ch][HCUT] = (ch == 14) ? 14 : 32;
    SMP.filter_settings[ch][LOWCUT] = 0;
    SMP.filter_settings[ch][REVERB] = 0;
    SMP.filter_settings[ch][BITCRUSHER] = 0;
    SMP.filter_settings[ch][RES] = (ch == 14) ? 5 : 0;
    SMP.filter_settings[ch][DETUNE] = 16;
    SMP.filter_settings[ch][OCTAVE] = (ch >= 1 && ch <= 8) ? 24 : 16;
    SMP.filter_settings[ch][EFX] = 0;  // Sample mode
    
    // Reset parameter data (no hardware calls)
    // Default ADSR: delay=0, A=32, D=32, S=32, R=16 on synths 11/13 (ch14 303: D=10, S=0, R=6)
    SMP.param_settings[ch][DELAY] = 0;
    SMP.param_settings[ch][ATTACK] = 32;
    SMP.param_settings[ch][DECAY] = (ch == 14) ? 20 : 32;
    SMP.param_settings[ch][SUSTAIN] = (ch == 14) ? 20 : 32;
    SMP.param_settings[ch][RELEASE] = (ch == 11 || ch == 13 || ch == 14) ? 16 : 0;

    if (ch >= 1 && ch <= 8) {
      setSampleTimeStretch(ch, 11);
      setSampleVoiceGain(ch, 16);
      setSampleTrigMode(ch, 1);  // MULT
    }
    
    // Reset synth data (only for channels 11, 13-14)
    if (ch == 11) {
      extern void applySynthInstrumentPreset(int channel, int instrumentIdx);
      applySynthInstrumentPreset(11, 12);  // Default ch11 to DXBS (12)
      SMP.synth_settings[11][LFO_RATE] = 0;
      SMP.synth_settings[11][LFO_DEPTH] = 0;
      SMP.synth_settings[11][LFO_PHASE] = 0;
      SMP.synth_settings[11][ARP_STEP] = 16;
    } else if (ch == 13 || ch == 14) {
      SMP.synth_settings[ch][CUTOFF] = (ch == 13) ? 32 : 14;
      SMP.synth_settings[ch][RESONANCE] = (ch == 14) ? 5 : 0;
      SMP.synth_settings[ch][FILTER] = (ch == 14) ? 8 : 0;
      SMP.synth_settings[ch][CENT] = (ch == 13) ? 0 : 8;
      SMP.synth_settings[ch][SEMI] = 16;
      SMP.synth_settings[ch][INSTRUMENT] = 0;
      SMP.synth_settings[ch][FORM] = 0;
      SMP.synth_settings[ch][LFO_RATE] = 0;
      SMP.synth_settings[ch][LFO_DEPTH] = 0;
      SMP.synth_settings[ch][LFO_PHASE] = 0;
      SMP.synth_settings[ch][ARP_STEP] = 16;
    }
  }
  
  // 4. CLEAR ALL MUTE STATES
  for (int ch = 0; ch < maxY; ch++) {
    globalMutes[ch] = false;
    SMP.globalMutes[ch] = false;
    for (int page = 0; page < maxPages; page++) {
      pageMutes[page][ch] = false;
      SMP.pageMutes[page][ch] = false;
    }
    SMP.mute[ch] = 0;
  }
  unmuteAllChannels();
  
  // 5. CLEAR ALL SONG ARRANGEMENT
  for (int i = 0; i < 64; i++) {
    SMP.songArrangement[i] = 0;
  }
  
  // 6. CLEAR ALL SAMPLEPACK 0 (sp0) STATES - Remove all custom samples
  for (int i = 1; i < maxFiles; i++) {
    SMP.sp0Active[i] = false;
  }
  saveSp0StateToEEPROM();
  
  // 7. LOAD SAMPLEPACK 1 (fresh default samples)
  SMP.pack = 1;
  samplePackID = 1;
  EEPROM.put(0, (unsigned int)1);  // Save to EEPROM
  markSettingsBackupDirty();
  // Reset should overwrite everything (no SP0 preservation)
  loadSamplePack(1, false, false);
  
  // 8. UPDATE BPM AND TIMER
  syncBpmEncoderPositions();
  playNoteInterval = 60000000.0 / ((double)SMP.bpm * 4.0);
  playTimer.update(playNoteInterval);
  fillTimer.update(playNoteInterval / 4.0);
  bpmMode.pos[2] = getBpmClockPos();
  
  // 9. RESET WAVE FILE IDS to defaults
  for (int i = 1; i < maxFiles; i++) {
    SMP.wav[i].oldID = 0;   // folder 0
    SMP.wav[i].fileID = i;  // file index = voice index (1..8)
  }
  
  // 10. UPDATE LAST PAGE (should be 1 since no notes)
  updateLastPage();
  
  // 11. RESET PATTERN MODE FLAGS (before switching mode)
  songModeActive = false;
  SMP_PATTERN_MODE = false;  // patternMode=-1 means OFF
  patternMode = -1;  // OFF (matches EEPROM default)
  patternGlobalMix = false;
  
  // Reset paint/unpaint prevention flag
  preventPaintUnpaint = false;
  
  // 12. SWITCH TO DRAW MODE
  switchMode(&draw);
  feedbackIsNew = true;
  feedbackStarted = millis();
  feedbackDuration = 300;
  applyDrawSingleYEncoderLimits();
  
  // 13. SYNC ENCODERS WITH CURRENT POSITION
  // Force encoder positions to match reset state
  Encoder[0].writeMax((int32_t)maxY);
  Encoder[0].writeMin((int32_t)1);
  Encoder[0].writeCounter((int32_t)GLOB.y);       // Y position (channel)
  Encoder[1].writeCounter((int32_t)GLOB.edit);    // Page
  Encoder[2].writeCounter((int32_t)maxfilterResolution);  // Filter/velocity
  Encoder[3].writeCounter((int32_t)GLOB.x);       // X position
  
  // Update currentMode positions to match
  currentMode->pos[0] = GLOB.y;
  currentMode->pos[1] = GLOB.edit;
  currentMode->pos[2] = maxfilterResolution;
  currentMode->pos[3] = GLOB.x;
  
  // Set encoder colors to match channel 1
  Encoder[0].writeRGBCode(CRGBToUint32(col[GLOB.currentChannel]));
  Encoder[3].writeRGBCode(CRGBToUint32(col[GLOB.currentChannel]));
  
  // 14. RESET ALL AUDIO EFFECTS/FILTERS TO CLEAN DEFAULTS
  resetAllAudioEffects();

  extern void resetAllChannelVolumesToDefault();
  resetAllChannelVolumesToDefault();

  // 14b. Ensure all filter pages (including DELAY, LFO, ARP, synth presets) are reset and applied.
  // Same path as FILTERMODE "0002" (all filter pages for each voice).
  extern void setAllFilterPagesDefaultValues(int ch);
  extern uint8_t filterPage[NUM_CHANNELS];
  for (int i = 0; i < numChannels; i++) {
    int ch = channels[i];
    filterPage[ch] = 0;
    setAllFilterPagesDefaultValues(ch);
  }
  
  // 15. FORCE DISPLAY REFRESH
  // Clear any stale display data and force a complete redraw
  FastLEDclear();
  FastLEDshow();
  
  // 16. AUTOSAVE EMPTY STATE
  // Drop any corrupt/stale autosave first, then write a known-empty file.
  extern void deleteAutosaveFile();
  extern void savePattern(bool autosave);
  deleteAutosaveFile();
  savePattern(true);
  
}

int getFolderNumber(int value) {
  int folder = floor(value / 100);
  if (folder > FOLDER_MAX) folder = FOLDER_MAX;
  if (folder <= 0) folder = 0;
  return folder;
}

// Function to get a note from a given step and channel

/***************/
/**** INTRO ****/
/***************/

FLASHMEM static bool logoWaveTouches(unsigned int x, int wavePixelY, int logoStartX) {
  for (int dy = -1; dy <= 1; dy++) {
    for (int dx = -1; dx <= 1; dx++) {
      const int logoX = (int)x + dx - logoStartX;
      const int logoY = wavePixelY + dy - 1;
      if (logoX >= 0 && logoX < (int)MATRIX_WIDTH &&
          logoY >= 0 && logoY < (int)maxY &&
          logo16_on_P(logo_rows, (uint8_t)logoX, (uint8_t)logoY)) {
        return true;
      }
    }
  }
  return false;
}

FLASHMEM static void drawLogoWavePixel(unsigned int x, float waveY, CRGB baseColor,
                                       int logoStartX, float logoFade,
                                       float sineFade, float fadeOut) {
  // Split each curve between neighbouring LEDs instead of rounding its Y.
  const int firstY = (int)floorf(waveY);
  const float fraction = waveY - firstY;
  for (int i = 0; i < 2; i++) {
    const int pixelY = firstY + i;
    if (pixelY < 1 || pixelY > (int)maxY) continue;
    const float coverage = i ? fraction : 1.0f - fraction;
    const float contourScale =
        logoWaveTouches(x, pixelY, logoStartX) ? (1.0f - 0.90f * logoFade) : 1.0f;
    const float level = sineFade * fadeOut * contourScale * coverage;
    if (level <= 0.0f) continue;
    CRGB color = baseColor;
    color.nscale8((uint8_t)constrain((int)roundf(255.0f * level), 0, 255));
    if (color.r | color.g | color.b) light(x, (unsigned int)pixelY, color);
  }
}

// Shared logo+sine frame. holdNoFadeOut keeps full brightness after fade-in
// (INFO loop); boot mode still fades everything out at the end.
FLASHMEM static void drawLogoAnimationFrame(unsigned long elapsedMs, bool holdNoFadeOut, bool wavesOnly) {
  extern void light(unsigned int x, unsigned int y, CRGB color);

  const unsigned long fadeOutStart = phase1Duration + phase2Duration;
  const float sineFade = constrain(
      (float)elapsedMs / (float)phase1Duration, 0.0f, 1.0f);
  const float logoFade = wavesOnly ? 0.0f : constrain(
      ((float)elapsedMs - (float)phase1Duration) /
          (float)phase2Duration,
      0.0f, 1.0f);
  const float fadeOut = holdNoFadeOut
      ? 1.0f
      : ((elapsedMs <= fadeOutStart)
             ? 1.0f
             : constrain(
                   1.0f - ((float)(elapsedMs - fadeOutStart) /
                               (float)phase3Duration),
                   0.0f, 1.0f));

  // Continuous motion time so INFO can keep scrolling after fade-in.
  const float timeSec = (float)elapsedMs * 0.001f;
  const float hueProgress = fmodf(timeSec * 0.22f, 1.0f);
  const float amplitude =
      3.1f + 0.45f * sinf(timeSec * 1.4f);
  const float centerY = ((float)maxY + 1.0f) * 0.5f;
  const float whiteYOffset = -0.85f;  // matrix Y grows downward → negative = up
  const float blueYOffset = 0.85f;
  const float blueXPhaseOffset = 0.55f;
  const float widthDenominator = (maxX > 1) ? (float)(maxX - 1) : 1.0f;
  const int logoStartX =
      ((int)maxX - (int)MATRIX_WIDTH) / 2 + 1;

  // White travels faster so the two waves keep changing their overlap.
  const float whiteTravel = timeSec * 5.4f;
  const float blueTravel = timeSec * 2.6f;

  for (unsigned int x = 1; x <= maxX; x++) {
    const float xNorm = (float)(x - 1) / widthDenominator;
    const float xPhase = xNorm * 4.0f * (float)M_PI;

    // Darker dual sines; blue first so white stays readable on overlap.
    drawLogoWavePixel(
        x,
        centerY + blueYOffset +
            amplitude * sinf(xPhase + blueXPhaseOffset - blueTravel),
        CRGB(3, 8, 28),
        logoStartX, logoFade, sineFade, fadeOut);
    drawLogoWavePixel(
        x,
        centerY + whiteYOffset +
            amplitude * sinf(xPhase - whiteTravel),
        CRGB(26, 26, 26),
        logoStartX, logoFade, sineFade, fadeOut);
  }

  if (wavesOnly) return;

  const uint8_t logoBrightness = (uint8_t)constrain(
      (int)roundf(255.0f * logoFade * fadeOut), 0, 255);
  for (uint8_t y = 0; y < maxY; y++) {
    for (uint8_t x = 0; x < MATRIX_WIDTH; x++) {
      if (logo16_on_P(logo_rows, x, y)) {
        CRGB color = getLogoPixelColor(x, y, hueProgress);
        color.nscale8(logoBrightness);
        if (logoBrightness > 0) {
          light((unsigned int)(logoStartX + x), y + 1, color);
        }
      }
    }
  }
}

FLASHMEM void appDrawIntroWaves(uint32_t elapsedMs) {
  drawLogoAnimationFrame(elapsedMs + phase1Duration, true, true);
}

static bool demoAnimationActive = false;
static bool demoAnimationExiting = false;
static uint32_t demoAnimationStarted = 0;
static uint32_t demoAnimationLastFrame = 0;
static uint32_t demoAnimationLastTouch = 0;
static const char demoAnimationText[] = "MATZE SAMPLER";
static const int demoTextScale = 2;

FLASHMEM void startDemoAnimation() {
  if (isNowPlaying) pause(true);
  allOff();
  stopAllSetWavPreviewAudio();
  // Clear encoder action state; DEMO launches from INFO via touch3 / button C.
  buttons[3] = 0;
  pressed[3] = false;
  isPressed[3] = false;
  buttonState[3] = IDLE;
  demoAnimationStarted = millis();
  demoAnimationLastFrame = demoAnimationStarted - 33u;
  demoAnimationLastTouch = demoAnimationStarted - 5u;
  demoAnimationExiting = false;
  demoAnimationActive = true;
}

FLASHMEM bool serviceDemoAnimation() {
  if (!demoAnimationActive) return false;
  const uint32_t now = millis();
  if (now - demoAnimationLastTouch >= 5u) {
    demoAnimationLastTouch = now;
    const bool down = readTouch1Pressed(); // external panel maps this to BUTTON_A
    if (down) demoAnimationExiting = true;
    if (demoAnimationExiting && !down) {
      // Consume the release here so it cannot also toggle SINGLE / leave INFO.
      demoAnimationActive = false;
      FastLEDclear();
      FastLEDshow();
      menuRequestFullRedraw();
      noteUserActivity();
      return true;
    }
  }
  if (demoAnimationExiting || now - demoAnimationLastFrame < 33u) return true;
  demoAnimationLastFrame = now;
  int width = 0;
  for (const char *c = demoAnimationText; *c; ++c) width += (toern_demo::glyphWidth(*c, alphabet[*c - 32][0]) + 1) * demoTextScale;
  const auto frame = toern_demo::frame(now - demoAnimationStarted, maxX, width);
  FastLEDclear();
  if (frame.phase == toern_demo::Phase::Nyan) {
    drawFlyingCatFrame(frame.elapsed, CRGB(170,62,105));

  } else {
    drawLogoAnimationFrame(now - demoAnimationStarted, true, true);
    int x = frame.x;
    for (const char *c = demoAnimationText; *c; ++c) {
      CRGB color = CRGB::Red;
      if (frame.phase == toern_demo::Phase::White) color = CRGB::White;
      if (frame.phase == toern_demo::Phase::Rainbow)
        color = CHSV((uint8_t)(x * 12 + (now - demoAnimationStarted) / 25u), 255, 255);
      const auto &glyph = alphabet[*c - 32];
      const int glyphWidth = toern_demo::glyphWidth(*c, glyph[0]);
      for (int col = 0; col < glyphWidth; ++col) {
        const uint8_t bits = *c == 'M' ? toern_demo::mColumns[col] : glyph[col + 1];
        for (int row = 0; row < 5; ++row) {
          if (!(bits & (1u << row))) continue;
          for (int dx = 0; dx < demoTextScale; ++dx)
            for (int dy = 0; dy < demoTextScale; ++dy)
              light(x + col * demoTextScale + dx, 4 + (4 - row) * demoTextScale + dy, color);
        }
      }
      x += (glyphWidth + 1) * demoTextScale;
    }
  }
  FastLEDshow();
  return true;
}

// ----- Run the Animation Once (Called in setup) -----
FLASHMEM void runAnimation() {
  for (uint16_t i = 0; i < NUM_LEDS; i++) {
    leds[i] = CRGB::Black;
  }
  FastLEDshow();

  unsigned long startTime = millis();
  unsigned long lastFrameTime = millis();

  while (true) {
    unsigned long currentTime = millis();
    unsigned long elapsed = currentTime - startTime;

    if (currentTime - lastFrameTime < (unsigned long)RefreshTime) {
      yield();
      continue;
    }
    lastFrameTime = currentTime;

    if (elapsed > totalAnimationTime) {
      elapsed = totalAnimationTime;
    }

    for (uint16_t i = 0; i < NUM_LEDS; i++) {
      leds[i] = CRGB::Black;
    }
    drawLogoAnimationFrame(elapsed, false, false);
    FastLEDshow();

    if (elapsed >= totalAnimationTime) {
      break;
    }
  }

  for (uint16_t i = 0; i < NUM_LEDS; i++) {
    leds[i] = CRGB::Black;
  }
  FastLEDshow();
}

// ETC → INFO (encoder 4 / 0001): fade in, then keep animating until the same
// button is pressed again. No fade-out while held open.
FLASHMEM void runInfoLogoAnimationLoop() {
  extern bool pressed[NUM_ENCODERS];
  extern bool isPressed[NUM_ENCODERS];
  extern uint8_t buttons[NUM_ENCODERS];
  extern ButtonState buttonState[NUM_ENCODERS];
  extern int currentEncoderIndex;
  extern void resetEtcInfoPageAnimation();

  // INFO starts from the short-release event (0001), so consume that event
  // without waiting on another I2C release callback inside this blocking loop.
  buttons[3] = 0;
  pressed[3] = false;
  isPressed[3] = false;
  buttonState[3] = IDLE;

  unsigned long startTime = millis();
  unsigned long lastFrameTime = 0;
  bool sawRelease = true;

  for (;;) {
    currentEncoderIndex = 3;
    Encoder[3].updateStatus();
    const bool down = pressed[3] || isPressed[3];
    if (!down) {
      sawRelease = true;
    } else if (sawRelease) {
      // Fresh press: exit immediately. Waiting here for the release callback
      // can deadlock the main thread while audio/serial interrupts keep running.
      break;
    }

    unsigned long currentTime = millis();
    if (currentTime - lastFrameTime < (unsigned long)RefreshTime) {
      yield();
      continue;
    }
    lastFrameTime = currentTime;

    for (uint16_t i = 0; i < NUM_LEDS; i++) {
      leds[i] = CRGB::Black;
    }
    drawLogoAnimationFrame(currentTime - startTime, true, false);
    FastLEDshow();
  }

  // Clear stale button edge state so checkMode doesn't re-fire or leave menu blank.
  buttons[3] = 0;
  pressed[3] = false;
  isPressed[3] = false;
  buttonState[3] = IDLE;

  for (uint16_t i = 0; i < NUM_LEDS; i++) {
    leds[i] = CRGB::Black;
  }
  FastLEDshow();
  resetEtcInfoPageAnimation();
  GLOB.singleMode = false;
  switchMode(&draw);
}


// DEMO scene artwork. The live instrument renderer belongs to the Touchy app.
FLASHMEM void drawFlyingCatFrame(unsigned long now, CRGB tint) {
  const int phase = (now / 250) % 4;
  const int x0 = (int)lroundf((int)maxX - 20 - ((int)maxX / 5) * (1.0f - cosf(now * PI / 3000.0f)) * .5f);
  const int top = (int)lroundf(14.0f + .65f * sinf(now * PI / 1800.0f));
  // Reference sprite, mirrored to face right: 21 wide by 11 high.
  static const char *sprite[11] = {
    "     BBBBBBBBBBBB    ",
    "    BCCCCCCCCCCCCB   ",
    "    BCEEFEEFDEEECB D ",
    "OO  BCEFEFEDGDFECBDGD",
    "OLO BCEEEEEDGGDDDDGGD",
    " OLOBCEEEEEDGGGGGGGGD",
    "  OLBCEEFEEDGKJGGKJGD",
    "  OOBCFEEEEDEJJGGJJED",
    "   DBCCCCCCCDGGGGGGD ",
    "    OLOBOLOBOLODOLO  ",
    "    OLL LLO OLL LLO  "
  };
  static const CRGB rainbow[6] = {
    CRGB(215,2,29), CRGB(255,144,36), CRGB(255,255,0),
    CRGB(65,255,76), CRGB(0,191,255), CRGB(212,38,255)
  };
  char animated[11][21];
  for (int y=0; y<11; y++) memcpy(animated[y], sprite[y], 21);
  // Tail root stays attached; only the bend changes through up/level/down/level.
  static const char *tails[3][5] = {
    {"OO  ","OLO "," OLO","  OL","  OO"},
    {"    ","OO  ","OLLO"," OLL","  OO"},
    {"    ","    "," OOO","OLLL","OOOO"}
  };
  static const uint8_t tailPose[4] = {0,1,2,1};
  for (int y=0; y<5; y++) memcpy(animated[y+3], tails[tailPose[phase]][y], 4);
  static const char *toes[4] = {"OLL","OLO","LLO","OLO"};
  for (int leg=0; leg<4; leg++) {
    const int x=4+leg*4;
    memcpy(animated[9]+x, "OLO", 3);
    memcpy(animated[10]+x, toes[(phase+(leg%2)*2)%4], 3);
  }
  for (int x = 1; x <= (int)maxX; x++) {
    const int wave = (int)lroundf(.65f * sinf(x * .6f - now * PI / 600.0f));
    for (int y = 1; y <= 16; y++) {
      CRGB color = CRGB::Black;
      const int row = top - 4 + wave - y;
      if (x < x0 + 5 && row >= 0 && row < 6) color = rainbow[row];
      const int sx = x - x0, sy = top - y;
      if (sx >= 0 && sx < 21 && sy >= 0 && sy < 11) {
        switch (animated[sy][sx]) {
          case 'B': color = CRGB(72,30,5); break;
          case 'C': color = CRGB(170,86,22); break;
          case 'D': case 'J': color = CRGB::Black; break;
          case 'E': color = tint; break;
          case 'F': color = CRGB(255,4,94); break;
          case 'G': color = CRGB(48,48,56); break;
          case 'L': color = CRGB(112,112,124); break;
          case 'O': color = CRGB(28,28,36); break;
          case 'K': color = CRGB(200,195,170); break;
        }
      }
      light(x, y, CRGB(color.r / 2, color.g / 2, color.b / 2));
    }
  }
}
