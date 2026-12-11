extern const unsigned int maxlen;
extern void triggerGridNote(unsigned int globalX, unsigned int y, bool allowMuted = false);
extern CRGB col[];
extern unsigned int beatForUI;
extern uint8_t lineOutLevelSetting;
extern bool SMP_FLOW_MODE;

#define LINEOUT_LEVEL_MIN 13
#define LINEOUT_LEVEL_MAX 31

extern uint8_t ledBrightness;  // Add extern declaration
extern bool ledModulesRotated;
#define LED_BRIGHTNESS_DEFAULT 64  // Default from EEPROM (range 3-255)

// Fast function to light a specific LED on a specific matrix
// matrixId: 0 = first matrix (left), 1 = second matrix, etc.
// x, y: coordinates within that matrix (1-16, 1-16)
void light_single(unsigned int matrixId, unsigned int x, unsigned int y, CRGB color) {
  if (matrixId >= LED_MODULES) return;  // Invalid matrix ID
  if (x < 1 || x > MATRIX_WIDTH || y < 1 || y > maxY) return;  // Out of bounds
  
  unsigned int matrixOffset = matrixId * 256;  // Each matrix has 256 LEDs
  unsigned int mappedX = x;
  unsigned int mappedY = y;

  // Optional panel orientation compensation for matrices that are physically rotated.
  // This rotates logical content 90° counterclockwise per panel.
  if (ledModulesRotated) {
    mappedX = (MATRIX_WIDTH + 1) - y;
    mappedY = x;
  }

  unsigned int index;
  
  // Calculate index within the matrix using serpentine pattern
  if (mappedY % 2 == 0) {
    // Even rows: right to left
    index = (MATRIX_WIDTH - mappedX) + (MATRIX_WIDTH * (mappedY - 1));
  } else {
    // Odd rows: left to right
    index = (mappedX - 1) + (MATRIX_WIDTH * (mappedY - 1));
  }
  
  // Scale color by virtual matrix brightness (software dimming)
  // This allows the global FastLED brightness to be 255 (for strip) while dimming the matrix
  if (ledBrightness < 255) {
    color.nscale8(ledBrightness);
  }
  
  // Add matrix offset and set LED
  index += matrixOffset;
  if (index < NUM_LEDS) { 
    leds[index] = color; 
  }
}

// General function to light an LED at global coordinates
void light(unsigned int x, unsigned int y, CRGB color) {
  if (y < 1 || y > maxY || x < 1 || x > maxX) return;
  
  // Determine which matrix (0-based) and local x coordinate within that matrix
  unsigned int matrixNum = (x - 1) / MATRIX_WIDTH;  // Which matrix (0, 1, 2, etc.)
  unsigned int localX = ((x - 1) % MATRIX_WIDTH) + 1;  // Position within that matrix (1-16)
  
  // Use the fast single-matrix function
  light_single(matrixNum, localX, y, color);
  // Note: yield() removed - now called once per frame in main loop to reduce jitter
}

// New indicator system colors
CRGB getIndicatorColor(char colorCode) {
  switch (colorCode) {
    case 'G': return CRGB(0, 255, 0);      // Green
    case 'R': return CRGB(255, 0, 0);      // Red
    case 'X': return CRGB(0, 0, 255);      // Blue
    case 'W': return CRGB(255, 255, 255); // White
    case 'O': return CRGB(255, 165, 0);    // Orange
    case 'H': return CRGB(0, 191, 255);    // Bright Blue
    case 'B': return CRGB(0, 150, 255);    // Teal for Pong speed
    case 'V': return CRGB(148, 0, 211);    // Violet
    case 'P': return CRGB(50, 0, 50);  // Pink
    case 'Y': return CRGB(255, 255, 0);   // Yellow
    case 'M': return CRGB(255, 0, 255);   // Magenta
    case 'C': return CRGB(0, 0, 0);        // Black (placeholder for CH)
    case 'U': return CRGB(GLOB.vol * GLOB.vol, 20 - GLOB.vol, 0); // Volume color
    case 'D': return CRGB(100, 0, 0);     // Dark Red
    case 'E': return CRGB(0, 100, 0);     // Dark Green
    case 'N': return CRGB(0, 255, 255);   // Cyan
    default: return CRGB(0, 0, 0);        // Default to black
  }
}

// Get current channel color for CH indicator
CRGB getCurrentChannelColor() {
  if (GLOB.currentChannel >= 0 && GLOB.currentChannel < 16) {
    return col_base[GLOB.currentChannel];
  }
  return CRGB(0, 0, 0);
}

// Apply highlighting to a color (brighter or darker)
CRGB applyHighlight(CRGB color, bool highlight) {
  if (highlight) {
    // Make brighter by increasing brightness
    return CRGB(
      min(255, color.r * 1.5),
      min(255, color.g * 1.5),
      min(255, color.b * 1.5)
    );
  } else {
    // Make darker by reducing brightness
    return CRGB(
      color.r * 0.5,
      color.g * 0.5,
      color.b * 0.5
    );
  }
}

// Normalize color to maximum brightness while preserving hue/ratios
CRGB normalizeToMaxBrightness(CRGB color) {
  // If color is black, return as is
  if (color.r == 0 && color.g == 0 && color.b == 0) {
    return color;
  }
  
  // Find the maximum channel value
  uint8_t maxChannel = max(max(color.r, color.g), color.b);
  
  // If already at max brightness (255), return as is
  if (maxChannel == 255) {
    return color;
  }
  
  // Scale all channels proportionally to make max channel = 255
  // This preserves the color ratios while maximizing brightness
  uint16_t r = ((uint16_t)color.r * 255) / maxChannel;
  uint16_t g = ((uint16_t)color.g * 255) / maxChannel;
  uint16_t b = ((uint16_t)color.b * 255) / maxChannel;
  
  return CRGB((uint8_t)r, (uint8_t)g, (uint8_t)b);
}

void getIndicatorXPositions(int encoderNum, int &x1, int &x2, int &x3) {
  if (encoderNum < 1 || encoderNum > NUM_ENCODERS) {
    x1 = x2 = x3 = 1;
    return;
  }

  // Stretch indicators across full width for any 2-module layout (2 and 2B).
  bool isWide = (ledModules == 2 && maxX > MATRIX_WIDTH);
  if (isWide) {
    // Exact wide positions (L-size spans 4 pixels):
    // E1: 4,5,6,7  E2: 11,12,13,14  E3: 19,20,21,22  E4: 26,27,28,29
    static const int starts[4] = { 4, 11, 19, 26 };
    int slotStart = starts[encoderNum - 1];

    x1 = constrain(slotStart, 1, (int)maxX);
    x2 = constrain(slotStart + 1, 1, (int)maxX);
    x3 = constrain(slotStart + 2, 1, (int)maxX);
    return;
  }

  // Classic (single-matrix style) positions.
  switch (encoderNum) {
    case 1: x1 = 1;  x2 = 2;  x3 = 3;  break;
    case 2: x1 = 5;  x2 = 6;  x3 = 7;  break;
    case 3: x1 = 9;  x2 = 10; x3 = 11; break;
    case 4: x1 = 13; x2 = 14; x3 = 15; break;
    default: x1 = x2 = x3 = 1; break;
  }
}

// Draw indicator with new format: SIZE[COLOR]
// setEncoderLed: when false, only draws the matrix indicator (caller owns encoder RGB).
void drawIndicator(char size, char colorCode, int encoderNum, bool highlight, bool setEncoderLed, uint8_t brightness) {
  CRGB color = getIndicatorColor(colorCode);
  
  // Handle special case for CH (current channel color)
  if (colorCode == 'C') {
    color = getCurrentChannelColor();
  }
  
  // Apply highlighting if requested
  if (highlight) {
    color = applyHighlight(color, true);
  }

  if (brightness != 255) {
    uint8_t peak = max(color.r, max(color.g, color.b));
    if (peak) color = CRGB((uint16_t)color.r * brightness / peak,
                           (uint16_t)color.g * brightness / peak,
                           (uint16_t)color.b * brightness / peak);
    // The shared menu orange matches UI_ORANGE exactly.
    if (colorCode == 'O') color = CRGB(brightness, brightness / 2, 0);
  }

  if (setEncoderLed && encoderNum >= 1 && encoderNum <= NUM_ENCODERS) {
    // Normalize color to maximum brightness while preserving hue/ratios
    CRGB maxBrightnessColor = brightness == 255 ? normalizeToMaxBrightness(color) : color;
    uint32_t rgbCode = (uint32_t(maxBrightnessColor.r) << 16) | (uint32_t(maxBrightnessColor.g) << 8) | maxBrightnessColor.b;
    Encoder[encoderNum - 1].writeRGBCode(rgbCode);
  }
  
  int x1, x2, x3;
  getIndicatorXPositions(encoderNum, x1, x2, x3);
  bool isWide = (ledModules == 2 && maxX > MATRIX_WIDTH);
  int x4 = isWide ? min((int)maxX, x3 + 1) : x3;
  
  // Draw based on size
  switch (size) {
    case 'S': // Small: 1px wide, 1px high
      light(x3, 1, color);
      break;
    case 'M': // Medium: 2px wide, 1px high
      if (isWide) {
        light(x2, 1, color);
        light(x3, 1, color);
        light(x4, 1, color);
      } else {
        light(x2, 1, color);
        light(x3, 1, color);
      }
      break;
    case 'L': // Large: 3px wide, 1px high
      light(x1, 1, color);
      light(x2, 1, color);
      light(x3, 1, color);
      if (isWide) {
        light(x4, 1, color);
      }
      break;
    case 'C': // Cross: 3px wide, 3px high
      // Draw horizontal line
      light(x1, 1, color);
      light(x2, 1, color);
      light(x3, 1, color);
      if (isWide) {
        light(x4, 1, color);
      }
      // Draw vertical line
      int vx = isWide ? x3 : x2;
      light(vx, 1, color);
      light(vx, 2, color);
      light(vx, 3, color);
      break;
  }
}

// Draws the above shape, with its top-left at (startX, startY).

void drawFilterCheck(int mappedValue, FilterType fx, CRGB color) {
  // Map the value (0-maxfilterResolution) to 0-maxX LEDs lit
  int activeLength = ::map(mappedValue, 0, maxfilterResolution, 0, maxX);
  
  // Draw gradient line at y = maxY
  for (int x = 1; x <= maxX; x++) {
    if (x <= activeLength) {
      // Gradient from white -> filter color
      float blend = float(x - 1) / max(1, activeLength - 1);  // Prevent div by zero
      CRGB grad = CRGB(
        255 * (1.0 - blend) + color.r * blend,
        255 * (1.0 - blend) + color.g * blend,
        255 * (1.0 - blend) + color.b * blend
      );
      light(x, maxY, grad);
    } else {
      // Empty part stays black
      light(x, maxY, CRGB(0, 0, 0));
    }
    
  }
  // Compute text bounds exactly as rendered, so box and text always stay on the same panel.
  char buffer[16];
  snprintf(buffer, sizeof(buffer), "%d", mappedValue);

  int textPixelWidth = 0;
  for (int i = 0; buffer[i] != '\0'; i++) {
    if (buffer[i] >= 32 && buffer[i] <= 126) {
      textPixelWidth += alphabet[buffer[i] - 32][0] + 1;
    }
  }

  int textStartX = (maxX + 1) - textPixelWidth;
  if (textStartX < 1) textStartX = 1;

  int boxStartX = max(1, textStartX - 1);
  int boxEndX = min((int)maxX, textStartX + textPixelWidth);

  // Draw black box background behind the value text only.
  for (int x = boxStartX; x <= boxEndX; x++) {
    for (int y = 7; y <= 13; y++) {
      light(x, y, CRGB::Black);
    }
  }

  // Draw the value text.
  drawText(buffer, textStartX, 8, color);
}

void drawPlayButton() {
  unsigned int timer = (beatForUI - 1) % maxX + 1;
  if (currentMode == &draw || currentMode == &singleMode) {
    if (isNowPlaying) {
      // Flash red on every 4th beat (works for any display width)
      if (timer % 4 == 1) {
        Encoder[2].writeRGBCode(0xFF0000);
      } else {
        Encoder[2].writeRGBCode(0x550000);
      }
    }
  }
}

// Ensure patterns/ + kits/ exist. Full root→folder moves run later with IRQs
// on — drawNoSD sits inside AudioNoInterrupts() and must stay tiny.
FLASHMEM static void migrateSdLibraryFolders() {
  if (!SD.exists("patterns")) SD.mkdir("patterns");
  if (!SD.exists("kits")) SD.mkdir("kits");
  if (SD.exists("autosaved.txt") && !SD.exists("patterns/autosaved.txt")) {
    SD.rename("autosaved.txt", "patterns/autosaved.txt");
  }
  for (const char *suffix : {".tmp", ".bak"}) {
    char from[24], to[36];
    snprintf(from, sizeof(from), "autosaved.txt%s", suffix);
    snprintf(to, sizeof(to), "patterns/autosaved.txt%s", suffix);
    if (SD.exists(from) && !SD.exists(to)) SD.rename(from, to);
  }
}


void drawNoSD() {
  playSdWav1.stop();
  if (drawNoSD_hasRun) return;  // Prevent running again
  

  bool noSDfound = false;

  while (!SD.begin(INT_SD)) {
    FastLEDclear();
    drawText("SD?", 3, 8, UI_RED);
    FastLEDshow();
    delay(1000);
    noSDfound = true;
    extern void noteUserActivity();
    noteUserActivity();  // keep screensaver from covering SD? while waiting
  }

  if (noSDfound && SD.begin(INT_SD)) {
    FastLEDclear();
    extern void sampleBrowserInvalidate();
    sampleBrowserInvalidate();
  }

  migrateSdLibraryFolders();

  drawNoSD_hasRun = true;  // Mark it as run
}

FLASHMEM void drawBase() {
  // Cache mute states per frame to avoid repeated getMuteState() calls
  // Use getMuteStateForUI() to show mutes for the edit page (what you're viewing)
  static bool muteCache[maxY];
  static bool muteCacheValid = false;
  static unsigned int lastFrame = 0;
  
  // Invalidate cache on frame change or force refresh
  unsigned int currentFrame = (millis() / 33); // ~30 FPS frame counter
  if (currentFrame != lastFrame || !muteCacheValid) {
    extern bool getMuteStateForUI(int channel);
    for (unsigned int ch = 0; ch < maxY; ch++) {
      muteCache[ch] = getMuteStateForUI(ch);
    }
    muteCacheValid = true;
    lastFrame = currentFrame;
  }
  
  if (!GLOB.singleMode || autogenViewingPerformance()) {
    // Cache colors to avoid recalculating every frame
    static CRGB cachedColors[maxY];
    static bool colorsCached = false;
    static bool lastDrawBaseColorMode = false;
    extern uint8_t currentColorScheme;
    static uint8_t lastColorScheme = 255;  // Initialize to invalid value
    extern volatile bool colorsUpdatedViaSerial;
    
    // Recalculate colors if drawBaseColorMode / imageMode / scheme / serial colors changed
    extern bool imageMode;
    static bool lastImageMode = false;
    if (!colorsCached || drawBaseColorMode != lastDrawBaseColorMode || imageMode != lastImageMode
        || currentColorScheme != lastColorScheme || colorsUpdatedViaSerial) {
      for (unsigned int y = 0; y < maxY; y++) {
        cachedColors[y] = y < 15 ? col_base[y] : CRGB(0, 0, 0);
      }
      colorsCached = true;
      lastDrawBaseColorMode = drawBaseColorMode;
      lastImageMode = imageMode;
      lastColorScheme = currentColorScheme;
      colorsUpdatedViaSerial = false;  // Reset flag after cache is updated
    }
    
    unsigned int colors = 0;
    for (unsigned int y = 1; y < maxY; y++) {
      const bool rowMuted = muteCache[y - 1];
      // Base row wash: normal draw when drawBaseColorMode; black only in IMG.
      const bool useColor = drawBaseColorMode && !imageMode;
      const CRGB rowColor = cachedColors[colors];
      for (unsigned int x = 1; x < maxX + 1; x++) {
        if (rowMuted) {
          light(x, y, CRGB(0, 0, 0));  // gemutete Zeilen schwarz
        } else {
          if (useColor) {
            light(x, y, rowColor);  // Use cached color
          } else {
            light(x, y, CRGB(0, 0, 0));  // black when drawBaseColorMode off, or IMG
          }
        }
      }
      colors++;
    }
   

  

  } else {
    // ---- SINGLE MODE ----
    unsigned int currentChannel = GLOB.currentChannel;
    bool isMuted = muteCache[currentChannel];  // Use cached mute state

    // Cache single mode color to avoid recalculating every frame
    static CRGB cachedSingleModeColor = CRGB(0, 0, 0);
    static unsigned int lastSingleModeChannel = 255;
    static CRGB cachedHighlightColor = CRGB(0, 0, 0);
    extern uint8_t currentColorScheme;
    static uint8_t lastSingleModeColorScheme = 255;  // Initialize to invalid value
    extern volatile bool colorsUpdatedViaSerial;
    
    // Recalculate colors if channel changed, color scheme changed, or colors updated via serial
    if (currentChannel != lastSingleModeChannel || currentColorScheme != lastSingleModeColorScheme || colorsUpdatedViaSerial) {
      cachedSingleModeColor = col_base[currentChannel];
      cachedHighlightColor = blend(cachedSingleModeColor, CRGB::White, 5);
      lastSingleModeChannel = currentChannel;
      lastSingleModeColorScheme = currentColorScheme;
      if (colorsUpdatedViaSerial) {
        colorsUpdatedViaSerial = false;  // Reset flag after cache is updated
      }
    }

    for (unsigned int y = 1; y < maxY; y++) {
      // IMG: black matrix (no base wash); notes still drawn by drawTriggers.
      extern bool imageMode;
      if (imageMode) {
        for (unsigned int x = 1; x < maxX + 1; x++) {
          light(x, y, CRGB(0, 0, 0));
        }
        continue;
      }

      // Determine color once per row. Home row is one extra white blend, then
      // scaled once — doing that inside the column loop compounded per LED.
      CRGB color = (y == currentChannel + 1) ? cachedHighlightColor : cachedSingleModeColor;

      // Dim base color by 50% when muted (reduce brightness only, preserve hue/saturation)
      if (isMuted) {
        CHSV hsv = rgb2hsv_approximate(color);
        hsv.v = (hsv.v * 128) / 255;  // Reduce brightness by 50% (128/255 ≈ 0.5)
        hsv2rgb_rainbow(hsv, color);
      }
      if (y == currentChannel + 1) {
        color = blend(color, CRGB::White, 5);
        color.nscale8(190);
      }

      for (unsigned int x = 1; x < maxX + 1; x++) {
        light(x, y, color);
      }
    }

    
   

    

  }

   // 4/4-Takt-Hilfslinien in Zeile 1 (z. B. Start jeder Viertel)
   // Mark every 4th position across the full width
   // IMG: show selected brush color; else monitoring state
   extern int inputMonitoringState;
   extern bool imageMode;
   extern int imgBrushChannel;
   CRGB helperColor;
   if (imageMode) {
     int brush = imgBrushChannel;
     if (brush < 1) brush = 1;
     if (brush > 8) brush = 8;
     helperColor = col[brush];
     helperColor.nscale8(48);  // dim for status-bar dots
   } else if (inputMonitoringState == 0) {
     helperColor = CRGB(10, 10, 10);  // Dark white when off
   } else if (inputMonitoringState == 1) {
     helperColor = CRGB(30, 30, 0);    // Dark yellow when on (y==1 only)
   } else {
     helperColor = CRGB(0, 30, 0);   // Dark green when all (always on)
   }
   for (unsigned int x = 1; x <= maxX - 3; x += 4) {
    light(x, 1, helperColor);
  }

  drawStatus();

  drawPages();

  // Single-mode + muted voice: yellow blink on the right half of the top row.
  if (GLOB.singleMode && GLOB.currentChannel < maxY && muteCache[GLOB.currentChannel]) {
    extern int ledModules;
    const bool blinkOn = ((millis() / 300) & 0x1) == 0;
    const CRGB bar = blinkOn ? CRGB(255, 255, 0) : CRGB(0, 0, 0);
    const unsigned int x0 = (ledModules == 2) ? 16u : 8u;
    for (unsigned int x = x0; x <= maxX; x++) {
      light(x, 16, bar);
    }
  }
}

static bool pongBallInitialized = false;
static int pongBallX = 1;
static int pongBallY = 1;
static int pongVelocityX = 1;
static int pongVelocityY = 1;
static unsigned long pongLastUpdate = 0;
DMAMEM uint16_t pongUpdateInterval __attribute__((aligned(4))) = 70;

// Comet tail tracking (using int8_t to save RAM)
static const int8_t pongTailLength = 4;
DMAMEM int8_t pongTailX[pongTailLength] __attribute__((aligned(4)));
DMAMEM int8_t pongTailY[pongTailLength] __attribute__((aligned(4)));
DMAMEM int8_t pongTailIndex = 0;
DMAMEM uint8_t pongCollisionCount = 0;

FLASHMEM static void adjustPongAngle(int &vx, int &vy) {
  int signX = (vx >= 0) ? 1 : -1;
  int signY = (vy >= 0) ? 1 : -1;
  int absVx = abs(vx);
  int absVy = abs(vy);

  int currentIdx;
  if (absVx == 1 && absVy == 1) {
    currentIdx = 0;
  } else if (absVx == 2 && absVy == 1) {
    currentIdx = 1;
  } else {
    currentIdx = 2;  // absVx == 1 && absVy == 2
  }

  int newIdx = currentIdx;
  for (int attempts = 0; attempts < 4 && newIdx == currentIdx; attempts++) {
    newIdx = random(0, 3);
  }

  int newAbsVx = 1;
  int newAbsVy = 1;
  switch (newIdx) {
    case 0: newAbsVx = 1; newAbsVy = 1; break;
    case 1: newAbsVx = 2; newAbsVy = 1; break;
    case 2: newAbsVx = 1; newAbsVy = 2; break;
  }

  vx = signX * newAbsVx;
  vy = signY * newAbsVy;
}

 FLASHMEM static void registerPongCollision(int &vx, int &vy) {
  pongCollisionCount++;
  if (pongCollisionCount >= 10) {
    pongCollisionCount = 0;
    adjustPongAngle(vx, vy);
  }
}

FLASHMEM void resetPongGame() {
  pongBallInitialized = false;
  // Clear tail history
  for (int i = 0; i < pongTailLength; i++) {
    pongTailX[i] = -1;
    pongTailY[i] = -1;
  }
  pongTailIndex = 0;
  pongCollisionCount = 0;
}

FLASHMEM static void initPongBall() {
  // Spawn at random position
  pongBallX = random(1, maxX + 1);
  pongBallY = random(1, maxY + 1);

  // Random angle between 25-65° to avoid perfect 45°
  int angle = random(25, 66);
  bool flipX = (random(0, 2) == 0);
  bool flipY = (random(0, 2) == 0);

  // Simple angle-to-velocity mapping without floats:
  // angle 30°→vx=2,vy=1  45°→vx=1,vy=1  60°→vx=1,vy=2
  if (angle < 40) {
    pongVelocityX = 2;
    pongVelocityY = 1;
  } else if (angle > 50) {
    pongVelocityX = 1;
    pongVelocityY = 2;
  } else {
    pongVelocityX = 1;
    pongVelocityY = 1;
  }

  if (flipX) pongVelocityX = -pongVelocityX;
  if (flipY) pongVelocityY = -pongVelocityY;

  pongLastUpdate = millis();
  pongBallInitialized = true;
}

static bool pongNoteAt(int px, int py) {
  if (px < 1 || px > (int)maxX || py < 1 || py > maxY) {
    return false;
  }

  unsigned int pageIndex = (GLOB.edit > 0) ? (GLOB.edit - 1) : 0;
  unsigned int globalX = (pageIndex * maxX) + px;
  if (globalX > maxlen) {
    return false;
  }

  int channel = note[globalX][py].channel;
  if (channel == 0) return false;
  if (isChildVoiceDisabled(channel)) return false;

  // Pong only interacts with muted voices so unmuted playback stays untouched.
  if (!getMuteState(channel)) return false;

  return true;
}

static void triggerPongCollision(int px, int py) {
  if (px < 1 || px > (int)maxX || py < 1 || py > maxY) {
    return;
  }

  unsigned int pageIndex = (GLOB.edit > 0) ? (GLOB.edit - 1) : 0;
  unsigned int globalX = (pageIndex * maxX) + px;
  if (globalX > maxlen) {
    return;
  }

  // Force-play muted cells; unmuted cells are filtered out in pongNoteAt().
  triggerGridNote(globalX, py, true);
}

FLASHMEM void updatePongBall() {
  if (!pongBallInitialized) {
    initPongBall();
  }

  unsigned long now = millis();
  if (now - pongLastUpdate < pongUpdateInterval) {
    return;
  }
  pongLastUpdate = now;

  int vx = pongVelocityX;
  int vy = pongVelocityY;

  int nextX = pongBallX + vx;
  int nextY = pongBallY + vy;

  if (nextX < 1 || nextX > (int)maxX) {
    vx = -vx;
    nextX = pongBallX + vx;
  }

  if (nextY < 1 || nextY > maxY) {
    vy = -vy;
    nextY = pongBallY + vy;
  }

  bool axisCollision = false;

  // Check X-axis collisions (check ALL cells along the path)
  if (vx != 0) {
    int stepX = (vx > 0) ? 1 : -1;
    for (int step = 1; step <= abs(vx); step++) {
      int checkX = pongBallX + (step * stepX);
      if (checkX >= 1 && checkX <= (int)maxX && pongNoteAt(checkX, pongBallY)) {
        triggerPongCollision(checkX, pongBallY);
        vx = -vx;
        axisCollision = true;
        registerPongCollision(vx, vy);
        break;
      }
    }
  }

  // Check Y-axis collisions (check ALL cells along the path)
  if (vy != 0 && !axisCollision) {
    int stepY = (vy > 0) ? 1 : -1;
    for (int step = 1; step <= abs(vy); step++) {
      int checkY = pongBallY + (step * stepY);
      if (checkY >= 1 && checkY <= maxY && pongNoteAt(pongBallX, checkY)) {
        triggerPongCollision(pongBallX, checkY);
        vy = -vy;
        axisCollision = true;
        registerPongCollision(vx, vy);
        break;
      }
    }
  }

  // Check diagonal collision only if no axis collision
  if (!axisCollision) {
    int collisionX = pongBallX + vx;
    int collisionY = pongBallY + vy;
    if (collisionX >= 1 && collisionX <= (int)maxX && collisionY >= 1 && collisionY <= maxY && pongNoteAt(collisionX, collisionY)) {
      triggerPongCollision(collisionX, collisionY);
      vx = -vx;
      vy = -vy;
      registerPongCollision(vx, vy);
    }
  }

  // Store old position in tail before moving
  pongTailX[pongTailIndex] = pongBallX;
  pongTailY[pongTailIndex] = pongBallY;
  pongTailIndex = (pongTailIndex + 1) % pongTailLength;

  pongBallX = constrain(pongBallX + vx, 1, (int)maxX);
  pongBallY = constrain(pongBallY + vy, 1, maxY);

  pongVelocityX = vx;
  pongVelocityY = vy;
}

FLASHMEM void drawPongBall() {
  // Draw colorful fading tail (oldest to newest)
  for (int i = 0; i < pongTailLength; i++) {
    int tailIdx = (pongTailIndex + i) % pongTailLength;
    int tx = pongTailX[tailIdx];
    int ty = pongTailY[tailIdx];
    
    // Skip invalid positions
    if (tx < 1 || ty < 1) continue;
    
    // Calculate fade (oldest = dimmest, newest = brightest)
    int brightness = (i + 1) * 255 / (pongTailLength + 1);
    
    // Create rainbow effect: cycle through hue based on position in tail
    uint8_t hue = (i * 255 / pongTailLength);
    CRGB color = CHSV(hue, 255, brightness);
    
    light(tx, ty, color);
  }
  
  // Draw bright white ball at current position
  light(pongBallX, pongBallY, CRGB(255, 255, 255));
}

#include "src/toern_storage_visual.h"
struct StorageVisualCanvas {
  void clear(){FastLEDclear();}
  void pixel(int x,int y,toern_storage_visual::Color color){
    if(x>=1&&x<=(int)maxX&&y>=1&&y<=(int)maxY)light(x,y,CRGB(color.r,color.g,color.b));
  }
  void icon(bool kit,int x,int top,unsigned phase) {
    const uint8_t *data=kit?OLD_icon_samplepack:icon_folder_big;
    for(unsigned row=0;row<7;++row)for(unsigned col=0;col<7;++col)
      if(icon7x12_on_P(data,col,row))pixel(x+col,top-row,row==phase?
          toern_storage_visual::Color{140,165,190}:toern_storage_visual::Color{50,65,85});
  }
  int textWidth(const char *label){int width=0;for(unsigned i=0;label[i];++i)width+=alphabet[label[i]-32][0]+1;return width?width-1:0;}
  void text(const char *label,int x,int y,toern_storage_visual::Color color){drawText(label,x,y,CRGB(color.r,color.g,color.b));}
};
static bool storageVisualActive=false,storageVisualKit=false,storageVisualSaving=false;
static bool storageVisualResult=false,storageVisualSuccess=false,storageVisualWhite=false;
static bool storageVisualHadProgress=false;
static bool storageVisualFailed=false;
static unsigned storageVisualPercent=0,storageVisualPart=0,storageVisualParts=1;
static uint32_t storageVisualResultAt=0,storageVisualLastPresent=0;

bool storageTransferIs(bool kit,bool saving){return storageVisualActive&&storageVisualKit==kit&&storageVisualSaving==saving;}
bool storageResultVisible(){return storageVisualResult&&millis()-storageVisualResultAt<toern_storage_visual::resultDuration+(storageVisualHadProgress?100u:0u);}
bool storageProgressVisible(){return storageVisualActive&&(!storageVisualKit||!storageVisualSaving||currentMode==&set_SamplePack);}
bool storageTransferVisible(){return storageProgressVisible()||storageResultVisible();}
void drawStorageResultFrame(bool success,bool white,uint32_t elapsed){StorageVisualCanvas canvas;toern_storage_visual::result(canvas,maxX,success,white,elapsed,white);}
void drawStorageTransferOverlay(){
  StorageVisualCanvas canvas;
  if(storageResultVisible()) {
    uint32_t elapsed=millis()-storageVisualResultAt;
    if(storageVisualHadProgress&&elapsed<100)toern_storage_visual::progress(canvas,maxX,storageVisualKit,storageVisualSaving,100,millis());
    else toern_storage_visual::result(canvas,maxX,storageVisualSuccess,storageVisualWhite,elapsed-(storageVisualHadProgress?100u:0u),storageVisualWhite);
  } else if(storageVisualActive)toern_storage_visual::progress(canvas,maxX,storageVisualKit,storageVisualSaving,storageVisualPercent,millis());
}
void storageTransferBegin(bool kit,bool saving){
  storageVisualActive=true;storageVisualResult=false;storageVisualKit=kit;storageVisualSaving=saving;
  storageVisualFailed=false;
  storageVisualPercent=0;storageVisualPart=0;storageVisualParts=1;storageVisualLastPresent=0;
  noteUserActivity();FastLEDshow();
}
void storageTransferProgress(unsigned percent){
  if(!storageVisualActive)return;
  storageVisualPercent=std::max(storageVisualPercent,std::min(percent,100u));
  if(millis()-storageVisualLastPresent>=40){storageVisualLastPresent=millis();FastLEDshow();}
}
void storageTransferPart(unsigned part,unsigned parts){
  storageVisualPart=part;storageVisualParts=std::max(parts,1u);
  storageTransferProgress(std::min(100u,part*100/storageVisualParts));
}
void storageTransferBytes(size_t done,size_t total){
  if(storageVisualActive&&storageVisualKit&&!storageVisualSaving&&total)
    storageTransferProgress((storageVisualPart*100u+(unsigned)((uint64_t)done*100u/total))/storageVisualParts);
}
void storageTransferFinish(bool success,bool white){
  success=success&&(!storageVisualActive||!storageVisualFailed);
  storageVisualFailed=false;
  storageVisualHadProgress=storageVisualActive&&success&&!white;
  if(!white)storageVisualActive=false;
  storageVisualResult=true;storageVisualSuccess=success;storageVisualWhite=white;
  storageVisualResultAt=millis();noteUserActivity();FastLEDshow();
}
void storageTransferFailure(){if(storageVisualActive)storageVisualFailed=true;}
void storageTransferDismiss(){storageVisualActive=false;storageVisualResult=false;}

FLASHMEM void showSaveSuccessAnimation(bool returnToDraw) {
  storageTransferFinish(true,false);
  if(returnToDraw)switchMode(&draw);
}

FLASHMEM void showSaveFailureAnimation(bool returnToDraw) {
  storageTransferFinish(false,false);
  if(returnToDraw)switchMode(&draw);
}

// General cancellation feedback: a blue neutral face, revealed then faded like save results.
FLASHMEM void showCanceledAnimation(bool returnToDraw) {
  const int cx = (int)((maxX + 1) / 2), cy = (int)((maxY + 1) / 2);
  const uint32_t started = millis(), duration = 1000;
  while (millis() - started < duration) {
    const uint32_t elapsed = millis() - started;
    const int reveal = min(7, (int)(elapsed / 50) + 1);
    const uint8_t brightness = elapsed > 780
      ? (uint8_t)map((long)elapsed, 780, (long)duration, 220, 20) : 220;
    FastLEDclear();
    for (int y = 3; y >= -3; --y) for (int x = -3; x <= 3; ++x) {
      if (y < 4 - reveal) continue;
      const bool outline = (abs(x) == 3 && abs(y) <= 2) || (abs(y) == 3 && abs(x) <= 2);
      const bool eyes = y == 1 && abs(x) == 1;
      const bool mouth = y == -1 && abs(x) <= 1;
      if (outline || eyes || mouth) light(cx + x, cy + y, CRGB(0, 0, brightness));
    }
    FastLEDshow(); sdIoYield(); delay(16);
  }
  if (returnToDraw) switchMode(&draw);
}

FLASHMEM void drawRecordingBorder() {
  // Draw red border around entire screen
  CRGB redColor = CRGB(255, 0, 0);
  
  // Top and bottom borders
  for (unsigned int x = 1; x <= maxX; x++) {
    light(x, 1, redColor);
    light(x, maxY, redColor);
  }
  
  // Left and right borders
  for (unsigned int y = 2; y < maxY; y++) {
    light(1, y, redColor);
    light(maxX, y, redColor);
  }
}

FLASHMEM void drawRecordingBorderDotted() {
  CRGB redColor = CRGB(255, 0, 0);
  for (unsigned int x = 1; x <= maxX; x++) {
    if ((x & 1u) != 0) {
      light(x, 1, redColor);
      light(x, maxY, redColor);
    }
  }
  for (unsigned int y = 2; y < maxY; y++) {
    if ((y & 1u) != 0) {
      light(1, y, redColor);
      light(maxX, y, redColor);
    }
  }
}

FLASHMEM void drawFullMuteBorder() {
  // Dark blue frame; same geometry as recording border.
  CRGB borderColor = CRGB(0, 0, 80);

  for (unsigned int x = 1; x <= maxX; x++) {
    light(x, 1, borderColor);
    light(x, maxY, borderColor);
  }

  for (unsigned int y = 2; y < maxY; y++) {
    light(1, y, borderColor);
    light(maxX, y, borderColor);
  }
}

// Stack label chars vertically above the y=1 indicator (like velocity 1/2).
FLASHMEM static void drawFullMuteVerticalLabel(const char *text, int encoderNum, char colorCode) {
  if (!text || text[0] == '\0') return;
  int x1, x2, x3;
  getIndicatorXPositions(encoderNum, x1, x2, x3);
  CRGB color = getIndicatorColor(colorCode);

  // At most 2 chars; upper glyph bottom y=9 (spans 9–13), lower at y=3.
  // Single glyph sits on the bottom slot.
  char c0 = text[0];
  char c1 = text[1];
  bool two = (c1 != '\0');
  if (two) {
    drawChar(c0, x1, 9, color);
    drawChar(c1, x1, 3, color);
  } else {
    drawChar(c0, x1, 3, color);
  }
}

FLASHMEM void drawFullMuteIndicators() {
  // Matrix: large W / Y / G / N on encoders 1-4. Encoder RGB via change cache only.
  drawIndicator('L', 'W', 1, false, false);
  drawIndicator('L', 'Y', 2, false, false);
  drawIndicator('L', 'G', 3, false, false);
  drawIndicator('L', 'N', 4, false, false);

  // Vertical labels above indicators (enc1 restore / enc2 ch1+2 / enc3 custom / enc4 unmute-all).
  drawFullMuteVerticalLabel("-", 1, 'W');
  drawFullMuteVerticalLabel("21", 2, 'Y');
  drawFullMuteVerticalLabel("U", 3, 'G');
  drawFullMuteVerticalLabel("F", 4, 'N');

  static uint32_t lastFullMuteEncoderRGB[4] = { 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF };
  auto setEncoderRGBIfChanged = [&lastFullMuteEncoderRGB](uint8_t i, uint32_t rgb) {
    if (i < 4 && lastFullMuteEncoderRGB[i] != rgb) {
      lastFullMuteEncoderRGB[i] = rgb;
      Encoder[i].writeRGBCode(rgb);
    }
  };

  CRGB w = getIndicatorColor('W');
  CRGB y = getIndicatorColor('Y');
  CRGB g = getIndicatorColor('G');
  CRGB n = getIndicatorColor('N');
  setEncoderRGBIfChanged(0, (uint32_t)w.r << 16 | (uint32_t)w.g << 8 | w.b);
  setEncoderRGBIfChanged(1, (uint32_t)y.r << 16 | (uint32_t)y.g << 8 | y.b);
  setEncoderRGBIfChanged(2, (uint32_t)g.r << 16 | (uint32_t)g.g << 8 | g.b);
  setEncoderRGBIfChanged(3, (uint32_t)n.r << 16 | (uint32_t)n.g << 8 | n.b);
}

FLASHMEM void drawBatteryWarning() {
  // Clear screen to fully black background first
  extern void FastLEDclear();
  FastLEDclear();
  
  // Red border around entire screen
  CRGB redColor = CRGB(255, 0, 0);
  CRGB orangeColor = CRGB(255, 165, 0);
  
  // Top and bottom borders
  for (unsigned int x = 1; x <= maxX; x++) {
    light(x, 1, redColor);
    light(x, maxY, redColor);
  }
  
  // Left and right borders
  for (unsigned int y = 2; y < maxY; y++) {
    light(1, y, redColor);
    light(maxX, y, redColor);
  }
  
  // Centered "LOW" text in ORANGE (row 2, below BAT)
  drawText("LOW", 3, 10, redColor);

  // Centered "BAT" text in RED (row 1)
  drawText("BAT", 3, 3, orangeColor);
  
  
}

FLASHMEM void drawStatus() {
  // Cache encoder RGB and only write when changed to avoid heavy I2C redraws (esp. encoder 1 in single mode)
  static uint32_t lastEncoderRGB[4] = { 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF };
  static Mode* lastDrawStatusMode = nullptr;
  if (lastDrawStatusMode != currentMode) {
    lastDrawStatusMode = currentMode;
    for (int i = 0; i < 4; i++) lastEncoderRGB[i] = 0xFFFFFFFF;
  }
  auto setEncoderRGBIfChanged = [&lastEncoderRGB](uint8_t i, uint32_t rgb) {
    if (i < 4 && lastEncoderRGB[i] != rgb) {
      lastEncoderRGB[i] = rgb;
      Encoder[i].writeRGBCode(rgb);
    }
  };

  // fullMute owns encoder RGB via drawFullMuteIndicators(); invalidate so exit restores next frame.
  extern bool fullMuteIsActive();
  if (fullMuteIsActive() && (currentMode == &draw || currentMode == &singleMode)) {
    for (int i = 0; i < 4; i++) lastEncoderRGB[i] = 0xFFFFFFFF;
    return;
  }

  // If copy is active, show specific indicators
  if (GLOB.activeCopy) {

  
    // Clear y=16 completely
    for (unsigned int s = 1; s <= maxX; s++) {
      light(s, 16, CRGB(0, 0, 0));
    }
    
    // Copy armed: M[X] cancel / - / - / M[G] paste
    drawIndicator('M', 'X', 1, false, false);  // Encoder 1: Medium Blue = cancel
    // Encoder 2: empty (no indicator)
    // Encoder 3: empty (no indicator)
    drawIndicator('M', 'G', 4, false, false);  // Encoder 4: Medium Green = paste
    
    // Set encoder colors to match active copy indicators
    CRGB blueColor = getIndicatorColor('X'); // Blue
    CRGB greenColor = getIndicatorColor('G'); // Green
    
    setEncoderRGBIfChanged(0, blueColor.r << 16 | blueColor.g << 8 | blueColor.b);
    setEncoderRGBIfChanged(1, 0x000000); // Black (no indicator)
    setEncoderRGBIfChanged(2, 0x000000); // Black (no indicator)
    setEncoderRGBIfChanged(3, greenColor.r << 16 | greenColor.g << 8 | greenColor.b);
    
    return; // Exit early to prevent any other indicators
  }

  // Add draw mode indicators when y=16
  if (currentMode == &draw && GLOB.y == 16) {
    // New indicator system: draw(+y=16): M[R] | | | M[Y]
    drawIndicator('M', 'R', 1, false, false);  // Encoder 1: Medium Red
    // Encoder 2: empty (no indicator)
    // Encoder 3: empty (no indicator)
    drawIndicator('M', 'Y', 4, false, false);  // Encoder 4: Medium Yellow
    
    // Set encoder colors to match draw mode indicators
    CRGB redColor = getIndicatorColor('R'); // Red
    CRGB yellowColor = getIndicatorColor('Y'); // Yellow
    
    setEncoderRGBIfChanged(0, redColor.r << 16 | redColor.g << 8 | redColor.b);
    if (!fnHeld) setEncoderRGBIfChanged(1, 0x000000); // Black (no indicator)
    setEncoderRGBIfChanged(2, 0x000000); // Black (no indicator)
    setEncoderRGBIfChanged(3, yellowColor.r << 16 | yellowColor.g << 8 | yellowColor.b);
  }
  
  // Add single mode indicators when y=16
  if (GLOB.singleMode && GLOB.y == 16) {
    // New indicator system: singlemode(y=16): M[R] | M[W] | | M[Y]
    drawIndicator('M', 'R', 1, false, false);  // Encoder 1: Medium Red
    drawIndicator('M', 'W', 2, false, false);  // Encoder 2: Medium White
    // Encoder 3: empty (no indicator)
    drawIndicator('M', 'Y', 4, false, false);  // Encoder 4: Medium Yellow
    
    // Set encoder colors to match single mode indicators
    CRGB redColor = getIndicatorColor('R'); // Red
    CRGB whiteColor = getIndicatorColor('W'); // White
    CRGB yellowColor = getIndicatorColor('Y'); // Yellow
    
    setEncoderRGBIfChanged(0, redColor.r << 16 | redColor.g << 8 | redColor.b);
    if (!fnHeld) setEncoderRGBIfChanged(1, whiteColor.r << 16 | whiteColor.g << 8 | whiteColor.b);
    setEncoderRGBIfChanged(2, 0x000000); // Black (no indicator)
    setEncoderRGBIfChanged(3, yellowColor.r << 16 | yellowColor.g << 8 | yellowColor.b);
  } else if (GLOB.singleMode && GLOB.y != 16 && !fnHeld) {
    // Reset encoder[1] to black when not at y=16 in single mode (only write when changed)
    setEncoderRGBIfChanged(1, 0x000000); // Black (no indicator)
  }

  // FN + encoder 2 generates (and selects A–E when SUBP is ON). Show it while FN is held.
  static bool fnEnc2Lit = false;
  if ((currentMode == &draw || currentMode == &singleMode) && fnHeld) {
    drawIndicator('M', 'M', 2, false, false);
    CRGB pink = getIndicatorColor('M');
    setEncoderRGBIfChanged(1, (uint32_t)pink.r << 16 | (uint32_t)pink.g << 8 | pink.b);
    fnEnc2Lit = true;
  } else if (fnEnc2Lit) {
    fnEnc2Lit = false;
    const bool pageRow = (currentMode == &draw || GLOB.singleMode) && GLOB.y == 16;
    if (!pageRow) setEncoderRGBIfChanged(1, 0x000000);
  }

  if (currentMode == &noteShift) {
    // Minimal redraw: only update previous and current marquee positions (avoids full row redraw every frame)
    static int lastMarqueeX = -1;
    static Mode* lastMarqueeMode = nullptr;
    if (lastMarqueeMode != currentMode) {
      lastMarqueeMode = currentMode;
      lastMarqueeX = -1;
    }
    int currX = (int)round(marqueePos);
    currX = (currX < 1) ? 1 : (currX > (int)maxX) ? (int)maxX : currX;
    if (lastMarqueeX < 0) {
      for (unsigned int x = 1; x <= maxX; x++) light(x, 1, CRGB(0, 0, 0));
    } else if (lastMarqueeX != currX) {
      light((unsigned int)lastMarqueeX, 1, CRGB(0, 0, 0));
    }
    light((unsigned int)currX, 1, CRGB(120, 120, 120));
    lastMarqueeX = currX;

    drawIndicator('L', 'G', 1, true, false);   // Highlighted green for noteshift active
    drawIndicator('L', 'X', 4, true, false);   // Highlighted blue for noteshift active
    
    // Set encoder colors to match noteshift indicators (highlighted)
    CRGB greenColor = applyHighlight(getIndicatorColor('G'), true); // Highlighted Green
    CRGB blueColor = applyHighlight(getIndicatorColor('X'), true); // Highlighted Blue
    
    setEncoderRGBIfChanged(0, greenColor.r << 16 | greenColor.g << 8 | greenColor.b);
    setEncoderRGBIfChanged(1, 0x000000); // Black (no indicator)
    setEncoderRGBIfChanged(2, 0x000000); // Black (no indicator)
    setEncoderRGBIfChanged(3, blueColor.r << 16 | blueColor.g << 8 | blueColor.b);
  }
  
  // Update marquee animation for noteShift mode OR song mode
  extern bool songModeActive;
  extern Mode songMode;
  extern int ledModules;
  if (currentMode == &noteShift || songModeActive || currentMode == &songMode) {
    // Make marquee slower in song mode; half speed on 1/1B (16-wide) so it matches 2-module feel
    float speed = (currentMode == &noteShift) ? 1.0f : 0.2f;
    if (ledModules == 1) speed *= 0.5f;
    
    if (movingForward) {
      marqueePos = marqueePos + speed;
      if (marqueePos > maxX) {
        marqueePos = maxX;
        movingForward = false;
      }
    } else {
      marqueePos = marqueePos - speed;
      if (marqueePos < 1) {
        marqueePos = 1;
        movingForward = true;
      }
    }
  }
}

FLASHMEM void drawText(const char *text, int startX, int startY, CRGB color) {
  int xOffset = startX;

  for (int i = 0; text[i] != '\0'; i++) {
    drawChar(text[i], xOffset, startY, color);
    xOffset += alphabet[text[i] - 32][0] + 1;  // Advance by char width + 1 space
  }
}

FLASHMEM void drawChar(char c, int x, int y, CRGB color) {
  if (c < 32 || c > 126) return;  // Skip unsupported characters

  uint8_t index = c - 32;              // Calculate index in alphabet array
  uint8_t width = alphabet[index][0];  // Get the width of the character

  for (int col = 0; col < width; col++) {
    uint8_t columnData = alphabet[index][col + 1];  // Get column data

    // Reverse the bits to flip the character vertically
    uint8_t flippedColumn = 0;
    for (int row = 0; row < 5; row++) {
      if (columnData & (1 << row)) {
        flippedColumn |= (1 << (4 - row));  // Reverse the row positions
      }
    }

    for (int row = 0; row < 5; row++) {
      if (flippedColumn & (1 << row)) {  // Check if the bit is set
        light(x + col, y + row, color);  // Light up the corresponding LED
      }
    }
  }
}

FLASHMEM void drawNumber(float count, CRGB color, int topY) {
  char buffer[16];

  // Check if the number is "effectively" an integer
  if (fabs(count - (int)count) < 0.01) {
    // It's a whole number, print as int
    sprintf(buffer, "%d", (int)count);
  } else {
    // It's a float with decimals, print with 2 decimals
    dtostrf(count, 0, 2, buffer);  // Example: 1.25 -> "1.25"
  }

  // Dynamically calculate pixel width for alignment
  int textPixelWidth = 0;
  for (int i = 0; buffer[i] != '\0'; i++) {
    if (buffer[i] >= 32 && buffer[i] <= 126) {
      textPixelWidth += alphabet[buffer[i] - 32][0] + 1;  // Char width + 1 space
    }
  }

  int startX = (maxX + 1) - textPixelWidth;  // Align text to right side of display
  if (startX < 0) startX = 0;

  drawText(buffer, startX, topY, color);
  FastLEDshow();
}

FLASHMEM void drawVelocity() {
  unsigned int vy = currentMode->pos[0];        // Velocity on encoder[0]
  unsigned int probStep = currentMode->pos[1];  // Probability on encoder[1]
  unsigned int condStep = currentMode->pos[2];  // Condition on encoder[2] (3rd)
  unsigned int cv = currentMode->pos[3];        // Channel volume on encoder[3] (4th)

  // Map classic 16-wide layout coords onto full maxX (32 for LED 2 / 2B).
  auto sx = [](int x16) -> int {
    if ((int)maxX <= 16) return x16;
    return 1 + (x16 - 1) * ((int)maxX - 1) / 15;
  };

  FastLEDclear();

  // Draw velocity bar (classic x=2-3)
  int velX1 = sx(2), velX2 = sx(3);
  for (int x = velX1; x <= velX2; x++) {
    for (unsigned int y = 1; y < vy + 1; y++) {
      light(x, y, CRGB(y * y, 20 - y, 0));
    }
  }

  // Probability frame + bars (classic x=5-8)
  int pL = sx(5), pR = sx(8), pInnerL = sx(6), pInnerR = sx(7);
  CRGB darkWhite = CRGB(30, 30, 30);
  light(pL, 1, darkWhite);
  light(pInnerL, 1, darkWhite);
  light(pInnerR, 1, darkWhite);
  light(pR, 1, darkWhite);
  light(pL, 16, darkWhite);
  light(pInnerL, 16, darkWhite);
  light(pInnerR, 16, darkWhite);
  light(pR, 16, darkWhite);

  for (unsigned int y = 2; y <= 15; y++) {
    light(pL, y, darkWhite);
    light(pR, y, darkWhite);
  }

  for (int x = pInnerL; x <= pInnerR; x++) {
    if (probStep == 1) {
      light(x, 2, CRGB(100, 0, 0));
      light(x, 3, CRGB(100, 0, 0));
    }
    if (probStep == 2) {
      light(x, 5, CRGB(150, 50, 0));
      light(x, 6, CRGB(150, 50, 0));
    }
    if (probStep == 3) {
      light(x, 8, CRGB(150, 150, 0));
      light(x, 9, CRGB(150, 150, 0));
    }
    if (probStep == 4) {
      light(x, 11, CRGB(0, 150, 150));
      light(x, 12, CRGB(0, 150, 150));
    }
    if (probStep == 5) {
      light(x, 14, CRGB(0, 200, 0));
      light(x, 15, CRGB(0, 200, 0));
    }
  }

  // Condition display under 3rd encoder (indicator 3)
  const char* numeratorText;
  const char* denominatorText;
  CRGB textColor;
  if (condStep == 1) {
    numeratorText = "1"; denominatorText = "1"; textColor = CRGB(0, 200, 0);
  } else if (condStep == 2) {
    numeratorText = "1"; denominatorText = "2"; textColor = CRGB(0, 0, 255);
  } else if (condStep == 3) {
    numeratorText = "1"; denominatorText = "4"; textColor = CRGB(200, 0, 255);
  } else if (condStep == 4) {
    numeratorText = "1"; denominatorText = "8"; textColor = CRGB(255, 100, 0);
  } else if (condStep == 5) {
    numeratorText = "1"; denominatorText = "X"; textColor = CRGB(0, 200, 200);
  } else if (condStep == 6) {
    numeratorText = "2"; denominatorText = "1"; textColor = CRGB(0, 150, 255);
  } else if (condStep == 7) {
    numeratorText = "4"; denominatorText = "1"; textColor = CRGB(150, 0, 255);
  } else if (condStep == 8) {
    numeratorText = "8"; denominatorText = "1"; textColor = CRGB(255, 150, 0);
  } else if (condStep == 9) {
    numeratorText = "X"; denominatorText = "1"; textColor = CRGB(0, 255, 200);
  } else if (condStep == 10) {
    numeratorText = "F"; denominatorText = "F"; textColor = CRGB(255, 255, 0);
  } else if (condStep == 11) {
    numeratorText = "G"; denominatorText = "L"; textColor = CRGB(0, 255, 120);
  } else {
    numeratorText = "1"; denominatorText = "1"; textColor = CRGB(0, 200, 0);
  }

  // Condition is encoder 3 in both layouts; volume occupies encoder 4.
  int ix1, ix2, ix3;
  getIndicatorXPositions(3, ix1, ix2, ix3);
  drawText(numeratorText, ix1, 11, textColor);
  light(ix3 + 1, 10, darkWhite);
  light(ix3, 9, darkWhite);
  light(ix2, 8, darkWhite);
  light(ix1, 7, darkWhite);
  drawText(denominatorText, ix1 + 1, 2, textColor);

  // Channel volume under 4th encoder (indicator 4)
  int cvX1, cvX2, cvX3;
  getIndicatorXPositions(4, cvX1, cvX2, cvX3);
  for (int x = cvX2; x <= cvX3; x++) {
    for (unsigned int y = 1; y < cv + 1; y++) {
      light(x, y, CRGB(0, 20 - y, y * y));
    }
  }
}

// Compose at presentation time so menu/mute/solo screens get the same feedback.
// FastLEDshow restores the underlying framebuffer after presenting these bars.
bool neoSliderOverlayVisible() {
  for (int i = 0; i < NEOSLIDER_COUNT; ++i) {
    if (isNeoSliderEnabled(i) && neoSliderOverlayActive[i] && neoSliderOverlayAge[i] < 850) return true;
  }
  return false;
}

FLASHMEM void drawNeoSliderOverlay() {
  const unsigned long now = millis();
  const unsigned long dt = min(now - neoSliderOverlayFrame, 100UL);
  neoSliderOverlayFrame = now;
  const float ease = (float)dt / (45.0f + (float)dt);
  for (int i = 0; i < NEOSLIDER_COUNT; ++i) {
    if (!isNeoSliderEnabled(i) || !neoSliderOverlayActive[i]) continue;
    const unsigned long age = neoSliderOverlayAge[i];
    if (age >= 850) {
      neoSliderOverlayActive[i] = false;
      continue;
    }
    float &level = neoSliderOverlayLevel[i];
    level += (neoSliderVelScale[i] * 16.0f - level) * ease;
    const uint8_t fade = age <= 500 ? 255 : (uint8_t)((850 - age) * 255 / 350);
    CRGB base = col[neoSliderVoiceCh[i]];
    for (int y = 1; y <= 16; ++y) {
      // Fractional top pixel gives smooth travel between the sixteen rows.
      const float fill = constrain(level - (float)(y - 1), 0.0f, 1.0f);
      CRGB color = base;
      color.nscale8((uint8_t)(18 + fill * 150.0f));
      if (fill > 0.0f && fill < 1.0f) color = blend(color, CRGB::White, (uint8_t)(fill * 180));
      if (y == 1 && neoSliderVelScale[i] == 0.0f) color = CRGB(180, 0, 0);
      color.nscale8(fade);
      for (int x = sliderCols[i][0]; x <= sliderCols[i][1]; ++x) light(x, y, color);
    }
  }
}

FLASHMEM void drawCtrlVolumeOverlay(int volume) {
  int x1, x2, x3;
  getIndicatorXPositions(2, x1, x2, x3);
  const int startX = x2;
  const int endX = x3;
  volume = constrain(volume, 0, 16);

  if (volume == 0) {
    // Show a dim red dot to indicate muted state
    for (int x = startX; x <= endX; ++x) {
      light(x, 1, CRGB(60, 0, 0));
    }
    return;
  }

  for (int x = startX; x <= endX; ++x) {
    for (int y = 1; y <= volume; ++y) {
      uint8_t hue = mapf(y, 1, 16, 96, 0);         // Green -> Red (maximum volume)
      uint8_t value = mapf(y, 1, 16, 180, 255);    // Brighter towards the top
      CRGB color = CHSV(hue, 255, value);
      light(x, y, color);
    }
  }
}

FLASHMEM void drawInputGainOverlay(int gain, int maxGain) {
  int x1, x2, x3;
  getIndicatorXPositions(2, x1, x2, x3);
  const int startX = x2;
  const int endX = x3;
  gain = constrain(gain, 0, maxGain);
  maxGain = max(maxGain, 1);  // Prevent division by zero

  if (gain == 0) {
    // Show a dim blue dot to indicate zero gain
    for (int x = startX; x <= endX; ++x) {
      light(x, 1, CRGB(0, 0, 60));
    }
    return;
  }

  // Map gain to display height (1-16)
  int displayHeight = mapf(gain, 0, maxGain, 0, 16);
  displayHeight = constrain(displayHeight, 1, 16);

  for (int x = startX; x <= endX; ++x) {
    for (int y = 1; y <= displayHeight; ++y) {
      // Blue to violet gradient: hue from 160 (blue) to 240 (violet)
      uint8_t hue = mapf(y, 1, 16, 160, 240);
      uint8_t value = mapf(y, 1, 16, 180, 255);    // Brighter towards the top
      CRGB color = CHSV(hue, 255, value);
      light(x, y, color);
    }
  }
}

FLASHMEM void drawChannelNrOverlay(int channelNum, int channelIdx) {
  // channelNum / channelIdx: voice id (1–8, 11, 13, 14). col[] is indexed by voice.
  if (channelIdx < 0 || channelIdx >= NUM_CHANNELS) return;

  CRGB channelColor = col[channelIdx];
  char numStr[4];
  snprintf(numStr, sizeof(numStr), "%d", channelNum);

  int textPixelWidth = 0;
  for (int i = 0; numStr[i] != '\0'; i++) {
    if (numStr[i] >= 32 && numStr[i] <= 126) {
      textPixelWidth += alphabet[numStr[i] - 32][0] + 1;
    }
  }

  const int numberX = 2;
  // Samples sit on rows 2–9 → overlay at top. Synths 11/13/14 are on upper
  // rows → overlay at bottom so the flash does not cover the cursor.
  const bool topPlacement = (channelNum >= 1 && channelNum <= 8);
  // Synth helper: one blank row above the digits, then shift the whole
  // helper one row up (higher Y). Sample helpers keep their top placement.
  const int textY = topPlacement ? 12 : 3;
  const int borderY = topPlacement ? 10 : 9;
  const int bgY0 = topPlacement ? 11 : 2;
  const int bgY1 = topPlacement ? 16 : 8;
  const int overlayEndX = constrain(numberX + textPixelWidth, 1, (int)maxX);

  for (int x = 1; x <= overlayEndX; x++) {
    for (int y = bgY0; y <= bgY1 && y <= (int)maxY; y++) {
      light(x, y, CRGB(0, 0, 0));
    }
  }

  if (borderY >= 1 && borderY <= (int)maxY) {
    for (int x = 1; x <= overlayEndX; x++) {
      light(x, borderY, channelColor);
    }
  }

  drawText(numStr, numberX, textY, channelColor);
}

FLASHMEM void drawPageNrOverlay() {
  int pageNum;
  uint8_t slot;
  {
    toern_audio::StateGuard guard;
    pageNum = (int)GLOB.edit;
    slot = subpatternSlot;
  }
  // Right edge. Digits sit one row below the top (rows 11–15). No underline.
  pageNum = constrain(pageNum, 1, 999);
  const CRGB pageColor = CRGB(220, 220, 220);
  const int textY = 11;

  char numStr[8];
  snprintf(numStr, sizeof(numStr), "%c%d", 'A' + slot, pageNum);

  int textPixelWidth = 0;
  for (int i = 0; numStr[i] != '\0'; i++) {
    if (numStr[i] >= 32 && numStr[i] <= 126) {
      textPixelWidth += alphabet[numStr[i] - 32][0] + 1;
    }
  }

  int textStartX = (int)maxX + 1 - textPixelWidth;
  if (textStartX < 1) textStartX = 1;
  int boxStartX = max(1, textStartX - 1);
  int boxEndX = min((int)maxX, textStartX + textPixelWidth);

  for (int x = boxStartX; x <= boxEndX; x++) {
    for (int y = 11; y <= 15 && y <= (int)maxY; y++) {
      light(x, y, CRGB(0, 0, 0));
    }
  }
  drawText(numStr, textStartX, textY, pageColor);
}

// progressPercent 0–100: filled portion of the bar between frame uprights (x = 2 .. maxX-1).
// Caller should call FastLEDshow() after (throttled) updates during long I/O.
FLASHMEM void drawSampleLoadOverlay(uint8_t progressPercent) {
  if (progressPercent > 100) {
    progressPercent = 100;
  }

  FastLED.clear();

  const CRGB frameColor = CRGB(20, 20, 40);
  const CRGB textColor = CRGB(180, 220, 255);
  const CRGB trackColor = CRGB(10, 10, 24);

  // Frame around top area
  for (int x = 1; x <= (int)maxX; ++x) {
    light(x, 3, frameColor);
  }

  light(1, 4, frameColor);
  light(maxX, 4, frameColor);

  int safeChannel = constrain(GLOB.currentChannel, 1, NUM_CHANNELS - 1);
  CRGB barColor = col[safeChannel];

  const int x0 = 2;
  const int x1 = (int)maxX - 1;
  const int barCols = (x1 >= x0) ? (x1 - x0 + 1) : 0;
  int filledCols = 0;
  if (barCols > 0) {
    filledCols = ((int)progressPercent * barCols + 99) / 100;
    if (progressPercent >= 100) {
      filledCols = barCols;
    }
  }
  for (int x = x0; x <= x1; ++x) {
    int idx = x - x0;
    CRGB c = (idx < filledCols) ? barColor : trackColor;
    light(x, 4, c);
    light(x, 5, c);
  }

  drawText("LOAD", 2, 10, textColor);
}

bool autogenStatusVisible(){return autogenActive()&&(currentMode==&draw||currentMode==&singleMode);}
FLASHMEM static void drawAutogenPageState(unsigned playing,unsigned other,bool ready){
  for(unsigned x=1;x<=maxX;++x)light(x,maxY,CRGB::Black);
  for(unsigned page=1;page<=8;++page)light(page,maxY,CRGB(0,0,12));
  light(autogenMotifSlot(),maxY,CRGB(210,30,130));
  light(playing,maxY,CRGB(220,220,220));
  light(other,maxY,ready?CRGB(220,180,0):CRGB(200,0,0));
}
FLASHMEM void drawAutogenPages(){
  unsigned playing,other,progress;bool ready;
  autogenUiSnapshot(playing,other,ready,progress);
  drawAutogenPageState(playing,other,ready);
}
FLASHMEM static void drawAutogenActivity(unsigned progress,bool ready,uint32_t now){
  (void)ready;(void)now;
  const bool performance=autogenViewingPerformance();
  const CRGB dim=performance?CRGB(4,12,30):CRGB(30,4,18);
  const CRGB filled=performance?CRGB(40,100,230):CRGB(230,30,150);
  if(maxX>=32){
    unsigned cue=0;bool towardFill=false;
    autogenFormCue(cue,towardFill);
    const CRGB cueDim=towardFill?CRGB(48,18,0):CRGB(40,0,0);
    const CRGB cueLit=towardFill?CRGB(255,120,0):CRGB(255,0,0);
    for(unsigned x=16;x<=23;++x)light(x,16,x-16<cue?cueLit:cueDim);
    for(unsigned x=24;x<=maxX;++x)light(x,16,x-24<progress?filled:dim);
    return;
  }
  const unsigned first=maxX>4?maxX-4:1;
  for(unsigned x=first;x<=maxX;++x)
    light(x,16,x-first<progress?filled:dim);
}
FLASHMEM void drawAutogenStatus(){
  if(!autogenStatusVisible())return;
  unsigned playing,other,progress;bool ready;
  autogenUiSnapshot(playing,other,ready,progress);
  drawAutogenPageState(playing,other,ready);
  drawAutogenActivity(progress,ready,millis());
  // Keep the two virtual performance slots visible on both layouts.
  light(playing,maxY,CRGB(220,220,220));
  light(other,maxY,ready?CRGB(220,180,0):CRGB(200,0,0));
}

void drawPages() {
  if(autogenActive()){drawAutogenPages();return;}
  //GLOB.edit = 1;
  CRGB ledColor;
  extern int loopLength;
  const unsigned int numModules = max(1u, maxX / MATRIX_WIDTH);
  const unsigned int effectiveMaxPages = maxPages / numModules;  // 1 module:16 pages, 2 modules:8 pages
  extern bool voiceMode;
  extern bool songModeActive;
  const bool voiceDots = !autogenActive() && voiceMode && !songModeActive;
  const unsigned int effectiveLoopLength = (!autogenActive() && !voiceDots && loopLength > 0) ? min((unsigned int)loopLength, effectiveMaxPages) : 0;

  // First, clear the entire top row across all matrices
  for (unsigned int x = 1; x <= maxX; x++) {
    light(x, maxY, CRGB(0, 0, 0));  // Clear to black
  }

  // LOOP active: fill y=16 across all matrices with loop background color.
  // VMOD leaves this wash off; LOOP's stored value is unchanged.
  if (effectiveLoopLength > 0) {
    for (unsigned int x = 1; x <= maxX; x++) {
      light(x, maxY, CRGB(10, 0, 0));
    }
  }

  // Then draw page indicators only on matrix 1 (slots 1..16).
  // Pages above effectiveMaxPages are intentionally left black (no "no more pages" indicator).
  for (unsigned int p = 1; p <= maxPages && p <= MATRIX_WIDTH; p++) {
    if (p > effectiveMaxPages) {
      continue;
    }

    extern uint16_t voicePageMask[16];
    extern unsigned int voicePageFor(int channel, unsigned int globalPage);
    extern unsigned int beatForUI;
    int voiceCh = (int)GLOB.currentChannel;
    if (voiceCh < 0) voiceCh = 0;
    if (voiceCh > 15) voiceCh = 15;
    unsigned int voicePlayPage = 0;
    if (voiceDots && isNowPlaying && maxX > 0 && beatForUI > 0) {
      voicePlayPage = voicePageFor(voiceCh, ((beatForUI - 1) / maxX) + 1);
    }
    bool voiceHas = voiceDots && voiceCh > 0 && (voicePageMask[voiceCh] & (uint16_t)(1u << (p - 1)));

    // Check if page is outside loop range when loop mode is active
    bool outsideLoop = (effectiveLoopLength > 0 && p > effectiveLoopLength);
    
    if (voiceDots) {
      bool playingHere = voicePlayPage == p;
      if (playingHere && GLOB.edit == p) {
        ledColor = CRGB(255, 255, 50);
      } else if (playingHere) {
        ledColor = CRGB(0, 255, 0);
      } else if (GLOB.edit == p) {
        ledColor = CRGB(255, 255, 0);
      } else {
        ledColor = voiceHas ? CRGB(220, 220, 220) : CRGB(1, 0, 0);
      }
    } else if (outsideLoop) {
      // Pages outside loop range are dark red
      ledColor = CRGB(10, 0, 0);
    } else {
      // Normal page coloring logic
      // If the page is the current one, set the LED to white
      if (GLOB.page == p && GLOB.edit == p) {
        //ledColor = isNowPlaying ? CRGB(20, 255, 20) : CRGB(200, 250, 200);
        ledColor = CRGB(255, 255, 50);  // Playing and editing
      } else if (GLOB.page == p) {
        //ledColor = isNowPlaying ? CRGB(0, 15, 0) : CRGB(0, 0, 35);
        ledColor = CRGB(0, 255, 0);  // Playing
      } else {
        if (GLOB.edit == p) {
          //ledColor = GLOB.page == p ? CRGB(50, 50, 50) : CRGB(20, 20, 20);
          ledColor = CRGB(255, 255, 0);  // Editing
        } else {
          uint16_t subpatternMask = 0;
          const bool subpatternPages = subpatternBrowsePageMask(&subpatternMask);
          const bool pageFilled = subpatternPages
              ? (subpatternMask & (uint16_t)(1u << (p - 1))) != 0
              : hasNotes[p];
          ledColor = pageFilled ? CRGB(0, 0, 35) : CRGB(1, 0, 0);  // Has notes / empty
        }
      }
    }

    // Set this page-slot LED color only on matrix 1
    light(p, maxY, ledColor);
  }

  // After the loop, update the maxValues for Page-select-knob
  //currentMode->maxValues[1] = lastPage + 1;

  // Show green bezier when song mode is active (similar to noteshift marquee) on y=1
  extern bool songModeActive;
  extern float marqueePos;
  if (songModeActive) {
    light(round(marqueePos), 1, CRGB(0, 80, 0));  // Darker green moving marquee on y=1
  }
}

/************************************************
      DRAW SAMPLES
  *************************************************/
FLASHMEM void drawTriggers() {
  const bool performance=autogenViewingPerformance();
  ToernNoteScope<decltype(note)> displayScope(note,performance?autogenPlaybackGrid():note);
  const unsigned displayPage=performance?autogenPage():GLOB.edit;
  // why?
  //GLOB.edit = 1;
  extern bool voiceMode;
  extern bool songModeActive;
  extern unsigned int voiceOwnedStep(unsigned int row, unsigned int col, unsigned int globalPage);
  extern void voiceFillColumn(unsigned int col, unsigned int globalPage, unsigned int srcOut[16]);
  extern unsigned int voicePickStep(const unsigned int src[16], unsigned int row);
  extern unsigned int beatForUI;
  const bool voiceGrid = !autogenActive() && voiceMode && isNowPlaying && !songModeActive && !subpatternPreviewVisible();
  unsigned int voiceGlobalPage = 1;
  if (voiceGrid && beatForUI > 0 && maxX > 0) voiceGlobalPage = ((beatForUI - 1) / maxX) + 1;
  const bool isSingle = GLOB.singleMode&&!performance;
  const bool isSimpleNotes = (simpleNotesView == 1 && !isSingle&&!performance);

  // Cache mute states for this frame (channels are small; avoid repeated getMuteState() calls).
  // Use getMuteStateForUI() to show mutes for the edit page (what you're viewing)
  bool muteCache[maxY + 1];
  extern bool getMuteStateForUI(int channel);
  for (unsigned int ch = 0; ch <= maxY; ++ch) {
    muteCache[ch] = getMuteStateForUI(ch);
  }

  // Cache blink phase once per frame (used for condition/probability effects).
  const unsigned long now = millis();
  const uint8_t blinkPhase = (uint8_t)((now / 300) & 0x1);

  unsigned int voiceSrc[16];
  unsigned int voiceSrcCol = 0;

  for (unsigned int ix = 1; ix < maxX + 1; ix++) {
    if (voiceGrid && voiceSrcCol != ix) {
      voiceFillColumn(ix, voiceGlobalPage, voiceSrc);
      voiceSrcCol = ix;
    }
    for (unsigned int iy = 1; iy < maxY + 1; iy++) {
      unsigned int globalX;
      if (voiceGrid) {
        globalX = voicePickStep(voiceSrc, iy);
        if (globalX == 0) continue;
      } else {
        unsigned int rowPage = displayPage > 0 ? displayPage : 1;
        globalX = (rowPage - 1) * maxX + ix;
      }
      Note *viewed = (voiceGrid||performance) ? nullptr : subpatternViewedNote(ix, iy);
      Note &cell = viewed ? *viewed : note[globalX][iy];
      int thisNote = cell.channel;
      if (thisNote <= 0) continue;
      const bool shadowed = viewed ? subpatternViewedShadowed(ix, iy) : canPaintOverShadowed(globalX, iy, 0);
      auto drawNoteColor = [&](CRGB color) {
        if (shadowed) {
          color.r = (unsigned int)color.r / 5u;
          color.g = (unsigned int)color.g / 5u;
          color.b = (unsigned int)color.b / 5u;
        }
        light(ix, iy, color);
      };


      // Simple Notes View: draw notes at their voice Y position and clear original position.
      // Do it in one pass to avoid a second full scan of the grid.
      if (isSimpleNotes && !voiceGrid) {
        int voiceY = thisNote + 1;
        if (voiceY >= 1 && voiceY <= (int)maxY) {
          drawNoteColor(CRGB(0, 0, 0));
          if (muteCache[thisNote]) {
            light(ix, voiceY, col_base[thisNote]);
          } else {
            light(ix, voiceY, col[thisNote]);
          }
        }
        continue;
      }

      const bool muted = muteCache[thisNote];
      if (!muted) {
        // Single-mode: highlight current channel with condition/probability effects
        if (isSingle && thisNote == (int)GLOB.currentChannel) {
          uint8_t prob = cell.probability;
          uint8_t cond = cell.condition;
          if (cond == 0) cond = 1;

          CRGB noteColor = UI_BRIGHT_WHITE;

          // Condition blink colors (use cached blinkPhase)
          if (cond == 2) {
            noteColor = (blinkPhase == 0) ? CRGB(0, 0, 255) : UI_BRIGHT_WHITE;
          } else if (cond == 4) {
            noteColor = (blinkPhase == 0) ? CRGB(200, 0, 255) : UI_BRIGHT_WHITE;
          } else if (cond == 8) {
            noteColor = (blinkPhase == 0) ? CRGB(255, 100, 0) : UI_BRIGHT_WHITE;
          } else if (cond == 16) {
            noteColor = (blinkPhase == 0) ? CRGB(0, 200, 200) : UI_BRIGHT_WHITE;
          } else if (cond == 17) {
            noteColor = (blinkPhase == 0) ? CRGB(0, 150, 255) : UI_BRIGHT_WHITE;
          } else if (cond == 18) {
            noteColor = (blinkPhase == 0) ? CRGB(150, 0, 255) : UI_BRIGHT_WHITE;
          } else if (cond == 19) {
            noteColor = (blinkPhase == 0) ? CRGB(255, 150, 0) : UI_BRIGHT_WHITE;
          } else if (cond == 20) {
            noteColor = (blinkPhase == 0) ? CRGB(0, 255, 200) : UI_BRIGHT_WHITE;
          } else if (cond == NOTE_CONDITION_GLIDE) {
            noteColor = (blinkPhase == 0) ? CRGB(0, 255, 120) : UI_BRIGHT_WHITE;
          } else if (prob < 100) {
            // Probability blink (red/white)
            if (blinkPhase == 0) {
              uint8_t redIntensity = mapf(prob, 0, 100, 255, 80);
              noteColor = CRGB(redIntensity, 0, 0);
            } else {
              uint8_t brightness = mapf(prob, 0, 100, 30, 255);
              noteColor.nscale8(brightness);
            }
          }

          drawNoteColor(noteColor);
        } else {
          drawNoteColor(col[thisNote]);
        }

        if (thisNote != (int)GLOB.currentChannel && currentMode == &singleMode&&!performance) {
          drawNoteColor(col_base[thisNote]);
        }
      } else {
        // Muted: use dark white in single mode, otherwise use base color
        if (isSingle) {
          drawNoteColor(UI_DIM_WHITE);  // Dark white for muted triggers in single mode
        } else {
          drawNoteColor(col_base[thisNote]);
        }
      }
    }
  }
}

/************************************************
      TIMER
  *************************************************/

// Sideways embers. Fixed pool, no heap. FLASHMEM: keep this out of ITCM when FIRE is off.
struct FireFly {
  int8_t x;
  int8_t y;
  int8_t drift;
  uint8_t life;
  uint8_t ch;
};
static const int FIRE_POOL = 25;
static FireFly fireFlies[FIRE_POOL];
static uint8_t fireSeenCol = 0;
static uint16_t fireSeenPage = 0;
static unsigned long fireTickAt = 0;
static bool firePoolActive = false;

static void fireClear() {
  if (!firePoolActive) return;
  for (int i = 0; i < FIRE_POOL; i++) fireFlies[i].life = 0;
  firePoolActive = false;
}

FLASHMEM static int fireLiving() {
  int n = 0;
  for (int i = 0; i < FIRE_POOL; i++) if (fireFlies[i].life) n++;
  return n;
}

FLASHMEM static int fireOldestSlot() {
  int slot = 0;
  uint8_t best = 255;
  for (int i = 0; i < FIRE_POOL; i++) {
    if (!fireFlies[i].life) return i;
    if (fireFlies[i].life < best) {
      best = fireFlies[i].life;
      slot = i;
    }
  }
  return slot;
}

FLASHMEM static void fireTrim(int cap) {
  for (;;) {
    int living = 0;
    int oldest = -1;
    uint8_t best = 255;
    for (int i = 0; i < FIRE_POOL; i++) {
      if (!fireFlies[i].life) continue;
      living++;
      if (fireFlies[i].life < best) {
        best = fireFlies[i].life;
        oldest = i;
      }
    }
    if (living <= cap || oldest < 0) return;
    fireFlies[oldest].life = 0;
  }
}

FLASHMEM static void fireSpawnOne(int x, int y, uint8_t ch, int n) {
  if (ch < 1 || ch > 14) return;
  int8_t drift = (n & 1) ? 1 : -1;
  // 90° from the old rise: leave the playhead sideways, spread up/down.
  int nx = x + 1;
  int ny = y - drift;
  if (nx > (int)maxX) nx = x;
  if (ny < 1) ny = 1;
  if (ny >= (int)maxY) ny = (int)maxY - 1;
  if (nx < 1) nx = 1;
  if (ny < 1 || ny >= (int)maxY) return;
  FireFly &f = fireFlies[fireOldestSlot()];
  f.x = (int8_t)nx;
  f.y = (int8_t)ny;
  f.drift = drift;
  f.life = 10;
  f.ch = ch;
  firePoolActive = true;
}

FLASHMEM static void fireSpawnColumn(const uint8_t *xs, const uint8_t *ys, const uint8_t *chs, int nHits) {
  extern uint8_t fireLevel;
  if (!nHits || !fireLevel) return;
  int cap = fireLevel;
  if (cap > FIRE_POOL) cap = FIRE_POOL;
  if (cap < 1) cap = 1;
  int room = cap - fireLiving();
  int born = room > 0 ? room : (cap + 3) / 4;
  if (born < 1) born = 1;
  if (born > cap) born = cap;
  for (int n = 0; n < born; n++) {
    int h = n % nHits;
    fireSpawnOne(xs[h], ys[h], chs[h], n);
  }
  fireTrim(cap);
}

FLASHMEM static void firePixel(int x, int y, int playX, const CRGB &c) {
  if (x < 1 || x > (int)maxX || y < 1 || y >= (int)maxY) return;
  if (x == playX) return;
  light(x, y, c);
}

FLASHMEM static void fireDraw(int playX) {
  extern uint8_t fireSize;
  extern uint8_t fireGravity;
  extern uint8_t fireColor;
  extern CRGB col[];
  if (!firePoolActive) return;
  unsigned long now = millis();
  const bool step = (unsigned long)(now - fireTickAt) >= 32;
  if (step) fireTickAt = now;
  const int gravPeriod = fireGravity ? (9 - (int)fireGravity) : 0;
  bool any = false;
  for (int i = 0; i < FIRE_POOL; i++) {
    FireFly &f = fireFlies[i];
    if (!f.life) continue;
    if (step) {
      f.life--;
      if ((f.life & 1) == 0) {
        f.x = (int8_t)(f.x + 1);
        if ((f.life & 2) == 0) f.y = (int8_t)(f.y - f.drift);
      }
      if (gravPeriod > 0 && (f.life % gravPeriod) == 0) f.x = (int8_t)(f.x - 1);
    }
    if (!f.life || f.y < 1 || f.y >= (int)maxY || f.x < 1 || f.x > (int)maxX || f.ch < 1 || f.ch > 14) {
      f.life = 0;
      continue;
    }
    any = true;
    if (f.x == playX) continue;
    CRGB voice = col[f.ch];
    CRGB base = voice;
    if (fireColor == 0) base = CRGB(230, 230, 230);
    else if (fireColor < 8) base = blend(CRGB(230, 230, 230), voice, (uint8_t)(fireColor * 32));
    uint8_t scale = (uint8_t)(f.life * 25);
    base.nscale8(scale);
    if (fireSize >= 2) {
      CRGB side = base;
      side.nscale8(110);
      firePixel(f.x, f.y - 1, playX, side);
      firePixel(f.x, f.y + 1, playX, side);
    }
    if (fireSize >= 3) {
      CRGB up = base;
      up.nscale8(80);
      firePixel(f.x + 1, f.y, playX, up);
    }
    if (fireSize >= 4) {
      CRGB corner = base;
      corner.nscale8(50);
      firePixel(f.x + 1, f.y - 1, playX, corner);
      firePixel(f.x + 1, f.y + 1, playX, corner);
    }
    if (f.life > 5 && f.x > 1) {
      CRGB trail = base;
      trail.nscale8(64);
      firePixel(f.x - 1, f.y, playX, trail);
    }
    firePixel(f.x, f.y, playX, base);
  }
  if (!any) firePoolActive = false;
}

FLASHMEM void drawTimer() {
  const bool performance=autogenViewingPerformance();
  ToernNoteScope<decltype(note)> displayScope(note,performance?autogenPlaybackGrid():note);
 
  unsigned int timer = ((beatForUI - 1) % maxX + 1);
  
  // Calculate which page beatForUI belongs to
  unsigned int beatForUIPage = (beatForUI - 1) / maxX + 1;

  // Determine which page to check against for timer display
  extern bool SMP_FLOW_MODE;
  extern bool SMP_PATTERN_MODE;
  extern int patternMode;
  bool shouldShowTimer = false;
  
  extern bool voiceMode;
  extern bool songModeActive;
  extern void voiceFillColumn(unsigned int col, unsigned int globalPage, unsigned int srcOut[16]);
  extern unsigned int voicePickStep(const unsigned int src[16], unsigned int row);
  const bool voiceGrid = !autogenActive() && voiceMode && isNowPlaying && !songModeActive && !subpatternPreviewVisible();
  if (autogenActive()) {
    shouldShowTimer=true;
  } else if (voiceGrid) {
    // The grid is one composite voice page, so the shared column is always visible.
    shouldShowTimer = true;
  } else if (SMP_FLOW_MODE) {
    // FLOW mode: playback is identical to normal play.
    // ONLY difference: the visible page follows beatForUI (handled by setting GLOB.edit in the main loop).
    // Therefore, show the timer when beatForUI belongs to the page currently being displayed (GLOB.edit).
    shouldShowTimer = (beatForUIPage == GLOB.edit);
  } else if (SMP_PATTERN_MODE) {
    // NEXT may display a target page while another page finishes. Do not draw
    // the old page's playhead over the target page's notes.
    shouldShowTimer =
        (patternMode != 3) || (beatForUIPage == GLOB.edit);
  } else {
    // Normal mode (not pattern mode): GLOB.edit is what the user is viewing/editing
    // GLOB.page can automatically switch in normal mode, but GLOB.edit only
    // changes when user manually switches pages via encoder
    // We want to show timer if beatForUI belongs to the page being edited
    shouldShowTimer = (beatForUIPage == GLOB.edit);
  }

  // Show timer if conditions are met
  if (shouldShowTimer) {
      if (timer < 1) timer = 1;
      extern uint8_t fireVoice;
      extern uint8_t fireLevel;
      const bool fireOn = fireVoice && fireLevel;
      if (!fireOn) fireClear();

      uint8_t fireHits = 0;
      uint8_t fireHitX[15];
      uint8_t fireHitY[15];
      uint8_t fireHitCh[15];
      bool freshCol = false;
      if (fireOn) {
        freshCol = (timer != fireSeenCol) || (beatForUIPage != fireSeenPage);
        if (freshCol) {
          fireSeenCol = (uint8_t)timer;
          fireSeenPage = (uint16_t)beatForUIPage;
        }
      }
      unsigned int voiceSrc[16];
      bool voiceSrcReady = false;
      const CRGB playheadColor = performance?CRGB(0,20,0):subpatternShowingOtherSlot() ? CRGB(10, 10, 0) : CRGB(10, 0, 0);
      for (unsigned int y = 1; y < maxY; y++) {
        unsigned int srcStep;
        if (voiceGrid) {
          if (!voiceSrcReady) {
            voiceFillColumn(timer, beatForUIPage, voiceSrc);
            voiceSrcReady = true;
          }
          srcStep = voicePickStep(voiceSrc, y);
          if (srcStep == 0) {
            light(timer, y, playheadColor);
            continue;
          }
        } else {
          unsigned int notePage = performance?autogenPage():(GLOB.edit > 0 ? GLOB.edit : 1);
          srcStep = (notePage - 1) * maxX + timer;
        }
        int ch = note[srcStep][y].channel;
        // Keep inaudible hits dim instead of flashing them with the playhead.
        if (ch > 0 && canPaintOverShadowed(srcStep, y, 0)) continue;
        light(timer, y, playheadColor);

        if (ch> 0) {
          if (getMuteState(ch) == false) {
            const bool lit = performance || !GLOB.singleMode || (GLOB.currentChannel == ch);
            if (lit) {
              light(timer, y, UI_BRIGHT_WHITE);
              if (fireOn && freshCol && fireHits < 15 &&
                  (fireVoice == 15 || (uint8_t)ch == fireVoice)) {
                fireHitX[fireHits] = (uint8_t)timer;
                fireHitY[fireHits] = (uint8_t)y;
                fireHitCh[fireHits] = (uint8_t)ch;
                fireHits++;
              }
            }
          } else {
            if( !GLOB.singleMode ) light(timer, y, CRGB(00, 00, 00));
          }
        }
      }
      if (fireOn) {
        if (freshCol && fireHits) fireSpawnColumn(fireHitX, fireHitY, fireHitCh, fireHits);
        fireDraw((int)timer);
      }
    } else {
      fireClear();
    }
}

FLASHMEM static int countLabelWidth(const char *text) {
  int w = 0;
  for (int i = 0; text[i] != '\0'; i++) {
    if (text[i] >= 32 && text[i] <= 126) w += alphabet[text[i] - 32][0] + 1;
  }
  if (w > 0) w -= 1;
  return w;
}

FLASHMEM static int countLabelX(const char *text) {
  int x = (((int)maxX - countLabelWidth(text)) / 2) + 1;
  if (x < 1) x = 1;
  return x;
}

FLASHMEM void drawFilterResetOverlay() {
  const int cx = (int)((maxX + 1) / 2);
  const int cy = (int)((maxY + 1) / 2);
  for (int x = cx - 4; x <= cx + 5; ++x) {
    for (int y = cy - 4; y <= cy + 3; ++y) light(x, y, CRGB::Black);
  }
  static const int8_t points[][2] = {
    {-3,-1}, {-2,-2}, {-1,-3}, {0,-2}, {1,-1}, {2,0}, {3,1}, {4,2}
  };
  for (const auto &point : points) light(cx + point[0], cy + point[1], CRGB(0, 0, 255));
}

bool fillRequestOverlayVisible() {
  return fillRequestOverlayChannel >= 0
      && (int32_t)(fillRequestOverlayUntil - (uint32_t)millis()) > 0;
}

FLASHMEM void drawCopyArmedLabel() {
  if (!GLOB.activeCopy) return;
  if (currentMode != &draw && currentMode != &singleMode) return;
  const char *label = "c+p";
  const int x = countLabelX(label);
  const int y = ((int)maxY - 5) / 2 + 1;
  const int endX = min((int)maxX, x + countLabelWidth(label));
  for (int xx = max(1, x - 1); xx <= endX; ++xx) {
    for (int yy = max(1, y - 1); yy <= min((int)maxY, y + 5); ++yy) {
      light(xx, yy, CRGB::Black);
    }
  }
  drawText(label, x, y, CRGB(255, 255, 0));
}

void drawCenteredOverlayLabel(const char *label, CRGB color) {
  const int x = countLabelX(label);
  const int y = ((int)maxY - 5) / 2 + 1;
  const int endX = min((int)maxX, x + countLabelWidth(label));
  for (int xx = max(1, x - 1); xx <= endX; ++xx) {
    for (int yy = max(1, y - 1); yy <= min((int)maxY, y + 5); ++yy) {
      light(xx, yy, CRGB::Black);
    }
  }
  drawText(label, x, y, color);
}

FLASHMEM void drawFillRequestOverlay() {
  if (!fillRequestOverlayVisible()) return;
  drawCenteredOverlayLabel("FILL", col[fillRequestOverlayChannel]);
}

FLASHMEM static void drawCountDigit(int n) {
  if (n < 1 || n > 4) return;
  char countText[4];
  snprintf(countText, sizeof(countText), "%d", n);
  const char *recLabel = "REC";
  const int countY = 3;
  const int recY = 9;     // 1 empty row under the digit (digit ends at 7)
  const int recX = countLabelX(recLabel);
  const int countX = countLabelX(countText);
  int bgStartX = min(recX, countX);
  int recW = countLabelWidth(recLabel);
  int countW = countLabelWidth(countText);
  int bgEndX = max(recX + recW - 1, countX + countW - 1);
  bgStartX = max(1, bgStartX);
  bgEndX = min((int)maxX, bgEndX);
  const int bgStartY = min(recY, countY);
  const int bgEndY = max(recY, countY) + 4;
  for (int x = bgStartX; x <= bgEndX; x++) {
    for (int y = bgStartY; y <= bgEndY; y++) {
      if (x >= 1 && x <= (int)maxX && y >= 1 && y <= (int)maxY) {
        light(x, y, CRGB(0, 0, 0));
      }
    }
  }
  CRGB countColor;
  if (n == 1) countColor = CRGB(255, 255, 255);
  else if (n == 2) countColor = CRGB(0, 255, 0);
  else if (n == 3) countColor = CRGB(255, 255, 0);
  else countColor = CRGB(255, 0, 0);
  drawText(recLabel, recX, recY, CRGB(255, 0, 0));
  drawText(countText, countX, countY, countColor);
}

FLASHMEM void drawCountIn() {
  extern bool countInActive;
  extern int countInBeat;
  if (countInActive && countInBeat > 0 && countInBeat <= 4) {
    drawCountDigit(countInBeat);
  }
}

FLASHMEM void drawSensCountIn() {
  extern bool sensCountActive;
  extern int sensCountSec;
  if (sensCountActive && sensCountSec >= 1 && sensCountSec <= 3) {
    drawCountDigit(sensCountSec);
  }
}

int mapXtoPageOffset(int x) {
  return x - (GLOB.edit - 1) * maxX;
}

/************************************************
      USER CURSOR
  *************************************************/
void drawCursor() {
  if (dir == 1)
    pulse += 8;
  if (dir == -1)
    pulse -= 8;
  if (pulse > 230) {
    dir = -1;
  }
  if (pulse < 1) {
    dir = 1;
  }

  int cursorX = mapXtoPageOffset(GLOB.x);
  int cursorY = GLOB.y;

  uint8_t hue = pulse; // Directly use pulse as hue for smooth cycling
  // The AGEN performance view shows the playing page; the cursor is read-only there.
  const Note &cell = autogenViewingPerformance() && cursorX >= 1 && cursorX <= (int)maxX
      ? autogenPlaybackGrid()[(autogenPage() - 1) * maxX + cursorX][cursorY]
      : note[GLOB.x][GLOB.y];
  if (cell.channel) {
    
    CRGB color = col[cell.channel];  // aus deiner col[] Farbpalette
    light(cursorX, cursorY, color.nscale8_video(pulse));  // pulse = animierte Helligkeit

  }else{
    light(cursorX, cursorY, CHSV(hue, 255, 255)); // Full saturation and brightness
  }
}

FLASHMEM void drawBrightness() {
  // Map brightness 3-255 to 1-16 LEDs (16 positions)
  // Formula: numLEDs = ((ledBrightness - 3) * 16) / (255 - 3) + 1
  // This maps: 3 -> 1 LED, 255 -> 16 LEDs
  unsigned int numLEDs = ((ledBrightness - 3) * 16) / (255 - 3) + 1;
  numLEDs = constrain(numLEDs, 1, 16);
  
  // At default brightness, show yellow; otherwise white/gray
  bool atDefault = (ledBrightness == LED_BRIGHTNESS_DEFAULT);
  
  for (unsigned int x = 1; x <= numLEDs && x <= 16; x++) {
    CRGB color;
    if (atDefault) {
      color = CRGB(255, 255, 0);  // Yellow when at default
    } else {
      color = CRGB(16 * x, 16 * x, 16 * x);  // White/gray scale
    }
    light(x, 15, color);
    light(x, 16, color);
  }
}

static inline void drawIcon7x12_P(const uint8_t *data, int ox, int oy, CRGB color, int yOffset = 0) {
  for (uint8_t y = 0; y < ICON_H; y++) {
    for (uint8_t x = 0; x < ICON_W; x++) {
      if (icon7x12_on_P(data, x, y)) {
        // Icons are authored in a top-down coordinate system (y grows downward).
        // The LED grid uses y growing upward, so keep the legacy flip.
        light(ox + x, (int)maxY - (oy + y) + yOffset, color);
      }
    }
  }
}

FLASHMEM void showIconsAt(IconType ico, CRGB colors, int ox, int oy) {
  const uint8_t *data = nullptr;
  int yOffset = 0;

  switch (ico) {
    case ICON_DELETE:          data = icon_delete; break;
    case OLD_ICON_SAMPLEPACK:  data = OLD_icon_samplepack; break;
    case OLD_ICON_SAMPLE:      data = OLD_icon_sample; break;
    case OLD_ICON_LOADSAVE:    data = OLD_icon_loadsave; break;
    case OLD_ICON_LOADSAVE2:   data = OLD_icon_loadsave2; break;
    case ICON_NEW:             data = icon_new; break;
    case ICON_HOURGLASS:       data = icon_hourglass; yOffset = 2; break;

    case HELPER_LOAD:          data = helper_load; break;
    case HELPER_SEEK:          data = helper_seek; break;
    case HELPER_SEEKSTART:     data = helper_seekstart; break;
    case HELPER_FOLDER:        data = helper_folder; break;
    case HELPER_SAVE:          data = helper_save; break;
    case HELPER_EXIT:          data = helper_exit; break;
    case HELPER_SELECT:        data = helper_select; break;
    case HELPER_VOL:           data = helper_vol; break;
    case HELPER_BRIGHT:        data = helper_bright; break;
    case HELPER_BPM:           data = helper_bpm; break;
    case HELPER_MINUS:         data = helper_minus; break;

    case OLD_ICON_BPM:         data = OLD_icon_bpm; break;
    case OLD_ICON_VOL:         data = OLD_icon_vol; break;
    case ICON_SETTINGS:        data = icon_settings; break;
    case OLD_ICON_REC:         data = OLD_icon_rec; break;
    case OLD_ICON_REC2:        data = OLD_icon_rec2; break;

    case ICON_PACK:            data = icon_pack; break;
    case ICON_CLOCK:           data = icon_clock; break;
    case ICON_PATTERN:         data = icon_pattern; break;
    case ICON_FOLDER_BIG:      data = icon_folder_big; break;
    case ICON_FILE_BIG:        data = icon_file_big; break;
    case ICON_SYNC:            data = icon_sync; break;
    case ICON_VOLUME_BIG:      data = icon_volume_big; break;
    case ICON_SETTINGS_BIG:    data = icon_settings_big; break;
    case ICON_VIEW:            data = icon_view; break;
    case ICON_SAMPLE_BIG:      data = icon_sample_big; break;
    case ICON_ENGINE:          data = icon_engine; break;
    case ICON_MIDISYNC:        data = icon_midisync; break;
    case ICON_SONG:            data = icon_song; break;
    case ICON_RECORD:          data = icon_record; break;
    default: break;
  }

  if (data != nullptr) {
    drawIcon7x12_P(data, ox, oy, colors, yOffset);
  }
}

FLASHMEM void showIcons(IconType ico, CRGB colors) {
  const uint8_t *data = nullptr;
  int ox = 0;
  int oy = 0;
  int yOffset = 0;

  // Keep legacy placement by storing each icon's origin (top-left) in the old coordinate system.
  switch (ico) {
    case ICON_DELETE:     data = icon_delete;     ox = 1;  oy = 1;  break;
    case OLD_ICON_SAMPLEPACK: data = OLD_icon_samplepack; ox = 2;  oy = 1;  break;
    case OLD_ICON_SAMPLE:     data = OLD_icon_sample;     ox = 1;  oy = 1;  break;
    case OLD_ICON_LOADSAVE:   data = OLD_icon_loadsave;   ox = 1;  oy = 1;  break;
    case OLD_ICON_LOADSAVE2:  data = OLD_icon_loadsave2;  ox = 1;  oy = 6;  break;

    case ICON_NEW:        data = icon_new;        ox = 9;  oy = 13; break;
    case ICON_HOURGLASS:  data = icon_hourglass;  ox = 6;  oy = 4;  yOffset = 2; break;

    case HELPER_LOAD:      data = helper_load;      ox = 1;  oy = 15; break;
    case HELPER_SEEK:      data = helper_seek;      ox = 10; oy = 14; break;
    case HELPER_SEEKSTART: data = helper_seekstart; ox = 2;  oy = 14; break;
    case HELPER_FOLDER:    data = helper_folder;    ox = 6;  oy = 13; break;
    case HELPER_SAVE:      data = helper_save;      ox = 5;  oy = 15; break;
    case HELPER_EXIT:      data = helper_exit;      ox = 1;  oy = 15; break;
    case HELPER_SELECT:    data = helper_select;    ox = 13; oy = 15; break;
    case HELPER_VOL:       data = helper_vol;       ox = 9;  oy = 13; break;
    case HELPER_BRIGHT:    data = helper_bright;    ox = 5;  oy = 13; break;
    case HELPER_BPM:       data = helper_bpm;       ox = 13; oy = 13; break;
    case HELPER_MINUS:     data = helper_minus;     ox = 9;  oy = 14; break;

    case OLD_ICON_BPM:       data = OLD_icon_bpm;       ox = 1; oy = 1; break;
    case OLD_ICON_VOL:       data = OLD_icon_vol;       ox = 2; oy = 3; break;
    case ICON_SETTINGS:  data = icon_settings;  ox = 1; oy = 2; break;
    case OLD_ICON_REC:       data = OLD_icon_rec;       ox = 2; oy = 4; break;
    case OLD_ICON_REC2:      data = OLD_icon_rec2;      ox = 1; oy = 3; break;

    // New appended icons (default placement: top-left at (1,1))
    // Menu placement: start at x=2, y=15 down to y=9  => (ox=2, oy=1) in icon coordinates.
    case ICON_PACK:         data = icon_pack;         ox = 2; oy = 1; break;
    case ICON_CLOCK:        data = icon_clock;        ox = 2; oy = 1; break;
    case ICON_PATTERN:      data = icon_pattern;      ox = 2; oy = 1; break;
    case ICON_FOLDER_BIG:   data = icon_folder_big;   ox = 2; oy = 1; break;
    case ICON_FILE_BIG:     data = icon_file_big;     ox = 2; oy = 1; break;
    case ICON_SYNC:         data = icon_sync;         ox = 1; oy = 1; break;
    case ICON_VOLUME_BIG:   data = icon_volume_big;   ox = 2; oy = 1; break;
    case ICON_SETTINGS_BIG: data = icon_settings_big; ox = 2; oy = 1; break;
    case ICON_VIEW:         data = icon_view;         ox = 2; oy = 1; break;
    case ICON_SAMPLE_BIG:   data = icon_sample_big;   ox = 2; oy = 1; break;
    case ICON_ENGINE:       data = icon_engine;       ox = 2; oy = 1; break;
    case ICON_MIDISYNC:     data = icon_midisync;     ox = 2; oy = 1; break;
    case ICON_SONG:         data = icon_song;         ox = 2; oy = 1; break;
    case ICON_RECORD:       data = icon_record;       ox = 2; oy = 1; break;
    default: break;
  }

  if (data != nullptr) {
    drawIcon7x12_P(data, ox, oy, colors, yOffset);
  }
}

void processPeaks() {
  static float interpolatedValues[32];  // Cache interpolated values (max possible width)
  static float lastSeek = -1;
  static float lastSeekEnd = -1;
  static int lastPeakIndex = -1;
  static bool hasCalculated = false;  // Track if we've calculated for current peak data
  static CRGB cachedColors[32][6];  // Cache colors for y=5-10 (6 rows) for each x position
  static bool colorsCached = false;
  static float lastCachedValues[32];  // Track last interpolated values to detect changes
  
  // Recalculate if:
  // 1. Parameters changed
  // 2. We have peaks but haven't calculated yet (initial display or new sample)
  bool needsRecalc = (GLOB.seek != lastSeek) || 
                     (GLOB.seekEnd != lastSeekEnd) || 
                     (peakIndex != lastPeakIndex) ||
                     (peakIndex > 0 && !hasCalculated);
  
  if (needsRecalc) {
    lastSeek = GLOB.seek;
    lastSeekEnd = GLOB.seekEnd;
    lastPeakIndex = peakIndex;
  }
  
  // Reset calculation flag when no peaks (new sample loading)
  if (peakIndex == 0) {
    hasCalculated = false;
    colorsCached = false;
  }

  if (peakIndex > 0 && needsRecalc) {
    hasCalculated = true;  // Mark that we've calculated for current peaks
    // For each display column, map directly to peak array considering seek range
    for (int i = 0; i < maxX; i++) {
      // Map i (0 to maxX-1) to normalized position within seek range
      // This ensures x=1 gets the first peak in the visible range
      float normalizedPos = (float)i / (float)(maxX - 1);  // 0.0 to 1.0
      
      // Map normalized position to seek range
      float seekPosition = GLOB.seek + normalizedPos * (GLOB.seekEnd - GLOB.seek);
      seekPosition = constrain(seekPosition, 0.0f, 100.0f);
      
      // Map seek position (0-100%) to peak array index (0 to peakIndex-1)
      float peakPos = (seekPosition / 100.0f) * (peakIndex - 1);
      peakPos = constrain(peakPos, 0.0f, (float)(peakIndex - 1));
      
      int lowerIndex = floor(peakPos);
      int upperIndex = min(lowerIndex + 1, peakIndex - 1);
      
      // Interpolate between peaks
      if (peakIndex > 1 && lowerIndex != upperIndex) {
        float fraction = peakPos - lowerIndex;
        interpolatedValues[i] = peakValues[lowerIndex] * (1.0f - fraction) + peakValues[upperIndex] * fraction;
      } else {
        interpolatedValues[i] = peakValues[lowerIndex];
      }
    }
    colorsCached = false;  // Invalidate color cache when interpolation changes
  } else if (needsRecalc) {
    // No peaks, default to zero
    for (int i = 0; i < maxX; i++) {
      interpolatedValues[i] = 0;
    }
    colorsCached = false;  // Invalidate color cache
  }

  // === NORMALIZATION: Calculate once and cache ===
  static float cachedGainFactor = 1.0f;
  
  if (needsRecalc) {
    // Find max peak value in the visible (cut) window
    float maxPeak = 0.0f;
    for (int i = 0; i < maxX; i++) {
      if (interpolatedValues[i] > maxPeak) {
        maxPeak = interpolatedValues[i];
      }
    }
    
    // Normalize quiet cuts too — old 5%/10x left soft material invisible.
    if (maxPeak > 0.001f) {
      cachedGainFactor = 1.0f / maxPeak;
      cachedGainFactor = constrain(cachedGainFactor, 1.0f, 32.0f);
    } else {
      cachedGainFactor = 1.0f;
    }
  }
  
  float gainFactor = cachedGainFactor;

  // Draw baseline at y=3 across full width
  for (int x = 1; x <= maxX; x++) {
    light(x, 3, CRGB(0, 0, 50));  // Dim blue baseline
  }

  // Highlight seek region on baseline
  int seekStartX = mapf(GLOB.seek, 0, 100, 1, maxX);
  int seekEndX = mapf(GLOB.seekEnd, 0, 100, 1, maxX);
  seekStartX = constrain(seekStartX, 1, maxX);
  seekEndX = constrain(seekEndX, 1, maxX);

  if (seekEndX <= seekStartX) {
    seekEndX = min(maxX, seekStartX + 1);
  }

  for (int x = 1; x <= seekStartX; x++) {
    light(x, 3, CRGB(0, 80, 0));  // Green for start portion
  }

  for (int x = seekEndX; x <= maxX; x++) {
    light(x, 3, CRGB(80, 0, 0));  // Red for end portion
  }

  // Check if we need to recalculate colors (only when interpolated values change)
  bool needColorRecalc = !colorsCached;
  if (!needColorRecalc) {
    for (int i = 0; i < maxX; i++) {
      // Use small epsilon for float comparison
      if (fabs(interpolatedValues[i] - lastCachedValues[i]) > 0.001f) {
        needColorRecalc = true;
        break;
      }
    }
  }

  // No file peaks yet: trim bar only (don't paint a fake floor at y=5).
  if (peakIndex <= 0) {
    return;
  }

  // Light up LEDs with normalized values - limit drawing to y=5..10
  for (int i = 0; i < maxX; i++) {
    int x = i + 1;  // Ensure x values go from 1 to maxX
    
    // Apply normalization gain
    float normalizedValue = interpolatedValues[i] * gainFactor;
    normalizedValue = constrain(normalizedValue, 0.0f, 1.0f);
    
    // Map to y range 5-10
    int yPeak = mapf(normalizedValue * 100, 0, 100, 5, 10);
    yPeak = constrain(yPeak, 5, 10);

    // Clear rows above the waveform area (except baseline at y=3)
    for (int y = 2; y < 5; y++) {
      if (y == 3) continue;
      light(x, y, CRGB::Black);
    }

    // Recalculate colors only when needed
    if (needColorRecalc) {
      for (int y = 5; y <= 10; y++) {
        // Spectral color gradient (rainbow): Red → Orange → Yellow → Green → Cyan → Blue
        // Map y from 5-10 to hue 0-170 (red to cyan-blue range)
        float normalizedY = mapf(y, 5, 10, 0.0f, 1.0f);
        int hue = mapf(normalizedY, 0.0f, 1.0f, 0, 170);  // HSV hue: 0=red, 60=yellow, 120=green, 170=cyan
        
        // Convert HSV to RGB (hue, saturation=255, value=255)
        // Simplified HSV to RGB conversion
        int sector = hue / 60;
        int remainder = hue % 60;
        int p = 0;
        int q = (255 * (60 - remainder)) / 60;
        int t = (255 * remainder) / 60;
        
        CRGB color;
        switch(sector) {
          case 0: color = CRGB(255, t, p); break;      // Red → Yellow
          case 1: color = CRGB(q, 255, p); break;      // Yellow → Green
          case 2: color = CRGB(p, 255, t); break;      // Green → Cyan
          default: color = CRGB(p, q, 255); break;     // Cyan → Blue
        }
        
        // Reduce brightness to 40% for display
        color.r = (color.r * 40) / 100;
        color.g = (color.g * 40) / 100;
        color.b = (color.b * 40) / 100;
        
        cachedColors[i][y - 5] = color;  // Cache color for this x,y position
      }
    }

    // Use cached colors for drawing
    for (int y = 5; y <= yPeak; y++) {
      light(x, y, cachedColors[i][y - 5]);
    }
  }
  
  // Update cache state
  if (needColorRecalc) {
    for (int i = 0; i < maxX; i++) {
      lastCachedValues[i] = interpolatedValues[i];
    }
    colorsCached = true;
  }
}

void drawLoadingBar(int minval, int maxval, int currentval, CRGB color, CRGB fontColor, bool intro) {
  int ypos = 4;
  int height = 2;
  int barwidth = mapf(currentval, minval, maxval, 1, maxX);
  FastLEDclear();
  
  for (int x = 1; x <= maxX; x++) {
    light(x, ypos - 1, fontColor);
  }
  //draw the border-ends
  light(1, ypos, fontColor);
  light(maxX, ypos, fontColor);

  for (int x = 2; x <= maxX - 1; x++) {
    for (int y = 0; y <= (height - 1); y++) {
      if (x <= barwidth + 1) {
        light(x, ypos + y, color);
      } else {
        light(x, ypos + y, CRGB(0, 0, 0));
      }
    }
  }
  if (!intro) {
    
    drawNumber(currentval, fontColor, 11);
  } else {
    if (barwidth<4) drawText("LOAD", 2, 11, UI_BG_DARK);
    if (barwidth>=4 && barwidth<=8) drawText("KIT", 2, 11, UI_BG_DARK);
    char buf[6];
    snprintf(buf, sizeof(buf), "no.%d", SMP.pack );
    if (barwidth>8) drawText(buf, 2, 11, UI_BG_DARK);
    FastLEDshow();
  }
}

// Draw small arrow for MIDI INT/EXT indicator
// direction: true = right arrow (INT/send), false = left arrow (EXT/receive)
// x, y: position to draw the arrow (tip position)
// blink: if true, dim the arrow (for clock-synced blinking in EXT mode)
FLASHMEM void drawMidiArrow(bool direction, int x, int y, bool blink = false) {
  CRGB color = direction ? CRGB(0, 255, 0) : CRGB(255, 0, 0); // Green for MASTER, Red for SLV:CLCK
  if (!direction) {
    extern bool getAnalogExtClock();
    if (getAnalogExtClock()) color = CRGB(255, 255, 0);  // Yellow: SLV:PPQN
  }
  
  // Dim the color if blinking (reduce brightness to 30% for visible blink effect)
  if (blink) {
    color.r = (color.r * 30) / 100;
    color.g = (color.g * 30) / 100;
    color.b = (color.b * 30) / 100;
  }
  
  // Ensure coordinates are within bounds
  if (x < 1 || x > (int)maxX || y < 1 || y > maxY) return;
  
  if (direction) {
    // Right arrow (>): 3 pixels forming a right-pointing arrow
    // Tip at (x+1, y), with tail points at (x, y-1) and (x, y+1)
    if (x + 1 <= (int)maxX) light(x + 1, y, color);      // Tip (rightmost point)
    if (y - 1 >= 1) light(x, y - 1, color);               // Top tail
    if (y + 1 <= maxY) light(x, y + 1, color);            // Bottom tail
  } else {
    // Left arrow (<): 3 pixels forming a left-pointing arrow
    // Tip at (x-1, y), with tail points at (x, y-1) and (x, y+1)
    if (x - 1 >= 1) light(x - 1, y, color);               // Tip (leftmost point)
    if (y - 1 >= 1) light(x, y - 1, color);               // Top tail
    if (y + 1 <= maxY) light(x, y + 1, color);            // Bottom tail
  }
}

// Tight decimal spacing fits 300.0 on a single 16-column row.
FLASHMEM void drawBPMWithReservedSpace(float bpm, CRGB color, int topY) {
  const unsigned int value = (unsigned int)lroundf(bpm * 10.0f);
  char whole[8];
  snprintf(whole, sizeof(whole), "%u", value / 10u);
  int width = 0;
  for (const char *c = whole; *c; ++c) width += alphabet[*c - 32][0] + 1;
  const int startX = max(1, ((int)maxX - (width + 4)) / 2 + 1);
  drawText(whole, startX, topY, color);
  light(startX + width, topY, CRGB(255, 255, 255));
  drawChar('0' + value % 10u, startX + width + 1 + (ledModules > 1 ? 1 : 0), topY, getIndicatorColor('V'));
}

FLASHMEM void drawBPMScreen() {

  FastLEDclear();

  // Indicators for BPM screen (matrix only — rings cached below):
  // - Encoder 1: violet (tenths)
  // - Encoder 2: unused (brightness moved to menu > SETT > LEDS)
  // - Encoder 3: green (MASTER), red (SLV:CLCK), yellow (SLV:PPQN)
  // - Encoder 4: turquoise (whole BPM)
  drawIndicator('L', 'V', 1, false, false);
  drawIndicator('L', 'N', 4, false, false);

  extern Mode *currentMode;
  extern Mode bpmMode;
  extern int clockMode;
  extern bool getAnalogExtClock();
  int modePos = 0;  // 0=MASTER, 1=SLV:CLCK, 2=SLV:PPQN
  if (currentMode == &bpmMode) {
    modePos = constrain((int)currentMode->pos[2], 0, 2);
  } else {
    modePos = (clockMode == 1) ? 0 : (getAnalogExtClock() ? 2 : 1);
  }
  const bool isInt = (modePos == 0);
  const bool analogExt = (modePos == 2);

  // Draw BPM number on lower half (rows 4..8)
  extern bool getBPMStable();
  if (isInt) {
    drawBPMWithReservedSpace(SMP.bpm, UI_CYAN, 4);
  } else if (analogExt) {
    drawBPMWithReservedSpace(SMP.bpm, CRGB(255, 255, 0), 4);
  } else {
    bool isStable = getBPMStable();
    CRGB extColor = isStable ? CRGB(0, 255, 0) : CRGB(255, 0, 0);
    extern float getExtDisplayBPM();
    drawBPMWithReservedSpace(getExtDisplayBPM(), extColor, 4);
  }

  // Top row (rows 11..15): mode label + >/< arrow on the right
  const char *modeLabel = isInt ? "MASTER:MIDI" : (analogExt ? "SLAVE:PPQN" : "SLAVE:MIDI");
  const CRGB modeColor = isInt ? CRGB(0, 255, 0) : (analogExt ? CRGB(255, 255, 0) : CRGB(255, 0, 0));
  {
    const int clipMinX = 1;
    const int clipMaxX = max(1, (int)maxX - 4);
    const int viewWidth = clipMaxX - clipMinX + 1;

    int textWidth = 0;
    for (const char *p = modeLabel; *p; ++p) {
      if (*p >= 32 && *p <= 126) textWidth += alphabet[*p - 32][0] + 1;
    }
    if (textWidth > 0) textWidth -= 1;

    static int lastLabelMode = -1;
    static int scrollOffset = 0;
    static int scrollDir = 1;
    static unsigned long nextScrollMs = 0;
    const unsigned long now = millis();
    if (modePos != lastLabelMode) {
      lastLabelMode = modePos;
      scrollOffset = 0;
      scrollDir = 1;
      nextScrollMs = now + 450;
    }

    int startX = clipMinX;
    if (textWidth > viewWidth) {
      const int offsetMax = textWidth - viewWidth;
      if (scrollOffset > offsetMax) scrollOffset = offsetMax;
      if (now >= nextScrollMs) {
        if (scrollDir > 0) {
          if (++scrollOffset >= offsetMax) {
            scrollOffset = offsetMax;
            scrollDir = -1;
            nextScrollMs = now + 500;
          } else {
            nextScrollMs = now + 55;
          }
        } else {
          if (--scrollOffset <= 0) {
            scrollOffset = 0;
            scrollDir = 1;
            nextScrollMs = now + 500;
          } else {
            nextScrollMs = now + 55;
          }
        }
      }
      startX = clipMinX - scrollOffset;
    } else {
      scrollOffset = 0;
      scrollDir = 1;
    }

    int xOff = startX;
    for (const char *p = modeLabel; *p; ++p) {
      const char c = *p;
      if (c < 32 || c > 126) continue;
      const uint8_t idx = (uint8_t)(c - 32);
      const uint8_t w = alphabet[idx][0];
      for (int col = 0; col < w; ++col) {
        const int px = xOff + col;
        if (px < clipMinX || px > clipMaxX) continue;
        const uint8_t columnData = alphabet[idx][col + 1];
        for (int row = 0; row < 5; ++row) {
          if (columnData & (1 << (4 - row))) {
            light(px, 11 + row, modeColor);
          }
        }
      }
      xOff += w + 1;
    }
  }

  bool shouldBlink = false;
  if (!isInt) {
    if (analogExt) {
      extern bool analogClockPulseFresh();
      shouldBlink = !analogClockPulseFresh();
    } else {
      extern uint16_t getMidiClockTicks();
      uint16_t clockTicks = getMidiClockTicks();
      shouldBlink = ((clockTicks % 12) < 6);
    }
  }
  drawMidiArrow(isInt, maxX - 1, 13, shouldBlink);

  // Add indicator to encoder[2]: L size, color matching mode (G/R/Y), encoder 3
  if (currentMode == &bpmMode) {
    char arrowColor = isInt ? 'G' : (analogExt ? 'Y' : 'R');
    drawIndicator('L', arrowColor, 3, false, false);

    static uint32_t lastBpmRGB[4] = { 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu };
    auto setBpmRGB = [&](int enc, uint32_t rgb) {
      if (enc < 0 || enc > 3) return;
      if (lastBpmRGB[enc] == rgb) return;
      lastBpmRGB[enc] = rgb;
      Encoder[enc].writeRGBCode(rgb);
    };
    CRGB n = getIndicatorColor('N');
    CRGB arrow = getIndicatorColor(arrowColor);
    CRGB nM = normalizeToMaxBrightness(n);
    CRGB vM = normalizeToMaxBrightness(getIndicatorColor('V'));
    CRGB aM = normalizeToMaxBrightness(arrow);
    setBpmRGB(0, (uint32_t)vM.r << 16 | (uint32_t)vM.g << 8 | vM.b);
    setBpmRGB(1, 0x000000);
    setBpmRGB(2, (uint32_t)aM.r << 16 | (uint32_t)aM.g << 8 | aM.b);
    setBpmRGB(3, (uint32_t)nM.r << 16 | (uint32_t)nM.g << 8 | nM.b);
  }
}

void drawKnobColorDefault(){
  for (int i = 0; i < NUM_ENCODERS; i++) {
      Encoder[i].writeRGBCode(currentMode->knobcolor[i]);
  }
}

/************************************************
      SONG MODE
  *************************************************/
FLASHMEM void showSongMode() {
  extern Mode songMode;
  extern bool songModeActive;
  
  // Get current position and selected pattern from encoders
  int songPosition = songMode.pos[3];  // Encoder 3: position 1-64
  int selectedPattern = songMode.pos[1];  // Encoder 1: pattern 1-16
  
  // Clear screen
  for (int x = 1; x <= maxX; x++) {
    for (int y = 1; y <= maxY; y++) {
      light(x, y, CRGB(0, 0, 0));
    }
  }
  
  // Show marquee on bottom row (y=1) if song mode is active
  extern float marqueePos;
  if (songModeActive) {
    light(round(marqueePos), 1, CRGB(0, 80, 0));  // Darker green moving marquee on bottom row
  }
  
  // Show indicators for song mode (matrix only; rings cached — showSongMode runs every loop)
  drawIndicator('L', 'M', 2, false, false);  // Encoder 1: Large Magenta (pattern select)
  drawIndicator('L', 'N', 4, false, false);  // Encoder 4: Large Cyan (match SONGMODE cyan)
  {
    static uint32_t lastSongRGB[4] = { 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu };
    auto setSongRGB = [&](int enc, uint32_t rgb) {
      if (enc < 0 || enc > 3) return;
      if (lastSongRGB[enc] == rgb) return;
      lastSongRGB[enc] = rgb;
      Encoder[enc].writeRGBCode(rgb);
    };
    CRGB m = normalizeToMaxBrightness(getIndicatorColor('M'));
    CRGB n = normalizeToMaxBrightness(getIndicatorColor('N'));
    setSongRGB(1, (uint32_t)m.r << 16 | (uint32_t)m.g << 8 | m.b);
    setSongRGB(3, (uint32_t)n.r << 16 | (uint32_t)n.g << 8 | n.b);
  }
  
  // Show selected pattern number in rainbow color (left side)
  char patText[8];
  snprintf(patText, sizeof(patText), "%02d", selectedPattern);
  int hue1 = (selectedPattern * 16) % 255;
  drawText(patText, 1, 11, CHSV(hue1, 255, 255));
  
  // Show current position number (right side)
  char posText[8];
  snprintf(posText, sizeof(posText), "%02d", songPosition);
  drawText(posText, 10, 11, CRGB(0, 255, 255));
  
  // Show stored pattern at this position (if any)
  extern Device SMP;
  int storedPattern = SMP.songArrangement[songPosition - 1];
  if (storedPattern > 0) {
    char storedText[8];
    snprintf(storedText, sizeof(storedText), ">%02d", storedPattern);
    int hue2 = (storedPattern * 16) % 255;
    drawText(storedText, 1, 5, CHSV(hue2, 255, 255));
  }
  
  // Draw song arrangement overview in bottom rows
  // Show maxX positions at a time across the full display width
  extern unsigned int maxX;
  int startPos = ((songPosition - 1) / maxX) * maxX;  // Start of current block
  
  extern Device SMP;
  for (int i = 0; i < maxX && (startPos + i) < 64; i++) {
    int pos = startPos + i;
    int pattern = SMP.songArrangement[pos];
    
    int x = (i % maxX) + 1;
    int y = 3 - (i / maxX);  // Row 3 down to 1 (changed from 4 to make room for playback indicator)
    
    CRGB color;
    if (pos == (songPosition - 1)) {
      // Current position: bright yellow
      color = CRGB(200, 200, 0);
    } else if (pattern > 0) {
      // Has pattern assigned: dim color based on pattern number
      int hue = (pattern * 16) % 255;
      color = CHSV(hue, 255, 80);
    } else {
      // Empty: very dark
      color = CRGB(5, 5, 5);
    }
    
    light(x, y, color);
  }
  
  // Draw song mode active indicator on y=1 (darker green bezier/marquee)
  extern float marqueePos;
  if (songModeActive) {
    light(round(marqueePos), 1, CRGB(0, 80, 0));  // Darker green moving marquee to show song mode is active
  }
  
  // Draw playback position indicator on y=2 (white dot) if song mode is active during playback
  extern int currentSongPosition;
  extern bool isNowPlaying;
  if (songModeActive && isNowPlaying && currentSongPosition >= 0) {
    // Check if current playback position is in the visible range
    if (currentSongPosition >= startPos && currentSongPosition < startPos + maxX) {
      int indicatorX = (currentSongPosition - startPos) + 1;
      light(indicatorX, 2, CRGB(255, 255, 255));  // White dot
    }
  }
}
