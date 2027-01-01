extern const unsigned int maxlen;
extern void triggerGridNote(unsigned int globalX, unsigned int y, bool allowMuted = false);
extern CRGB col[];
extern unsigned int beatForUI;
extern uint8_t lineOutLevelSetting;
extern bool SMP_FLOW_MODE;
extern unsigned int cursorNoteStep();
extern unsigned subpatternCursorPage();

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
FLASHMEM void drawIndicator(char size, char colorCode, int encoderNum, bool highlight, bool setEncoderLed, uint8_t brightness) {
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

FLASHMEM void drawFilterCheck(int mappedValue, FilterType fx, CRGB color) {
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


FLASHMEM static bool drawNoSD() {
  static bool retry = false;
  static uint32_t failedAt;
  if (drawNoSD_hasRun) return true;
  if (retry && uint32_t(millis() - failedAt) < 1000u) return false;
  if (playSdWav1.isPlaying()) stopSdPreviewForSdAccess();
  cancelPlaybackAutosave();
  if (!SD.begin(INT_SD)) {
    retry = true;
    failedAt = millis();
    FastLEDclear();
    drawText("SD?", 3, 8, UI_RED);
    lastUpdate = millis() - RefreshTime - 1;
    FastLEDshow();
    noteUserActivity();
    return false;
  }
  if (retry) {
    FastLEDclear();
    sampleBrowserInvalidate();
    retry = false;
  }
  migrateSdLibraryFolders();
  drawNoSD_hasRun = true;
  return true;
}

// COLOR keeps the base wash dark unless the cursor rests on that voice row.
bool cursorBaseWashAllowed(unsigned int y) {
  extern bool cursorColorFollow;
  if (!cursorColorFollow) return true;
  if (GLOB.singleMode && !appViewingPerformance()) {
    return GLOB.y >= 1 && GLOB.y <= 15;
  }
  return y == GLOB.y && isPaintableDrawRow(GLOB.y);
}

// Voice whose notes stay bright in COLOR. 0 means the cursor is not on a voice.
int cursorColorFocusChannel() {
  extern bool cursorColorFollow;
  if (!cursorColorFollow) return -1;
  if (GLOB.singleMode && !appViewingPerformance()) return (int)GLOB.currentChannel;
  if (!isPaintableDrawRow(GLOB.y)) return 0;
  return (int)(GLOB.y - 1);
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
  
  if (!GLOB.singleMode || appViewingPerformance()) {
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
      const bool useColor = drawBaseColorMode && !imageMode && cursorBaseWashAllowed(y);
      extern bool cursorColorFollow;
      // COLOR keeps the selected voice row lit even when that voice is muted.
      const bool mutedCursorRow = cursorColorFollow && useColor && rowMuted;
      const CRGB rowColor = cachedColors[colors];
      for (unsigned int x = 1; x < maxX + 1; x++) {
        if (rowMuted && !mutedCursorRow) {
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
      if (imageMode || !cursorBaseWashAllowed(y)) {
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
static bool storageVisualShowKitSave=false;
static bool storageVisualResult=false,storageVisualSuccess=false,storageVisualWhite=false;
static bool storageVisualHadProgress=false;
static bool storageVisualFailed=false;
static unsigned storageVisualPercent=0,storageVisualPart=0,storageVisualParts=1;
static uint32_t storageVisualResultAt=0,storageVisualLastPresent=0;

bool storageTransferIs(bool kit,bool saving){return storageVisualActive&&storageVisualKit==kit&&storageVisualSaving==saving;}
bool storageResultVisible(){return storageVisualResult&&millis()-storageVisualResultAt<toern_storage_visual::resultDuration+(storageVisualHadProgress?100u:0u);}
bool storageProgressVisible(){return storageVisualActive&&(!storageVisualKit||!storageVisualSaving||storageVisualShowKitSave||currentMode==&set_SamplePack);}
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
  storageVisualFailed=false;storageVisualShowKitSave=false;
  storageVisualPercent=0;storageVisualPart=0;storageVisualParts=1;storageVisualLastPresent=0;
  noteUserActivity();FastLEDshow();
}
void storageTransferShowKitSave(){
  if(storageTransferIs(true,true))storageVisualShowKitSave=true;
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
  if (returnToDraw) switchMode(&draw);
  feedbackIsNew = false;
  feedbackStarted = millis();
  feedbackDuration = 1000;
}

// Render into the existing saved-frame overlay. Never drive the main loop here.
FLASHMEM static void drawTransientFeedback() {
  if (feedbackIsNew) {
    FastLEDclear();
    drawText("NEW", 6, 8, CRGB(0, 255, 255));
    return;
  }
  const int cx = (int)((maxX + 1) / 2), cy = (int)((maxY + 1) / 2);
  const uint32_t elapsed = millis() - feedbackStarted;
  const int reveal = min(7, (int)(elapsed / 50) + 1);
  const uint8_t brightness = elapsed > 780
    ? (uint8_t)map((long)elapsed, 780, 1000L, 220, 20) : 220;
  FastLEDclear();
  for (int y = 3; y >= -3; --y) for (int x = -3; x <= 3; ++x) {
    if (y < 4 - reveal) continue;
    const bool outline = (abs(x) == 3 && abs(y) <= 2) || (abs(y) == 3 && abs(x) <= 2);
    const bool eyes = y == 1 && abs(x) == 1;
    const bool mouth = y == -1 && abs(x) <= 1;
    if (outline || eyes || mouth) light(cx + x, cy + y, CRGB(0, 0, brightness));
  }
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

static uint32_t gridEncoderRgb[NUM_ENCODERS];
static bool gridEncoderRgbValid = false;

void invalidateGridEncoderFeedback() {
  gridEncoderRgbValid = false;
}

FLASHMEM static void writeGridEncoderFeedback(const uint32_t colors[NUM_ENCODERS]) {
  if (!encoderI2cWritesAllowed() || !toernI2cReady()) return;
  const uint32_t errors = toernI2cErrors();
  const uint32_t skipped = toernI2cSkipped();
  for (int i = 0; i < NUM_ENCODERS; ++i) {
    if (!gridEncoderRgbValid || gridEncoderRgb[i] != colors[i]) {
      Encoder[i].writeRGBCode(colors[i]);
      gridEncoderRgb[i] = colors[i];
    }
  }
  gridEncoderRgbValid = errors == toernI2cErrors() && skipped == toernI2cSkipped();
}

FLASHMEM void drawFullMuteIndicators() {
  const auto &buttons = toern_grid::stockButtons;
  const int toggle = toern_grid::feedbackButtons(toern_grid::activeConfig(),
                                                  currentMode == &singleMode, GLOB.y, true).fnFullMute;
  uint32_t colors[NUM_ENCODERS]{};
  const auto hint = [&](int encoder, char color, const char *label) {
    drawIndicator('L', color, encoder + 1, false, false);
    drawFullMuteVerticalLabel(label, encoder + 1, color);
    colors[encoder] = CRGBToUint32(getIndicatorColor(color));
  };
  hint(buttons.fullMuteCh12, 'Y', "12");
  hint(buttons.fullMuteCustom, 'G', "U");
  hint(buttons.fullMuteUnmuteAll, 'N', "F");
  extern int drawMode;
  if (drawMode == 1) {
    drawIndicator('L', 'W', 1, false, false);
    colors[0] = CRGBToUint32(getIndicatorColor('W'));
  } else if (toggle >= 0 && (fnHeld || colors[toggle] == 0)) hint(toggle, 'W', "FN");
  writeGridEncoderFeedback(colors);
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

FLASHMEM static void drawGridControlFeedback(const toern_grid::TurnBindings &turns,
                                             const toern_grid::ButtonBindings &buttons) {
  if (fullMuteIsActive() || muteModeActive) return;
  const auto voiceColor = CRGBToUint32(col[GLOB.currentChannel]);

  uint32_t colors[NUM_ENCODERS]{};
  const auto ring = [&](int encoder, uint32_t color) {
    if (encoder >= 0 && encoder < NUM_ENCODERS) colors[encoder] = color;
  };
  const bool transportLit = externalOneBlinkActive || isNowPlaying;
  const auto turnRing = [&](int encoder, uint32_t color, bool meterVisible) {
    if (encoder != buttons.transport || !transportLit || meterVisible) ring(encoder, color);
  };
  const auto hint = [&](int encoder, char color) {
    if (encoder < 0 || encoder >= NUM_ENCODERS) return;
    drawIndicator('M', color, encoder + 1, false, false);
    ring(encoder, CRGBToUint32(getIndicatorColor(color)));
  };

  if (GLOB.activeCopy) {
    for (unsigned int x = 1; x <= maxX; ++x) light(x, 16, CRGB::Black);
    hint(buttons.cancelCopy, 'X');
    if (canEditPageClipboard()) {
      hint(buttons.copyOrPaste, 'G');
      hint(buttons.pastePage, 'G');
      hint(buttons.copyPage, 'Y');
    }
  } else {
    ring(0, drawMode == 0 ? voiceColor : 0);
    ring(3, voiceColor);
    ring(turns.page, currentMode->knobcolor[1]);

    if (externalOneBlinkActive) {
      ring(buttons.transport, 0xFFFFFF);
    } else if (isNowPlaying) {
      const auto step = (beatForUI - 1) % maxX + 1;
      ring(buttons.transport, step % 4 == 1 ? 0xFF0000 : 0x550000);
    }

    if (GLOB.y == 16) {
      for (auto &color : colors) color = 0;
      hint(buttons.clearPage, 'R');
    } else if (currentMode == &draw && GLOB.y == 1) {
      if (inputMonitoringState != 0) {
        const bool meterVisible = inputGainOverlayActive && millis() <= inputGainOverlayUntil;
        turnRing(turns.inputGain(recMode == 1), recMode == 1 ? 0x370000 : 0x000037, meterVisible);
      }
    } else if (turns.volume >= 0 && isVolumeVoiceChannel(GLOB.currentChannel)) {
      const int level = appPerformanceActive() ? (int)appPerformanceVolume(GLOB.currentChannel)
                                               : editVoiceVolume(GLOB.currentChannel);
      const bool meterVisible = ctrlVolumeOverlayActive && millis() <= ctrlVolumeOverlayUntil;
      turnRing(turns.volume, toern_grid::volumeColor(level), meterVisible);
    }

    if (!isRecording) hint(buttons.noteShift, 'W');
    if (canEditPageClipboard()) {
      hint(buttons.copyOrPaste, 'Y');
      hint(buttons.copyPage, 'Y');
      if (canEditGridNote()) {
        hint(buttons.setNote, 'C');
        hint(buttons.deleteNote, 'R');
        if (isNowPlaying && !imageMode) hint(buttons.recordLiveNote, 'Y');
      }
    }
  }
  hint(buttons.fnGenerate, 'M');
  if (buttons.fnUndo != buttons.fnGenerate) hint(buttons.fnUndo, 'M');
  if (!childLockEnabled) hint(buttons.fnFullMute, 'W');
  if (fnHeld && !GLOB.activeCopy) {
    if (canTurnSampleDirection()) hint(gridFnDirectionEncoder(turns), 'C');
    ring(gridFnFastFilterEncoder(turns), currentMode->knobcolor[2]);
  }
  writeGridEncoderFeedback(colors);
}

FLASHMEM void drawStatus() {
  if (currentMode == &draw || currentMode == &singleMode) {
    const auto &config = toern_grid::activeConfig();
    drawGridControlFeedback(gridTurnsForMode(), toern_grid::feedbackButtons(config, currentMode == &singleMode, GLOB.y, fnHeld));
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
    
    if (!gridEncoderRgbValid) {
      Encoder[0].writeRGBCode(CRGBToUint32(applyHighlight(getIndicatorColor('G'), true)));
      Encoder[1].writeRGBCode(0);
      Encoder[2].writeRGBCode(0);
      Encoder[3].writeRGBCode(CRGBToUint32(applyHighlight(getIndicatorColor('X'), true)));
      gridEncoderRgbValid = true;
    }
  }
  
  // Update marquee animation for noteShift mode OR song mode
  extern bool songModeActive;
  extern int ledModules;
  if (currentMode == &noteShift || songModeActive) {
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

#if TOERN_APP_MIDIMAP
static uint8_t mixerFaderLevels[8];
static uint32_t mixerFaderTimes[8];
static uint8_t mixerFaderShown;

void appMixerShowFader(unsigned ch, uint8_t level) {
  const unsigned strip = ch - 1;
  mixerFaderLevels[strip] = level;
  mixerFaderTimes[strip] = millis();
  mixerFaderShown |= 1u << strip;
}

bool mixerFaderOverlayVisible() {
  const uint32_t now = millis();
  for (unsigned strip = 0; strip < 8; ++strip)
    if (uint32_t(now - mixerFaderTimes[strip]) >= 600)
      mixerFaderShown &= ~(1u << strip);
  return mixerFaderShown;
}

FLASHMEM void drawMixerFaderOverlay() {
  for (unsigned strip = 0; strip < 8; ++strip) {
    if (!(mixerFaderShown & (1u << strip))) continue;
    const unsigned first = 1 + strip * maxX / 8;
    const unsigned last = (strip + 1) * maxX / 8;
    const unsigned level = mixerFaderLevels[strip];
    for (unsigned x = first; x <= last; ++x)
      for (unsigned y = 1; y <= (level ? level : 1); ++y)
        light(x, y, level ? col[strip + 1] : CRGB(180, 0, 0));
  }
}
#endif

FLASHMEM void drawCtrlVolumeOverlay(int volume, int encoder) {
  int x1, x2, x3;
  getIndicatorXPositions(encoder + 1, x1, x2, x3);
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

FLASHMEM void drawInputGainOverlay(int gain, int maxGain, int encoder) {
  int x1, x2, x3;
  getIndicatorXPositions(encoder + 1, x1, x2, x3);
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


FLASHMEM void drawPages() {
  if(appDrawPerformancePages())return;
  //GLOB.edit = 1;
  CRGB ledColor;
  extern int loopLength;
  const unsigned int numModules = max(1u, maxX / MATRIX_WIDTH);
  const unsigned int effectiveMaxPages = maxPages / numModules;  // 1 module:16 pages, 2 modules:8 pages
  extern bool voiceMode;
  extern bool songModeActive;
  const bool voiceDots = !appPerformanceActive() && voiceMode && !songModeActive;
  const unsigned int effectiveLoopLength = (!appPerformanceActive() && !voiceDots && loopLength > 0) ? min((unsigned int)loopLength, effectiveMaxPages) : 0;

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
static bool easyStepHasVoice(const NoteBank *bank, unsigned step, int voice) {
  if (voice < 1 || voice > 15 || step < 1) return false;
  if (bank) {
    const int count = (int)noteBankLen(*bank);
    for (int i = noteBankLowerBound(*bank, (uint16_t)step); i < count && bank->notes[i].step == step; ++i) {
      if (bank->notes[i].channel == voice) return true;
    }
    return false;
  }
  for (unsigned int row = 1; row <= maxY; ++row) {
    if ((int)note[step][row].channel == voice) return true;
  }
  return false;
}

FLASHMEM void drawTriggers() {
  const bool performance=appViewingPerformance();
  ToernNoteScope<decltype(note)> displayScope(note,performance?appPerformanceGrid():note);
  const unsigned displayPage=performance?appPerformancePage():subpatternCursorPage();
  // why?
  //GLOB.edit = 1;
  extern bool voiceMode;
  extern bool songModeActive;
  extern unsigned int voiceOwnedStep(unsigned int row, unsigned int col, unsigned int globalPage);
  extern void voiceFillColumn(unsigned int col, unsigned int globalPage, unsigned int srcOut[16]);
  extern unsigned int voicePickStep(const unsigned int src[16], unsigned int row);
  extern unsigned int beatForUI;
  const bool voiceGrid = !appPerformanceActive() && voiceMode && isNowPlaying && !songModeActive && !subpatternPreviewVisible() && !subpatternForeignGrid();
  unsigned int voiceGlobalPage = 1;
  if (voiceGrid && beatForUI > 0 && maxX > 0) voiceGlobalPage = ((beatForUI - 1) / maxX) + 1;
  const bool isSingle = GLOB.singleMode&&!performance;
  const bool isSimpleNotes = (simpleNotesView == 1 && !isSingle&&!performance);
  const int colorFocus = cursorColorFocusChannel();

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
      const bool preview = !voiceGrid && !performance && subpatternPreviewVisible();
      Note viewed = preview ? subpatternViewedNote(ix, iy) : Note{};
      // A pending letter must not fall back to the still-playing source bank.
      if (!preview && !voiceGrid && !performance && subpatternForeignGrid()) continue;
      Note cell = preview ? viewed : (Note)note[globalX][iy];
      int thisNote = cell.channel;
      extern bool cursorColorFollow;
      // SINGLE + COLOR shows only the current voice. Another voice on the cell stays hidden.
      if (isSingle && cursorColorFollow && !voiceGrid) {
        const NoteBank *bank = preview ? subpatternViewedBank() : note.bank;
        const unsigned step = preview ? subpatternViewedStep(ix) : globalX;
        if (bank) {
          Note focused{};
          if (!noteBankVoice(*bank, (uint16_t)step, (uint8_t)iy, (uint8_t)GLOB.currentChannel, focused)) continue;
          cell = focused;
          thisNote = cell.channel;
        } else if (thisNote != (int)GLOB.currentChannel) {
          continue;
        }
      }
      const bool shadowed = preview ? subpatternViewedShadowed(ix, iy) : canPaintOverShadowed(globalX, iy, 0);
      auto drawNoteColor = [&](CRGB color) {
        if (shadowed) {
          color.r = (unsigned int)color.r / 5u;
          color.g = (unsigned int)color.g / 5u;
          color.b = (unsigned int)color.b / 5u;
        }
        light(ix, iy, color);
      };


      // Simple Notes View: draw every stored voice at its home row.
      if (isSimpleNotes && !voiceGrid) {
        if (iy != 1) continue;
        const NoteBank *bank = preview ? subpatternViewedBank() : note.bank;
        const unsigned step = preview ? subpatternViewedStep(ix) : globalX;
        if (bank) {
          for (int i = noteBankLowerBound(*bank, (uint16_t)step); i < bank->count && bank->notes[i].step == step; ++i) {
            const int voice = bank->notes[i].channel;
            const int voiceY = voice + 1;
            if (voice < 1 || voiceY > (int)maxY) continue;
            // Leave the stored row as the base wash. Another voice may sit there,
            // and that cell stays base colour when this home-row voice has no note.
            // COLOR dims every voice except the focused one.
            if (muteCache[voice] || (colorFocus >= 0 && voice != colorFocus)) light(ix, voiceY, col_base[voice]);
            else light(ix, voiceY, col[voice]);
          }
        } else if (thisNote > 0) {
          int voiceY = thisNote + 1;
          if (voiceY >= 1 && voiceY <= (int)maxY) {
            if (muteCache[thisNote] || (colorFocus >= 0 && thisNote != colorFocus)) light(ix, voiceY, col_base[thisNote]);
            else light(ix, voiceY, col[thisNote]);
          }
        }
        continue;
      }
      if (thisNote <= 0) continue;

      const bool muted = muteCache[thisNote];
      if (!isSingle && colorFocus >= 0 && thisNote != colorFocus) {
        // The selected COLOR row stays base colour where another voice's note lies.
        if (!voiceGrid && iy == GLOB.y) continue;
        drawNoteColor(col_base[thisNote]);
      } else if (!muted) {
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

FLASHMEM void drawTimer() {
  const bool performance=appViewingPerformance();
  ToernNoteScope<decltype(note)> displayScope(note,performance?appPerformanceGrid():note);
 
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
  const bool voiceGrid = !appPerformanceActive() && voiceMode && isNowPlaying && !songModeActive && !subpatternPreviewVisible() && !subpatternForeignGrid();
  if (appPerformanceActive()) {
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
      ToernPlayheadHit hits[15];
      uint8_t hitCount=0;
      unsigned int voiceSrc[16];
      bool voiceSrcReady = false;
      const CRGB playheadColor = performance?CRGB(0,20,0):subpatternShowingOtherSlot() ? CRGB(10, 10, 0) : CRGB(10, 0, 0);
      const int colorFocus = cursorColorFocusChannel();
      const bool easyNotes = simpleNotesView == 1 && !GLOB.singleMode && !performance && !voiceGrid;
      if (easyNotes) {
        unsigned int notePage = GLOB.edit > 0 ? GLOB.edit : 1;
        unsigned int srcStep = (notePage - 1) * maxX + timer;
        for (unsigned int y = 1; y < maxY; y++) light(timer, y, playheadColor);
        const NoteBank *bank = note.bank;
        if (bank) {
          const int count = (int)noteBankLen(*bank);
          for (int i = noteBankLowerBound(*bank, (uint16_t)srcStep); i < count && bank->notes[i].step == srcStep; ++i) {
            const int ch = bank->notes[i].channel;
            const int home = ch + 1;
            if (ch < 1 || home >= (int)maxY) continue;
            if (canPaintOverShadowed(srcStep, bank->notes[i].row, 0)) continue;
            if (getMuteState(ch) || (colorFocus >= 0 && ch != colorFocus)) light(timer, (unsigned int)home, col_base[ch]);
            else {
              light(timer, (unsigned int)home, UI_BRIGHT_WHITE);
              if (hitCount < 15) hits[hitCount++] = {(uint8_t)timer, (uint8_t)home, (uint8_t)ch};
            }
          }
        } else {
          for (unsigned int row = 1; row <= maxY; ++row) {
            const int ch = note[srcStep][row].channel;
            const int home = ch + 1;
            if (ch < 1 || home >= (int)maxY) continue;
            if (canPaintOverShadowed(srcStep, row, 0)) continue;
            if (getMuteState(ch) || (colorFocus >= 0 && ch != colorFocus)) light(timer, (unsigned int)home, col_base[ch]);
            else {
              light(timer, (unsigned int)home, UI_BRIGHT_WHITE);
              if (hitCount < 15) hits[hitCount++] = {(uint8_t)timer, (uint8_t)home, (uint8_t)ch};
            }
          }
        }
        toernAppDrawPlayhead(timer, beatForUIPage, hits, hitCount);
      } else {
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
          unsigned int notePage = performance?appPerformancePage():(GLOB.edit > 0 ? GLOB.edit : 1);
          srcStep = (notePage - 1) * maxX + timer;
        }
        int ch = note[srcStep][y].channel;
        extern bool cursorColorFollow;
        // SINGLE + COLOR flashes only the current voice.
        if (GLOB.singleMode && cursorColorFollow && !performance && !voiceGrid) {
          ch = (note.bank && noteBankHasVoice(*note.bank, (uint16_t)srcStep, (uint8_t)y, (uint8_t)GLOB.currentChannel))
              ? (int)GLOB.currentChannel
              : (ch == (int)GLOB.currentChannel ? ch : 0);
        }
        // Keep inaudible hits dim instead of flashing them with the playhead.
        if (ch > 0 && canPaintOverShadowed(srcStep, y, 0)) continue;
        light(timer, y, playheadColor);

        if (ch> 0) {
          if (getMuteState(ch) == false && !(colorFocus >= 0 && ch != colorFocus)) {
            const bool lit = performance || !GLOB.singleMode || (GLOB.currentChannel == ch);
            if (lit) {
              light(timer, y, UI_BRIGHT_WHITE);
              if(hitCount<15)hits[hitCount++]={(uint8_t)timer,(uint8_t)y,(uint8_t)ch};
            }
          } else if (!GLOB.singleMode && !(colorFocus >= 0 && y == GLOB.y && ch != colorFocus)) {
            light(timer, y, CRGB(00, 00, 00));
          }
        }
      }
      toernAppDrawPlayhead(timer,beatForUIPage,hits,hitCount);
      }
    } else {
      toernAppDrawPlayhead(0,0,nullptr,0);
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
  extern volatile bool countInActive;
  extern volatile int countInBeat;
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
  const unsigned page = subpatternCursorPage();
  return x - (int)(((page >= 1 ? page : GLOB.edit) - 1) * maxX);
}

/************************************************
      USER CURSOR
  *************************************************/
FLASHMEM void drawCursor() {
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

  const unsigned cursorStep = cursorNoteStep();
  int cursorX = mapXtoPageOffset((int)cursorStep);
  int cursorY = GLOB.y;

  uint8_t hue = pulse; // Directly use pulse as hue for smooth cycling
  // The AGEN performance view shows the playing page; the cursor is read-only there.
  const Note cell = appViewingPerformance() && cursorX >= 1 && cursorX <= (int)maxX
      ? (Note)appPerformanceGrid()[(appPerformancePage() - 1) * maxX + cursorX][cursorY]
      : (Note)note[cursorStep][GLOB.y];
  extern bool voiceMode;
  extern bool songModeActive;
  const bool voiceGrid = !appPerformanceActive() && voiceMode && isNowPlaying && !songModeActive && !subpatternPreviewVisible() && !subpatternForeignGrid();
  const bool easyCursor = simpleNotesView == 1 && !GLOB.singleMode && !appViewingPerformance() && !voiceGrid;
  // EASY shows a voice on its home row. A stored pitch note of another voice
  // does not occupy that cell, so the cursor stays the empty-cell colour.
  int cursorChannel = easyCursor
      ? (easyStepHasVoice(note.bank, cursorStep, (int)GLOB.y - 1) ? ((int)GLOB.y - 1) : 0)
      : (int)cell.channel;
  // FULL + COLOR: a foreign note on the selected row does not occupy that cell.
  extern bool cursorColorFollow;
  if (!easyCursor && cursorColorFollow && !GLOB.singleMode && !appViewingPerformance()
      && isPaintableDrawRow(GLOB.y) && cursorChannel != (int)GLOB.y - 1) {
    cursorChannel = 0;
  }
  // SINGLE + COLOR: the cursor follows only the current voice.
  if (GLOB.singleMode && cursorColorFollow && !appViewingPerformance() && !voiceGrid) {
    const bool own = note.bank
        ? noteBankHasVoice(*note.bank, (uint16_t)cursorStep, (uint8_t)GLOB.y, (uint8_t)GLOB.currentChannel)
        : cursorChannel == (int)GLOB.currentChannel;
    cursorChannel = own ? (int)GLOB.currentChannel : 0;
  }
  if (cursorChannel) {
    
    CRGB color = col[cursorChannel];  // aus deiner col[] Farbpalette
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
    case ICON_APPS:            data = icon_apps; break;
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
    case ICON_APPS:         data = icon_apps;         ox = 2; oy = 1; break;
    default: break;
  }

  if (data != nullptr) {
    drawIcon7x12_P(data, ox, oy, colors, yOffset);
  }
}

void processPeaks() {
  // The peak producer already bins the audible selection across the matrix.
  // Never apply seek percentages a second time or cache by sample count alone.
  float peak = 0;
  for (int i = 0; i < peakIndex; ++i) peak = max(peak, peakValues[i]);
  const float gainFactor = peak > 0.001f ? constrain(1.0f / peak, 1.0f, 32.0f) : 1.0f;

  // Draw baseline at y=3 across full width
  for (int x = 1; x <= maxX; x++) {
    light(x, 3, CRGB(0, 0, 50));  // Dim blue baseline
  }

  // The baseline locates the zoomed waveform in the original WAV. Use
  // the actual first and last audible frames, including a RAM-limited cut.
  const bool cached = previewCache.valid && previewCache.peakWidth &&
                      previewCache.peakEnd > previewCache.peakFirst;
  const uint32_t frames = cached ? previewCache.sourceFrames : 100;
  const auto range = cached
      ? toern_sample::Window{previewCache.firstFrame + previewCache.peakFirst,
                             previewCache.firstFrame + previewCache.peakEnd}
      : toern_sample::window(frames, GLOB.seek, GLOB.seekEnd);
  const unsigned startX = 1 + ((uint64_t(range.first + 1) * maxX - 1) / frames);
  const unsigned endX = 1 + ((uint64_t(range.end) * maxX - 1) / frames);
  for (unsigned x = 1; x <= startX; ++x) light(x, 3, CRGB(0, 80, 0));
  for (unsigned x = endX; x <= maxX; ++x) light(x, 3, CRGB(80, 0, 0));
  if (startX == endX) light(startX, 3, CRGB(90, 60, 0));

  // Red through cyan, at the same 40% brightness as the original gradient.
  static const CRGB colors[] = {
    CRGB(102,0,0), CRGB(102,57,0), CRGB(88,102,0),
    CRGB(30,102,0), CRGB(0,102,27), CRGB(0,102,84)
  };
  for (int i = 0; i < peakIndex; ++i) {
    const float level = constrain(peakValues[i] * gainFactor, 0.0f, 1.0f);
    const int height = 1 + (int)(level * 5);
    for (int y = 0; y < height; ++y) light(i + 1, 5 + y, colors[y]);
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
