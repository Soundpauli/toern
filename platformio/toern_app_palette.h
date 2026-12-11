#pragma once
#include <FastLED.h>

// ----- Standardized UI Colors with Uniform Brightness -----
// Target brightness: ~120-150 for good visibility and consistency

// Primary UI colors (brightness ~120-150)
const CRGB UI_WHITE = CRGB(120, 120, 120);        // Standard white text/icons
const CRGB UI_RED = CRGB(120, 0, 0);              // Standard red (ON, errors, etc.)
const CRGB UI_GREEN = CRGB(0, 120, 0);            // Standard green (ON, success, etc.)
const CRGB UI_BLUE = CRGB(0, 0, 120);             // Standard blue (info, etc.)
const CRGB UI_YELLOW = CRGB(120, 120, 0);         // Standard yellow (warnings, etc.)
const CRGB UI_CYAN = CRGB(0, 120, 120);           // Standard cyan (info, etc.)
const CRGB UI_MAGENTA = CRGB(120, 0, 120);        // Standard magenta (special states, etc.)
const CRGB UI_ORANGE = CRGB(120, 60, 0);          // Standard orange (warnings, etc.)
const CRGB UI_BLACK = CRGB(0, 0, 0);              // Standard BLACK (invisible)

// Secondary UI colors (brightness ~80-100 for less prominent elements)
const CRGB UI_DIM_WHITE = CRGB(20, 20, 20);       // Dim white for secondary text
const CRGB UI_DIM_RED = CRGB(20, 0, 0);           // Dim red
const CRGB UI_DIM_GREEN = CRGB(0, 20, 0);         // Dim green
const CRGB UI_DIM_BLUE = CRGB(0, 0, 20);          // Dim blue
const CRGB UI_DIM_YELLOW = CRGB(20, 20, 0);       // Dim yellow
const CRGB UI_DIM_ORANGE = CRGB(40, 20, 0);       // Dim orange
const CRGB UI_DIM_MAGENTA = CRGB(20, 0, 20);      // Dim magenta

// Accent colors (brightness ~150-180 for highlights and active states)
const CRGB UI_BRIGHT_WHITE = CRGB(150, 150, 150); // Bright white for highlights
const CRGB UI_BRIGHT_RED = CRGB(150, 0, 0);       // Bright red for active states
const CRGB UI_BRIGHT_GREEN = CRGB(0, 150, 0);     // Bright green for active states
const CRGB UI_BRIGHT_BLUE = CRGB(0, 0, 150);      // Bright blue for active states

// Background/dim colors (brightness ~20-40 for subtle elements)
const CRGB UI_BG_DARK = CRGB(20, 20, 20);         // Dark background
const CRGB UI_BG_DIM = CRGB(40, 40, 40);          // Dim background
