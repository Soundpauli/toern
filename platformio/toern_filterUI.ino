extern const uint8_t filterPageCount[NUM_CHANNELS];
extern uint8_t filterPage[NUM_CHANNELS];

// Defined in toern_parameters.ino — resets CUT/RES/FLT/SEMI/CENT/FORM when ch11 instrument changes.
void applySynthInstrumentPreset(int channel, int instrumentIdx);

static bool channelHasFreeverb(uint8_t chan) {
  return !(chan == 3 || chan == 5);
}

DMAMEM unsigned long lastEncoderChange[4] = { 0, 0, 0, 0 };

int8_t lastChangedEncoder = -1;
DMAMEM unsigned long lastInteraction = millis();  // global timestamp
const unsigned long FILTER_INTERACTION_TIMEOUT = 1000; // ms before reverting to initial view

DMAMEM bool showSingleFilter[4] = { false, false, false, false };

static inline bool isWideFilterView2B() {
  extern int ledModules;
  extern bool ledModulesRotated;
  return (ledModules == 2 && ledModulesRotated && maxX > MATRIX_WIDTH);
}

static inline void getFilterSliderCols(uint8_t sliderIndex, uint8_t &x0, uint8_t &x1) {
  if (isWideFilterView2B()) {
    // 2B fine layout across 32px:
    // col1 one px right, col4 one px left -> [5,6], [12,13], [20,21], [27,28]
    static const uint8_t wideCols[4][2] = {
      { 5, 6 }, { 12, 13 }, { 20, 21 }, { 27, 28 }
    };
    uint8_t idx = (sliderIndex < 4) ? sliderIndex : 3;
    x0 = wideCols[idx][0];
    x1 = wideCols[idx][1];
  } else {
    x0 = sliderCols[sliderIndex][0];
    x1 = sliderCols[sliderIndex][1];
  }

  if (x0 < 1) x0 = 1;
  if (x1 < x0) x1 = x0;
  if (x1 > maxX) x1 = maxX;
}

uint8_t scaleToDisplay(const SliderDefEntry& meta, uint8_t val) {
  return (meta.displayRange < meta.maxValue) ? constrain(mapf(val, 0, meta.maxValue, 0, meta.displayRange - 1), 0, meta.displayRange - 1) : val;
}

// DTNE / CENT / SEMI / ARP: 0..32 center 16. Sample OCTV: 0..48 center 24 (ch13/14 OCTV: 0..32 center 16).
static inline bool isBipolarCenteredParam(const SliderDefEntry& meta) {
  if (meta.arr == ARR_GAIN) return true;
  if (meta.arr == ARR_FILTER && meta.idx == DETUNE && meta.maxValue == 32) return true;
  if (meta.arr == ARR_FILTER && meta.idx == OCTAVE && (meta.maxValue == 48 || meta.maxValue == 32)) return true;
  if (meta.arr == ARR_SYNTH && (meta.idx == CENT || meta.idx == SEMI) && meta.maxValue == 32) return true;
  if (meta.arr == ARR_SYNTH && meta.idx == ARP_STEP && meta.maxValue == 32) return true;
  return false;
}

static inline int bipolarCenter(const SliderDefEntry& meta) {
  if (meta.arr == ARR_FILTER && meta.idx == OCTAVE) return (int)meta.maxValue / 2;
  return 16;
}

#define MAX_FILTER_RESOLUTION 32.0
#define FILTER_BYPASS MAX_FILTER_RESOLUTION
#define FILTER_WET 0
#define FILTER_MID (MAX_FILTER_RESOLUTION / 2)
#define PARAM_COUNT 6  // Number of valid params, must include RELEASE (index 5)

// Read raw setting; sample OCTV allows 0..48, most others 0..32.
uint8_t readSetting(SettingArray arr, int8_t idx, uint8_t chan) {
  //if (idx < 0) return 0;
  uint8_t raw = 0;
  switch (arr) {
    case ARR_FILTER: {
      const int hi = (idx == OCTAVE && chan >= 1 && chan <= 8) ? 48 : (int)MAX_FILTER_RESOLUTION;
      raw = constrain((int)lroundf(filterSetting(chan, idx)), 0, hi);
      break;
    }
    case ARR_SYNTH: raw = constrain(SMP.synth_settings[chan][idx], 0, MAX_FILTER_RESOLUTION); break;
    case ARR_PARAM: raw = constrain(SMP.param_settings[chan][idx],
        idx == SUSTAIN ? toern_audio::sustainSliderMin(chan) : 0, MAX_FILTER_RESOLUTION); break;
    case ARR_STRETCH: raw = chan >= 1 && chan <= 8 ? sampleTimeStretch[chan] : 0; break;
    case ARR_GAIN: raw = sampleVoiceGainSlider(chan); break;
    case ARR_TRIG: raw = sampleTrigModeSlider(chan); break;
    default: return 0;
  }
  return raw;
}

// Full parameter name centered — 5px font at y=12 → rows 12–16 (top on y=16).
void drawSliderName(uint8_t x0, uint8_t x1, const char* name, CRGB filtercol) {
  /*int len = strlen(name);
  const uint8_t charW = 3;
  int totalW = charW * len;
  int cx = (x0 + x1) / 2;
  int tx = cx - totalW/2;
  if (tx < 0)           tx = 0;
  if (tx + totalW > 16) tx = 16 - totalW;*/

  // CLEAR headline band
  for (int x = 1; x <= (int)maxX; ++x) {
    light(x, 12, CRGB::Black);
    light(x, 13, CRGB::Black);
    light(x, 14, CRGB::Black);
    light(x, 15, CRGB::Black);
    light(x, 16, CRGB::Black);
  }

  int textPixelWidth = 0;
  for (int i = 0; name[i] != '\0'; ++i) {
    if (name[i] >= 32 && name[i] <= 126) {
      textPixelWidth += alphabet[name[i] - 32][0] + 1;
    }
  }

  // Center on full width (same rounding as handbook preview: +1, not +3).
  int tx = ((int)maxX - textPixelWidth + 1) / 2;
  if (tx < 1) tx = 1;
  if (tx + textPixelWidth - 1 > (int)maxX) tx = (int)maxX - textPixelWidth + 1;
  if (tx < 1) tx = 1;
  drawText(name, tx, 12, filtercol);
}

FLASHMEM void drawCornerValueCustom(uint8_t encoderIndex, uint8_t val, const SliderDefEntry& meta) {
  // Special case: Channel 11 WAVE slider (encoder 0) should be at x=6
  uint8_t chan = GLOB.currentChannel;
  uint8_t x;

  bool dualPanel = isWideFilterView2B();

  if (dualPanel) {
    // In 2/2B modes, keep value near the active slider (not at display edges):
    // left pair -> +4px from right slider edge, right pair -> -4px from left slider edge.
    uint8_t sx0, sx1;
    getFilterSliderCols(encoderIndex, sx0, sx1);
    int desiredX = (encoderIndex < 2) ? ((int)sx1 + 4) : ((int)sx0 - 10);
    x = (uint8_t)constrain(desiredX, 1, (int)maxX - 6);
  } else if (chan == 11 && encoderIndex == 0 && meta.arr == ARR_FILTER && meta.idx == FILTER_WAVEFORM) {
    x = 6;
  } else {
    x = (encoderIndex < 2) ? 10 : 2;
  }
  uint8_t y = 5;
  const uint8_t h = 7;

  char buf[8];
  uint8_t shownVal = scaleToDisplay(meta, val);
  const bool bipolar = isBipolarCenteredParam(meta);
  bool timeLabel = false;

  if (meta.arr == ARR_PARAM && meta.idx == DELAY) {
    timeLabel = true;
    snprintf(buf, sizeof(buf), "%s", voiceDelayLabelForSlider(val));
  } else if (meta.arr == ARR_PARAM && (meta.idx == ATTACK || meta.idx == DECAY || meta.idx == SUSTAIN
      || meta.idx == RELEASE)) {
    timeLabel = true;
    int ms = 0;
    if (meta.idx == SUSTAIN) {
      snprintf(buf, sizeof(buf), "%d%%", (int)lroundf(mapf((float)val, 0.0f, 32.0f, 0.0f, 100.0f)));
      timeLabel = true;
    } else {
      if (meta.idx == ATTACK) ms = (int)lroundf(getAttackDuration(GLOB.currentChannel));
      else if (meta.idx == DECAY) ms = (int)lroundf(mapf((float)val, 0.0f, 32.0f, 0.0f, maxParamVal[DECAY]));
      else if (meta.idx == RELEASE) ms = (int)lroundf(mapf((float)val, 0.0f, 32.0f, 0.0f, maxParamVal[RELEASE]));
      if (ms >= 10000) snprintf(buf, sizeof(buf), "%ds", ms / 1000);
      else if (ms >= 1000) snprintf(buf, sizeof(buf), "%d.%ds", ms / 1000, (ms % 1000) / 100);
      else snprintf(buf, sizeof(buf), "%dms", ms);
    }
  } else if (meta.arr == ARR_STRETCH) {
    if (val == 11) snprintf(buf, sizeof(buf), "OFF");
    else if (val < 11) snprintf(buf, sizeof(buf), "-%u%%", 10 - val);
    else snprintf(buf, sizeof(buf), "+%u%%", val - 12);
  } else if (meta.displayMode == DISPLAY_ENUM && shownVal < meta.displayRange && meta.enumNames && meta.enumNames[shownVal]) {
    snprintf(buf, sizeof(buf), "%s", meta.enumNames[shownVal]);
  } else if (bipolar) {
    // Sample DTNE: cents. Sample OCTV: whole semis (val − 24). CENT/SEMI: val − 16.
    if (meta.arr == ARR_GAIN) {
      const int gain = (int)val - 16;
      if (gain == 0) snprintf(buf, sizeof(buf), "0");
      else snprintf(buf, sizeof(buf), "%+d", gain);
    } else if (meta.arr == ARR_FILTER && meta.idx == DETUNE) {
      int cents = (int)lroundf(mapf((float)val, 0.0f, 32.0f, -100.0f, 100.0f));
      snprintf(buf, sizeof(buf), "%d", cents);
    } else if (meta.arr == ARR_FILTER && meta.idx == OCTAVE) {
      snprintf(buf, sizeof(buf), "%d", (int)val - bipolarCenter(meta));
    } else if (meta.arr == ARR_SYNTH && meta.idx == ARP_STEP) {
      int off = (int)val - 16;
      if (off == 0) snprintf(buf, sizeof(buf), "OFF");
      else snprintf(buf, sizeof(buf), "%+d", off);
    } else {
      snprintf(buf, sizeof(buf), "%d", (int)val - 16);  // CENT / SEMI
    }
  } else {
    snprintf(buf, sizeof(buf), "%u", shownVal);
  }

  // ─── Color according to value ───
  CRGB baseColor = filterColors[filterPage[chan]][encoderIndex];
  CRGB dimmed = baseColor;
  dimmed.nscale8(64);
  uint8_t blendVal = mapf(val, 0, meta.maxValue, 0, 255);
  // RES / BITC: 0 = green (safe/off), 32 = red (max). Others keep red→green with value.
  const bool dangerHighFlip =
      (meta.arr == ARR_FILTER && (meta.idx == RES || meta.idx == BITCRUSHER))
      || (meta.arr == ARR_SYNTH && meta.idx == RESONANCE)
      || meta.arr == ARR_GAIN;
  CRGB textColor = dangerHighFlip ? blend(CRGB::Green, CRGB::Red, blendVal)
                                  : blend(CRGB::Red, CRGB::Green, blendVal);

  if (meta.arr == ARR_STRETCH || bipolar || timeLabel) {
    // Signed labels (e.g. -16, -10%) need a wider clear than the default 6px box.
    int width = -1;
    for (const char *p = buf; *p; ++p) width += alphabet[*p - 32][0] + 1;
    if (meta.arr == ARR_STRETCH) {
      textColor = val == 11 ? CRGB(100,100,100) : CRGB::Green;
    } else if (meta.arr == ARR_FILTER && meta.idx == OCTAVE) {
      // Full-octave marks (0, ±12, ±24) → white; other values keep red→green blend.
      const int semis = (int)val - bipolarCenter(meta);
      if (semis == 0 || semis == 12 || semis == -12 || semis == 24 || semis == -24)
        textColor = CRGB::White;
    } else if ((int)val == bipolarCenter(meta)) {
      textColor = CRGB::White;
    }
  }
  int width = -1;
  for (const char *p = buf; *p; ++p) width += alphabet[*p - 32][0] + 1;
  uint8_t sx0, sx1;
  getFilterSliderCols(encoderIndex, sx0, sx1);
  const bool fitsLeft = width <= (int)sx0 - 2;
  const bool fitsRight = width <= (int)maxX - sx1 - 1;
  if (fitsRight && (encoderIndex < 2 || !fitsLeft)) {
    x = sx1 + 2;
  } else if (fitsLeft) {
    x = sx0 - width - 1;
  } else {
    // Narrow layouts cannot always hold value + unit beside a two-pixel bar.
    // Temporarily use the headline band; the normal title returns on timeout.
    y = 12;
    if (width > (int)maxX && timeLabel && meta.arr == ARR_PARAM &&
        (meta.idx == ATTACK || meta.idx == DECAY || meta.idx == RELEASE)) {
      const char *msSuffix = strstr(buf, "ms");
      if (msSuffix) snprintf(buf, sizeof(buf), "%.1fs", atoi(buf) / 1000.0f);
      width = -1;
      for (const char *p = buf; *p; ++p) width += alphabet[*p - 32][0] + 1;
    }
    x = max(1, ((int)maxX - width) / 2 + 1);
    for (int px = 1; px <= (int)maxX; ++px)
      for (int py = 12; py <= 16; ++py) light(px, py, CRGB::Black);
  }
  // Clear only the final text rectangle, never the active slider columns.
  if (y != 12)
    for (int px = x; px < x + width && px <= (int)maxX; ++px)
      for (int py = y - 1; py < y + h - 1; ++py) light(px, py, CRGB::Black);
  drawText(buf, x, y, textColor);
}

FLASHMEM void drawVerticalSlider(uint8_t x0, uint8_t x1, uint8_t val, uint8_t maxVal, CRGB baseColor, bool lowHighSlider = false, uint8_t sliderIndex = 0, uint8_t page = 0, bool switchtype = false) {
  const uint8_t displayResolution = 10;
  uint8_t displayVal;
  if (switchtype) {
    displayVal = (val == 0 ? 1 : displayResolution);
  } else {
    displayVal = mapf(val, 0, maxVal, 1, displayResolution);
    displayVal = constrain(displayVal, 1, displayResolution);
  }

  // ─── Dim and blend base color by value (no fading) ───
  uint8_t blendVal = mapf(val, 0, maxVal, 0, 255);
  CRGB color = blend(CRGB::Black, baseColor, blendVal);

  // Determine if this slider is the defaultFastFilter for the current channel
  bool isDefaultFast = false;
  uint8_t chan = GLOB.currentChannel;
  if (chan < NUM_CHANNELS) {
    if (sliderDef[chan][page][sliderIndex].arr == defaultFastFilter[chan].arr &&
        sliderDef[chan][page][sliderIndex].idx == defaultFastFilter[chan].idx) {
      isDefaultFast = true;
    }
  }

  // Centered bipolar params at neutral; TIME OFF at 11.
  bool isDetuneOctaveAtMiddle = false;
  if (chan < NUM_CHANNELS) {
    if (sliderDef[chan][page][sliderIndex].arr == ARR_STRETCH && val == 11) {
      isDetuneOctaveAtMiddle = true;
    }
    const auto &metaMid = sliderDef[chan][page][sliderIndex];
    if (isBipolarCenteredParam(metaMid) && (int)val == bipolarCenter(metaMid)) {
      isDetuneOctaveAtMiddle = true;
    }
  }

  for (uint8_t y = 1; y <= displayResolution; ++y) {
    CRGB c;
    if (y == displayVal) {
      if (isDefaultFast) {
        c = CRGB(255, 255, 0); // Yellow
      } else {
        c = CRGB::White;
      }
    } else if (switchtype) {
      // For switchtype, val is 0 or 1, displayVal is 1 or displayResolution
      c = (y < displayVal) ? CRGB::Green : CRGB::Red;
    } else if (lowHighSlider) {
      c = (y < displayVal) ? CRGB(148, 0, 211) : CRGB::Red; // Violet : Red
    } else {
      // Special case: DETUNE and OCTAVE at middle value show green at top
      if (isDetuneOctaveAtMiddle && y == 1) {
        c = CRGB::Green; // Green at top when at middle value
      } else {
        c = (y < displayVal) ? color : CRGB::Black;
      }
    }

    light(x0, y, c);
    light(x1, y, c);
  }
}

void initSliders(uint8_t page, uint8_t chan) {
  page = filterPage[chan];
  showFilterNames(chan);

  for (uint8_t i = 0; i < 4; ++i) {
    auto& d = sliderDef[chan][page][i];
    if (d.arr == ARR_NONE && d.idx == -1) {
      currentMode->pos[i] = 0;
      Encoder[i].writeMin((int32_t)0);
      Encoder[i].writeMax((int32_t)0);
      Encoder[i].writeCounter((int32_t)0);
      continue;
    }
    const auto& meta = sliderDef[chan][page][i];
    uint8_t val = 0;

    if (d.arr != ARR_NONE) {
      if (d.arr == ARR_PARAM && d.idx >= PARAM_COUNT) {
        continue;
      }

      val = readSetting(d.arr, d.idx, chan);
      
      
    }

    const int minValue = d.arr == ARR_PARAM && d.idx == SUSTAIN
        ? toern_audio::sustainSliderMin(chan) : 0;
    val = constrain(val, minValue, meta.maxValue);
    currentMode->pos[i] = val;
    currentMode->minValues[i] = minValue;
    Encoder[i].writeMin((int32_t)minValue);
    Encoder[i].writeMax((int32_t)(meta.maxValue));
    Encoder[i].writeCounter((int32_t)val);
  }

  showFilterPages(chan);
}

void slider(uint8_t page) {
  unsigned long now = millis();
  bool activeInteraction = (now - lastInteraction < FILTER_INTERACTION_TIMEOUT);
  if (!activeInteraction && lastChangedEncoder != -1) {
    lastChangedEncoder = -1;
    for (uint8_t i = 0; i < 4; ++i) {
      showSingleFilter[i] = false;
    }
  }
  uint8_t chan = GLOB.currentChannel;
  for (uint8_t i = 0; i < 4; ++i) {
    const auto& def = sliderDef[chan][page][i];
    if (def.arr == ARR_NONE && def.idx == -1) continue; // Skip rendering
    const auto& meta = sliderDef[chan][page][i];
    uint8_t val = constrain(currentMode->pos[i], 0, meta.maxValue);
    // lowHighSlider is true if (old logic) OR if maxValue == 2
    bool isLowHigh = false;
    bool switchtype = (def.arr == ARR_FILTER && def.idx == EFX) || (def.arr == ARR_FILTER && def.idx == ACTIVE); // or even others
    // Skip drawing if interaction is active and this isn't the last touched encoder
    if (activeInteraction && i != lastChangedEncoder) {
      // Clear the slider area so it disappears
      for (uint8_t y = 1; y <= 10; ++y) {
        uint8_t x0, x1;
        getFilterSliderCols(i, x0, x1);
        light(x0, y, CRGB::Black);
        light(x1, y, CRGB::Black);
      }
      continue;
    }

    //  Draw slider

    CRGB sliderColor = filterColors[page][i];
    bool reverbDisabled = (def.arr == ARR_FILTER && def.idx == REVERB && !channelHasFreeverb(chan));
    if (reverbDisabled) {
      sliderColor = CRGB(4, 4, 4);
    }

    uint8_t x0, x1;
    getFilterSliderCols(i, x0, x1);

    drawVerticalSlider(
      x0,
      x1,
      val,
      meta.maxValue,
      sliderColor,
      isLowHigh,
      i, // sliderIndex
      page, // pass page
      switchtype // switchtype (default for now)
    );
    showSingleFilter[i] = false;
    if (i == lastChangedEncoder && activeInteraction) {
      drawSliderName(x0,
                     x1,
                     def.name,
                     sliderColor);
      showSingleFilter[i] = true;
    }
  }

  // Show fallback filter names if no single filter is active
  bool allFalse = true;
  for (int i = 0; i < 4; ++i) {
    if (showSingleFilter[i]) {
      allFalse = false;
      break;
    }
  }

  if (allFalse) {
    showFilterNames(GLOB.currentChannel);
  }
}

void toggleDefaultFilterFromSlider(uint8_t page, uint8_t encoder) {
  auto& def = sliderDef[GLOB.currentChannel][page][encoder];
  uint8_t chan = GLOB.currentChannel;

  // Check if this encoder is already the active fast filter
  bool isCurrentlyActive = (defaultFastFilter[chan].arr == def.arr && 
                           defaultFastFilter[chan].idx == def.idx);

  if (isCurrentlyActive) {
    // Deselect the fast filter by setting it to ARR_NONE
    defaultFastFilter[chan].arr = ARR_NONE;
    defaultFastFilter[chan].idx = -1;
  } else {
    // Set as new default fast filter
    switch (def.arr) {
      case ARR_GAIN:
      case ARR_TRIG:
      case ARR_FILTER:
        defaultFastFilter[chan].arr = def.arr;
        defaultFastFilter[chan].idx = def.idx;
        break;

      case ARR_SYNTH:
        defaultFastFilter[chan].arr = def.arr;
        defaultFastFilter[chan].idx = def.idx;
        break;

      case ARR_PARAM:
        if (def.idx < PARAM_COUNT) {
          defaultFastFilter[chan].arr = def.arr;
          defaultFastFilter[chan].idx = def.idx;
        } else {
          return; // Don't update colors if we can't set it
        }
        break;

      default:
        return; // Don't update colors if we can't set it
    }
  }

  updateFilterEncoderColors();
}

void processAdjustments_new(uint8_t page) {
  uint8_t chan = GLOB.currentChannel;
  for (uint8_t i = 0; i < 4; ++i) {
    auto& d = sliderDef[chan][page][i];
    if (d.arr == ARR_NONE && d.idx == -1) continue; // Skip if ARR_NONE
    if (d.arr == ARR_PARAM && d.idx >= PARAM_COUNT) {
      continue;
    }

    const auto& meta = sliderDef[chan][page][i];
    uint8_t rawVal = constrain(currentMode->pos[i],
        d.arr == ARR_PARAM && d.idx == SUSTAIN ? toern_audio::sustainSliderMin(chan) : 0,
        meta.maxValue);
    currentMode->pos[i] = rawVal;
    uint8_t val = scaleToDisplay(meta, rawVal);
    uint8_t prev = readSetting(d.arr, d.idx, chan);
  
    if (val == prev) continue;

    switch (d.arr) {
      case ARR_FILTER:
          filterSetting(chan, d.idx) = currentMode->pos[i];
          setFilters(d.idx, chan, false);
        break;

      case ARR_SYNTH:
        SMP.synth_settings[chan][d.idx] = currentMode->pos[i];
        if (chan == 11 && d.idx == INSTRUMENT) {
          applySynthInstrumentPreset(chan, (int)constrain(currentMode->pos[i], 0, 12));
          initSliders(filterPage[chan], chan);
        }
        if ((chan == 13 || chan == 14) &&
            (d.idx == CUTOFF || d.idx == RESONANCE || d.idx == FILTER)) {
          extern void applyMonoSynthCrf(int ch);
          applyMonoSynthCrf(chan);
        }
        break;

      case ARR_PARAM:
        SMP.param_settings[chan][d.idx] = currentMode->pos[i];
        setParams(d.idx, chan);
        break;

      case ARR_STRETCH:
        setSampleTimeStretch(chan, currentMode->pos[i]);
        break;
      case ARR_GAIN:
        setSampleVoiceGain(chan, currentMode->pos[i]);
        break;
      case ARR_TRIG:
        setSampleTrigMode(chan, currentMode->pos[i]);
        break;

      default:
        break;
    }
    
  }
  
  if (GLOB.currentChannel == 11) updateSynthVoice(11);

}

FLASHMEM static void stepFilterPage(int delta) {
  const unsigned chan = GLOB.currentChannel;
  if (chan >= NUM_CHANNELS || filterPageCount[chan] == 0) return;
  const int count = filterPageCount[chan];
  const uint8_t next = (filterPage[chan] + delta % count + count) % count;
  if (next == filterPage[chan]) return;
  filterPage[chan] = next;
  filterDrawActive = false;
  filterDrawEndTime = 0;
  initSliders(next, chan);
  updateFilterEncoderColors();
}

extern bool readTouch2Pressed(void);

// Handle touch-triggered page switching and conditional update propagation
void setNewFilters() {
  static bool lastTouch = false;
  bool currTouch = readTouch2Pressed();
  uint8_t chan = GLOB.currentChannel;

  // Guard: skip filter processing for channels with no filter pages (avoids division-by-zero)
  if (chan >= NUM_CHANNELS || filterPageCount[chan] == 0) {
    lastTouch = currTouch;
    return;
  }

  static uint8_t lastFilterPage[NUM_CHANNELS] = {255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255};
  static uint8_t lastEncoderPos[4] = {255, 255, 255, 255};
  static uint8_t lastChannel = 255;
  static unsigned long lastRedrawTime = 0;
  // Throttle redraws to max once per 50ms (20 FPS, intentionally slower than main display RefreshTime)
  const unsigned long REDRAW_THROTTLE_MS = 50;

  // Reset encoder tracking when channel changes
  bool channelChanged = (chan != lastChannel);
  if (channelChanged) {
    lastChannel = chan;
    // Reset encoder position tracking to force redraw on channel change
    for (uint8_t i = 0; i < 4; ++i) {
      lastEncoderPos[i] = 255;
    }
  }

  bool pageChanged = (filterPage[chan] != lastFilterPage[chan]);
  if (currTouch && !lastTouch) {
    stepFilterPage(1);
    pageChanged = true;
    lastFilterPage[chan] = filterPage[chan];
  }
  lastTouch = currTouch;

  bool anyChanged = false;
  bool encoderPosChanged = false;
  for (uint8_t i = 0; i < 4; ++i) {
    auto& d = sliderDef[chan][filterPage[chan]][i];
    if (d.arr == ARR_NONE && d.idx == -1) continue; // Skip if ARR_NONE
    if (d.arr == ARR_PARAM && d.idx >= PARAM_COUNT) continue;
    uint8_t val = constrain(currentMode->pos[i],
        d.arr == ARR_PARAM && d.idx == SUSTAIN ? toern_audio::sustainSliderMin(chan) : 0,
        d.maxValue);
    uint8_t prev = readSetting(d.arr, d.idx, chan);
    
    // Check if encoder position changed (for redraw detection)
    if (currentMode->pos[i] != lastEncoderPos[i]) {
      encoderPosChanged = true;
      lastEncoderPos[i] = currentMode->pos[i];
    }
    
    if (val != prev) {
      showSingleFilter[i] = true;

      uint8_t x0, x1;
      getFilterSliderCols(i, x0, x1);
      drawSliderName(x0,
             x1,
                     d.name,
                     filterColors[filterPage[chan]][i]);

      anyChanged = true;
      lastEncoderChange[i] = millis();  // store activity timestamp
      lastInteraction = millis();
      lastChangedEncoder = i;
    }
  }

  // Check if interaction timeout has expired - need to force redraw to reset view
  unsigned long now = millis();
  bool timeoutExpired = (lastInteraction > 0 && (now - lastInteraction) >= FILTER_INTERACTION_TIMEOUT);
  bool needsTimeoutCheck = (lastInteraction > 0 && !timeoutExpired); // Still waiting for timeout
  
  if (anyChanged) {
    processAdjustments_new(filterPage[chan]);
    showFilterPages(chan);
    lastRedrawTime = millis();
  } else if (pageChanged || encoderPosChanged || channelChanged || timeoutExpired) {
    // Redraw if page changed, encoder positions changed, channel changed, OR timeout expired
    // Throttle to prevent excessive redraws, but allow timeout checks through
    if (timeoutExpired || (now - lastRedrawTime >= REDRAW_THROTTLE_MS)) {
      showFilterPages(chan);
      lastRedrawTime = now;
      if (pageChanged) {
        lastFilterPage[chan] = filterPage[chan];
      }
    }
  } else if (needsTimeoutCheck) {
    // Periodically check for timeout even when nothing is changing
    // This ensures the view resets after 1 second of inactivity
    if (now - lastRedrawTime >= REDRAW_THROTTLE_MS) {
      showFilterPages(chan);
      lastRedrawTime = now;
    }
  }
}

void showFilterPages(uint8_t chan) {
  FastLEDclear();
  

  slider(filterPage[chan]);

  unsigned long now = millis();

  // ─── overlay corner values ───────────────────
  //for (uint8_t i = 0; i < 4; ++i) {
  if (now - lastInteraction < FILTER_INTERACTION_TIMEOUT && lastChangedEncoder >= 0 && lastChangedEncoder < 4) {
    uint8_t val = constrain(currentMode->pos[lastChangedEncoder],
                            0, sliderDef[chan][filterPage[chan]][lastChangedEncoder].maxValue);
    drawCornerValueCustom(lastChangedEncoder, val, sliderDef[chan][filterPage[chan]][lastChangedEncoder]);
  }

  // Include reset feedback before this renderer's early presentation.
  if (currentMode == &filterMode && (int32_t)(filterResetOverlayUntil - millis()) > 0) {
    drawFilterResetOverlay();
  }
  FastLEDshow();
}

void showFilterNames(uint8_t chan) {
    // Clear the entire headline area (y=12) before drawing to prevent brightness accumulation
  for (uint8_t x = 1; x <= maxX; ++x) {
        light(x, 12, CRGB::Black);
        light(x, 13, CRGB::Black);
        light(x, 14, CRGB::Black);
        light(x, 15, CRGB::Black);
        light(x, 16, CRGB::Black);
    }
    
    uint8_t page = filterPage[chan];
    for (uint8_t i = 0; i < 4; ++i) {
        const SliderDefEntry& def = sliderDef[chan][page][i];
        if (def.arr == ARR_NONE && def.idx == -1) continue;
        char abbrev[2] = { def.name[0], '\0' };
        CRGB color = filterColors[page][i];
        if (def.arr == ARR_FILTER && def.idx == REVERB && !channelHasFreeverb(chan)) {
          color = CRGB(4, 4, 4);
        }
        uint8_t ax, ax1;
        getFilterSliderCols(i, ax, ax1);
        if (ax > maxX) ax = maxX;
        drawText(abbrev, ax, 12, color);
    }
}

extern SliderDefEntry sliderDef[NUM_CHANNELS][5][4];
extern uint8_t filterPage[NUM_CHANNELS];

void updateFilterEncoderColors() {
  if (currentMode == &filterMode) {
    uint8_t chan = GLOB.currentChannel;
    uint8_t page = filterPage[chan];
    
    for (int i = 0; i < NUM_ENCODERS; i++) {
      CRGB color;
      
      // Check if this encoder controls the default fast filter
      bool isDefaultFast = false;
      if (chan < NUM_CHANNELS) {
        if (sliderDef[chan][page][i].arr == defaultFastFilter[chan].arr &&
            sliderDef[chan][page][i].idx == defaultFastFilter[chan].idx) {
          isDefaultFast = true;
        }
      }
      
      bool reverbDisabled = (sliderDef[chan][page][i].arr == ARR_FILTER &&
                             sliderDef[chan][page][i].idx == REVERB &&
                             !channelHasFreeverb(chan));

      if (isDefaultFast) {
        color = CRGB(255, 255, 0); // Bright yellow for default fast filter
        if (reverbDisabled) {
          color = CRGB(16, 16, 0);
        }
      } else {
        color = filterColors[page][i]; // Normal filter page color
        if (reverbDisabled) {
          color = CRGB(8, 8, 8);
        }
      }
      
      Encoder[i].writeRGBCode(CRGBToUint32(color));
    }
  }
}

// Handle touch-triggered page switching and conditional update propagation
