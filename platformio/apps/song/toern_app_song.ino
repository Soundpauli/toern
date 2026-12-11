#include "toern_app_api.h"
// =============================================================================
// Toern Built-in App: SONG (64-step pattern chain arranger)
// =============================================================================

#if TOERN_APP_SONG
Mode songMode = { "SONGMODE", { 1, 1, 1, 1 }, { 1, 16, 1, 64 }, { 1, 1, 1, 1 }, { 0x000000, 0xFF00FF, 0x000000, 0x00FFFF } };
static bool songEntryHeld=true,songTouches[5]={};
static void songAppEnter(){songEntryHeld=true;for(int pad=0;pad<5;++pad)songTouches[pad]=appReadTouch(pad);}
static void songAppTouches(){for(int pad=0;pad<5;++pad){bool held=appReadTouch(pad),tap=held&&!songTouches[pad];songTouches[pad]=held;appSyncTouch(pad,held);if(tap&&pad==0){appExitToApps();return;}}}
FLASHMEM static void handleSongAppButtons(const uint8_t states[4]) {
  if(songEntryHeld){bool held=false;for(int i=0;i<4;++i)held|=appButtonHeld(i)||states[i]!=0;if(!held)songEntryHeld=false;return;}
  const int songPos = constrain((int)songMode.pos[3], 1, 64);
  const int selectedPattern = constrain((int)songMode.pos[1], 1, 16);
  if (appButtonsMatch(states, 1, 0, 0, 0)) {
    appSetSongStep(songPos - 1, 0);
  } else if (appButtonsMatch(states, 0, 1, 0, 0) || appButtonsMatch(states, 0, 0, 0, 1)) {
    appSetSongStep(songPos - 1, (uint8_t)selectedPattern);
  } else if (appButtonsMatch(states, 0, 0, 1, 0)) {
    if (appIsPlaying()) {
      appPause();
      appSetSongMode(false);
    } else {
      appSetSongMode(true);
      appPlay(true);
    }
  }
}

FLASHMEM static void showSongApp() {
  static elapsedMillis frame;if(frame<33)return;frame=0;

  // Get current position and selected pattern from encoders
  int songPosition = songMode.pos[3];  // Encoder 3: position 1-64
  int selectedPattern = songMode.pos[1];  // Encoder 1: pattern 1-16

  // Clear screen
  for (int x = 1; x <= appMatrixWidth(); x++) {
    for (int y = 1; y <= appMatrixHeight(); y++) {
      appSetPixel(x, y, CRGB(0, 0, 0));
    }
  }

  // Show marquee on bottom row (y=1) if song mode is active
  if (appSongModeActive()) {
    appSetPixel(round(appMarqueePosition()), 1, CRGB(0, 80, 0));  // Darker green moving marquee on bottom row
  }

  // Pattern and position controls belong to the arranger screen.
  appDrawIndicator('L','M',2);  // Encoder 1: Large Magenta (pattern select)
  appDrawIndicator('L','N',4);  // Encoder 4: Large Cyan (match SONGMODE cyan)
  // Show selected pattern number in rainbow color (left side)
  char patText[8];
  snprintf(patText, sizeof(patText), "%02d", selectedPattern);
  int hue1 = (selectedPattern * 16) % 255;
  appDrawText(patText, 1, 11, CHSV(hue1, 255, 255));

  // Show current position number (right side)
  char posText[8];
  snprintf(posText, sizeof(posText), "%02d", songPosition);
  appDrawText(posText, 10, 11, CRGB(0, 255, 255));

  // Show stored pattern at this position (if any)
  int storedPattern = appGetSongStep(songPosition-1);
  if (storedPattern > 0) {
    char storedText[8];
    snprintf(storedText, sizeof(storedText), ">%02d", storedPattern);
    int hue2 = (storedPattern * 16) % 255;
    appDrawText(storedText, 1, 5, CHSV(hue2, 255, 255));
  }

  // Draw song arrangement overview in bottom rows
  // Show one block of positions across the full display width
  int startPos = ((songPosition - 1) / appMatrixWidth()) * appMatrixWidth();  // Start of current block

  for (int i = 0; i < appMatrixWidth() && (startPos + i) < 64; i++) {
    int pos = startPos + i;
    int pattern = appGetSongStep(pos);

    int x = (i % appMatrixWidth()) + 1;
    int y = 3 - (i / appMatrixWidth());  // Row 3 down to 1 (changed from 4 to make room for playback indicator)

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

    appSetPixel(x, y, color);
  }

  // Draw song mode active indicator on y=1 (darker green bezier/marquee)
  if (appSongModeActive()) {
    appSetPixel(round(appMarqueePosition()), 1, CRGB(0, 80, 0));  // Darker green moving marquee to show song mode is active
  }

  // Draw playback position indicator on y=2 (white dot) if song mode is active during playback
  if (appSongModeActive() && appIsPlaying() && appSongPosition() >= 0) {
    // Check if current playback position is in the visible range
    if (appSongPosition() >= startPos && appSongPosition() < startPos + appMatrixWidth()) {
      int indicatorX = (appSongPosition() - startPos) + 1;
      appSetPixel(indicatorX, 2, CRGB(255, 255, 255));  // White dot
    }
  }
  appShowLeds();
}

ToernApp songApp = {
  "SONG",
  "SONG",
  CRGB(180, 100, 255),
  &songMode,
  APP_FLAG_SHOW_IN_APPS_MENU|APP_FLAG_OWN_TOUCH_PADS,
  nullptr,
  nullptr,
  songAppEnter,
  nullptr,
  nullptr,
  showSongApp,
  handleSongAppButtons,
  nullptr,
  songAppTouches,
  nullptr,
  nullptr
};

static void saveSongPreferences(uint8_t *b){b[0]=songMode.pos[1];b[1]=songMode.pos[3];}
static void loadSongPreferences(const uint8_t *b){
  songMode.pos[1]=b&&b[0]>=1&&b[0]<=16?b[0]:1;
  songMode.pos[3]=b&&b[1]>=1&&b[1]<=64?b[1]:1;
}
static void readySongPreferences(){if(toernActiveApp()==&songApp){appSetEncoder(1,songMode.pos[1]);appSetEncoder(3,songMode.pos[3]);}}
TOERN_APP_PREFERENCES(songApp,1,2,saveSongPreferences,loadSongPreferences,readySongPreferences,nullptr);

TOERN_REGISTER_APP(songApp);
#endif
