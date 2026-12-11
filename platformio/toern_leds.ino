// LED Strip Visualization Module
// Ripple effects based on triggered notes/channels with audio reactivity
//
// Uses PIN 24 (J11.5-1) as a separate data line for the LED strip (independent from matrix on PIN 17).
// The strip can be connected externally via the onboard connector.

#include <FastLED.h>

// Configuration
// LED_STRIP_PIN is defined once in toern.ino (24 / J11.5-1).
#define LED_STRIP_DEFAULT_LENGTH 256
#define LED_STRIP_MAX_LENGTH 256
#define MAX_RIPPLES 256  // One new wave per frame can traverse all 256 LEDs.
#define LED_STRIP_DEFAULT_PULSE_LENGTH 6
#define RIPPLE_FADE_START 0.90f
#define LED_STRIP_FRAME_MS 33
#define RIPPLE_SPEED 1.5f  // Fixed speed - LEDs per frame
#define AUDIO_SENSITIVITY 0.3f
#define AUDIO_MIN_THRESHOLD 0.01f

// Separate LED array for the strip (on PIN 24 / J11.5-1)
DMAMEM CRGB stripLeds[LED_STRIP_MAX_LENGTH];
static DMAMEM uint16_t stripMixWeights[LED_STRIP_MAX_LENGTH];

// LED strip state
static int ledStripLength = LED_STRIP_DEFAULT_LENGTH;
static bool ledStripEnabled = true;
static uint8_t ledStripPulseLength = LED_STRIP_DEFAULT_PULSE_LENGTH;
static uint8_t ledStripGap = 0;
static bool ledStripMixEnabled = true;
static uint8_t ledStripMode = 0; // 0 ripples, 1 whole-strip pulse, 2 both.
static bool ledStripHasPulseTime = false;
static unsigned long ledStripLastPulseTime = 0;

// Ripple structure
struct Ripple {
  bool active;
  uint16_t age;         // Rendered frames since trigger (background fade).
  float position;      // Position along strip (0.0 to stripLength)
  uint8_t channels[4]; // Up to 4 channels that triggered this ripple (for color blending)
  uint8_t channelCount; // Number of active channels in this ripple
  float speed;        // Speed of ripple expansion
  unsigned long startTime;
};

static DMAMEM Ripple ripples[MAX_RIPPLES];
static float audioLevel = 0.0f;
static float smoothedAudioLevel = 0.0f;

// Forward declarations
extern bool isNowPlaying;
extern CRGB col[];

// Audio peak analyzer for output level (will be added to audioinit.h)
extern AudioAnalyzePeak peakOutput;

// Initialize LED strip visualization
// Call this AFTER FastLED.addLeds for the strip has been set up in setup()
void initLedStrip() {
  // Constrain strip length to available space
  if (ledStripLength > LED_STRIP_MAX_LENGTH) {
    ledStripLength = LED_STRIP_MAX_LENGTH;
  }
  
  // Clear all ripples
  for (int i = 0; i < MAX_RIPPLES; i++) {
    ripples[i].active = false;
    ripples[i].channelCount = 0;
  }
  
  // Clear strip LEDs
  for (int i = 0; i < ledStripLength; i++) {
    stripLeds[i] = CRGB::Black;
  }
  
  ledStripHasPulseTime = false;
  audioLevel = 0.0f;
  smoothedAudioLevel = 0.0f;
}

// Enable/disable LED strip visualization
void setLedStripEnabled(bool enabled) {
  ledStripEnabled = enabled;
  if (!enabled) {
    ledStripHasPulseTime = false;
    // Do not replay old ripples when LGHT is enabled again.
    for (int i = 0; i < MAX_RIPPLES; i++) ripples[i].active = false;
    // Clear strip when disabled
    for (int i = 0; i < ledStripLength; i++) {
      stripLeds[i] = CRGB::Black;
    }
  }
}

// Get LED strip enabled state
bool getLedStripEnabled() {
  return ledStripEnabled;
}

// Length is the total pulse footprint in LEDs; zero switches LGHT off.
uint8_t getLedStripPulseLength() { return ledStripPulseLength; }
uint8_t getLedStripGap() { return ledStripGap; }
bool getLedStripMixEnabled() { return ledStripMixEnabled; }
bool getLedStripWholePulse() { return ledStripMode == 1; }
uint8_t getLedStripMode() { return ledStripMode; }
uint16_t getLedStripFadeTimeMs() { return (uint16_t)ledStripPulseLength * LED_STRIP_FRAME_MS; }
void setLedStripMode(uint8_t mode) {
  mode = min(mode, (uint8_t)2);
  if (mode == ledStripMode) return;
  ledStripMode = mode;
  ledStripHasPulseTime = false;
  for (int i=0;i<MAX_RIPPLES;++i) ripples[i].active=false;
  for (int j=0;j<ledStripLength;++j) stripLeds[j]=CRGB::Black;
}
void setLedStripWholePulse(bool enabled) { setLedStripMode(enabled ? 1 : 0); }
void setLedStripPulseLength(uint8_t length) {
  if (!length) { setLedStripEnabled(false); return; }
  ledStripPulseLength = min(length, (uint8_t)32);
  setLedStripEnabled(true);
}
void setLedStripGap(uint8_t gap) { ledStripGap = min(gap, (uint8_t)64); }
void setLedStripMixEnabled(bool enabled) { ledStripMixEnabled = enabled; }

// Match the actual col[15] palette; black/unassigned channels stay dark.
static bool ledStripChannelHasColor(uint8_t channel) {
  return channel > 0 && channel < 15 &&
    (col[channel].r != 0 || col[channel].g != 0 || col[channel].b != 0);
}

// Mix along the colour wheel instead of clipping summed RGB channels to white.
static CRGB ledStripMixColor(CRGB first, CRGB second, uint8_t secondWeight) {
  if (first.r == second.r && first.g == second.g && first.b == second.b) return first;
  CHSV a = rgb2hsv_approximate(first);
  CHSV b = rgb2hsv_approximate(second);
  CHSV mixed = blend(a, b, secondWeight, SHORTEST_HUES);
  mixed.val = max(a.val, b.val); // A dim wave edge must not dim a bright centre.
  return CRGB(mixed);
}

// Trigger a ripple from a specific channel
// If a ripple was just created (within RIPPLE_MERGE_WINDOW_MS), add this channel to it instead
#define RIPPLE_MERGE_WINDOW_MS 50  // Merge channels triggered within 50ms

void triggerLedStripRipple(uint8_t channel) {
  if (!ledStripEnabled || !isNowPlaying) return;
  if (!ledStripChannelHasColor(channel)) return;
  
  // Check if there's a recent ripple we can add this channel to (for simultaneous triggers)
  unsigned long now = millis();
  int mergeSlot = -1;
  for (int i = 0; i < MAX_RIPPLES; i++) {
    if (ledStripMixEnabled && ripples[i].active &&
        (now - ripples[i].startTime) < RIPPLE_MERGE_WINDOW_MS &&
        ripples[i].position < 5.0f &&  // Only merge if ripple is still near the start
        ripples[i].channelCount < 4) {  // Max 4 channels per ripple
      // Check if this channel is already in the ripple
      bool alreadyIncluded = false;
      for (int j = 0; j < ripples[i].channelCount; j++) {
        if (ripples[i].channels[j] == channel) {
          alreadyIncluded = true;
          break;
        }
      }
      if (!alreadyIncluded) {
        mergeSlot = i;
        break;
      }
    }
  }
  
  if (mergeSlot >= 0) {
    // Add channel to existing ripple
    ripples[mergeSlot].channels[ripples[mergeSlot].channelCount] = channel;
    ripples[mergeSlot].channelCount++;
    return;
  }
  
  // GAP is clear space between pulse edges; zero never suppresses a retrigger.
  if (getLedStripWholePulse() && ledStripGap && ledStripHasPulseTime &&
      now-ledStripLastPulseTime < (unsigned long)(ledStripPulseLength+ledStripGap)*LED_STRIP_FRAME_MS) return;
  if (!getLedStripWholePulse() && ledStripGap) {
    for (int i = 0; i < MAX_RIPPLES; i++) {
      if (ripples[i].active && ripples[i].position < ledStripPulseLength + ledStripGap) return;
    }
  }

  // Find an available ripple slot for a new ripple
  int slot = -1;
  for (int i = 0; i < MAX_RIPPLES; i++) {
    if (!ripples[i].active) {
      slot = i;
      break;
    }
  }
  
  // Never block a new trigger while earlier waves are travelling. In an
  // extreme burst, recycle the furthest-travelled wave instead of waiting.
  if (slot == -1) {
    slot = 0;
    for (int i = 1; i < MAX_RIPPLES; i++) {
      if (ripples[i].position > ripples[slot].position) slot = i;
    }
  }

  // Initialize new ripple with fixed speed
  ripples[slot].active = true;
  ripples[slot].age = 0;
  ripples[slot].position = 0.0f;  // Start at beginning of strip
  ripples[slot].channels[0] = channel;
  ripples[slot].channelCount = 1;
  ripples[slot].speed = min(RIPPLE_SPEED, (float)ledStripPulseLength);  // Fixed speed for smooth travel
  ripples[slot].startTime = now;
  ledStripLastPulseTime = now;
  ledStripHasPulseTime = true;
}

// Update LED strip visualization (call from main loop)
// Optimizations #3 and #8: Throttle updates when idle, rate-limit to fixed FPS
void updateLedStrip() {
  // Optimization #3: Track previous state and only clear on state change
  static bool lastLedStripEnabled = ledStripEnabled;
  static bool lastIsNowPlaying = isNowPlaying;
  
  // Check for state changes
  bool stateChanged = (ledStripEnabled != lastLedStripEnabled) || (isNowPlaying != lastIsNowPlaying);
  if (stateChanged) {
    // Clear strip only when state changes (enabled→disabled, playing→paused)
    if (!ledStripEnabled || !isNowPlaying) {
      for (int i = 0; i < ledStripLength; i++) {
        stripLeds[i] = CRGB::Black;
      }
      ledStripHasPulseTime = false;
      for (int i = 0; i < MAX_RIPPLES; i++) ripples[i].active = false;
    }
    lastLedStripEnabled = ledStripEnabled;
    lastIsNowPlaying = isNowPlaying;
  }
  
  // Optimization #3: Skip entirely when disabled and not playing (no need to update)
  if (!ledStripEnabled || !isNowPlaying) {
    // Strip already cleared on state change, just return
    return;
  }
  
  // Strip effects update at 30 FPS, independently of the matrix refresh rate.
  static unsigned long lastUpdateTime = 0;
  const unsigned long UPDATE_INTERVAL_MS = LED_STRIP_FRAME_MS;  // 30 FPS
  unsigned long now = millis();
  if (now - lastUpdateTime < UPDATE_INTERVAL_MS) {
    return;  // Skip update if not enough time has passed
  }
  lastUpdateTime = now;
  
  // Optimization #8: Early return if no active ripples (saves CPU)
  bool hasActiveRipples = false;
  for (int i = 0; i < MAX_RIPPLES; i++) {
    if (ripples[i].active) {
      hasActiveRipples = true;
      break;
    }
  }
  
  // Read audio level (throttled to ~10ms, different from visual update rate)
  static unsigned long lastAudioRead = 0;
  if (millis() - lastAudioRead > 10) {  // Read every ~10ms
    lastAudioRead = millis();
    if (peakOutput.available()) {
      audioLevel = peakOutput.read();
      // Smooth the audio level
      smoothedAudioLevel = smoothedAudioLevel * 0.7f + audioLevel * 0.3f;
    } else {
      // Decay if no audio available
      smoothedAudioLevel *= 0.95f;
    }
  }
  
  // Audio may brighten active waves, but never lights idle pixels white.
  if (!hasActiveRipples) {
    // Clear strip if there's nothing to show
    for (int i = 0; i < ledStripLength; i++) {
      stripLeds[i] = CRGB::Black;
    }
    return;
  }
  
  // Clear strip first (only when we're actually rendering)
  for (int i = 0; i < ledStripLength; i++) {
    stripLeds[i] = CRGB::Black;
    stripMixWeights[i] = 0;
  }
  
  // Update and render ripples
  for (int i = 0; i < MAX_RIPPLES; i++) {
    if (!ripples[i].active) continue;
    
    // Let the complete wave pass the final pixel before retiring it.
    if (ripples[i].position >= (getLedStripWholePulse() ? (float)ledStripPulseLength : ledStripLength + ledStripPulseLength * 0.5f)) {
      ripples[i].active = false;
      ripples[i].channelCount = 0;
      continue;
    }

    // Get blended color from all channels in this ripple
    CRGB baseColor = CRGB::Black;
    uint8_t activeChannelCount = 0;
    
    for (int c = 0; c < ripples[i].channelCount; c++) {
      uint8_t ch = ripples[i].channels[c];
      if (ledStripChannelHasColor(ch)) {
        CRGB channelColor = col[ch];

        baseColor = activeChannelCount == 0 || !ledStripMixEnabled ? channelColor :
          ledStripMixColor(baseColor, channelColor, 255 / (activeChannelCount + 1));
        activeChannelCount++;
      }
    }
    
    if (activeChannelCount == 0) {
      ripples[i].active = false;
      continue;
    }

    // Apply audio reactivity to intensity
    float audioBoost = 1.0f;
    if (smoothedAudioLevel > AUDIO_MIN_THRESHOLD) {
      audioBoost = 1.0f + (smoothedAudioLevel * AUDIO_SENSITIVITY);
      audioBoost = constrain(audioBoost, 1.0f, 2.0f);
    }
    
    // Render ripple as expanding wave
    const float width = ledStripPulseLength * 0.5f;
    const float speed = min(RIPPLE_SPEED, (float)ledStripPulseLength);
    const float coreWidth = min(speed * 0.5f, width);
    const float fadeStart = ledStripLength * RIPPLE_FADE_START;
    
    float background = 0.0f;
    if (ledStripMode == 2 && ripples[i].age < ledStripPulseLength) {
      const float fade = 1.0f - (float)ripples[i].age / ledStripPulseLength;
      background = 0.25f * fade * fade;
    }
    for (int j = 0; j < ledStripLength; j++) {
      float dist = abs((float)j - ripples[i].position);
      
      if (getLedStripWholePulse() || dist < width || background > 0.0f) {
        // Calculate brightness based on distance from center
        // A flat peak covers the 1.5-pixel frame step, so no LED is
        // skipped between frames. Fade by strip position, not ripple age.
        float brightness = getLedStripWholePulse() ?
          1.0f - ripples[i].position / ledStripPulseLength :
          (dist >= width ? 0.0f : dist <= coreWidth ? 1.0f : 1.0f - (dist - coreWidth) / (width - coreWidth));
        brightness = brightness * brightness;  // Square for smoother falloff
        brightness = constrain(brightness * audioBoost, 0.0f, 1.0f);
        if (!getLedStripWholePulse() && j > fadeStart) {
          // Keep the final LED nonzero; the wave itself fades as it exits.
          brightness *= (ledStripLength - j) / (ledStripLength - fadeStart);
        }
        
        // A dim whole-strip pulse sits behind the full-brightness travelling wave.
        brightness = max(brightness, background);

        // Apply to LED
        if (j < ledStripLength) {
          CRGB pixelColor = baseColor;
          pixelColor.nscale8((uint8_t)(brightness * 255.0f));
          
          // Weight overlapping hues by their wave brightness, never by RGB addition.
          const uint16_t weight = (uint8_t)(brightness * 255.0f);
          if (weight != 0) {
            const uint16_t total = stripMixWeights[j] + weight;
            if (ledStripMixEnabled) {
              stripLeds[j] = stripMixWeights[j] == 0 ? pixelColor :
                ledStripMixColor(stripLeds[j], pixelColor, (uint32_t)weight * 255 / total);
              stripMixWeights[j] = total;
            } else if (weight >= stripMixWeights[j]) {
              // MIX OFF: the strongest pulse keeps its unblended voice colour.
              stripLeds[j] = pixelColor;
              stripMixWeights[j] = weight;
            }
          }
        }
      }
    }
    // Render position zero on the first frame; advance only after drawing.
    ripples[i].position += getLedStripWholePulse() ? 1.0f : speed;
    ++ripples[i].age;
  }
  
  // Strip LEDs will be shown by FastLEDshow() in main loop
  // FastLED.show() automatically shows all controllers
}

// Hook into note triggers (call from playNote or triggerGridNote)
// Note: This is called even when channels are muted, so ripples will show regardless of mute state
void onNoteTriggered(uint8_t channel) {
  if (ledStripEnabled && isNowPlaying && ledStripChannelHasColor(channel)) {
    triggerLedStripRipple(channel);
  }
}

// Matrix screensaver clears the external strip buffer too (single FastLED.show() drives both)
FLASHMEM void clearLedStripForScreensaver() {
  for (int i = 0; i < ledStripLength; i++) {
    stripLeds[i] = CRGB::Black;
  }
}
