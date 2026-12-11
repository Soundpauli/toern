// =============================================================================
// Toern Built-in App: SONG (64-step pattern chain arranger)
// =============================================================================

#if !defined(TOERN_APP_SONG) || TOERN_APP_SONG
FLASHMEM static void handleSongAppButtons(const uint8_t states[NUM_ENCODERS]) {
  const int songPos = constrain((int)songMode.pos[3], 1, 64);
  const int selectedPattern = constrain((int)songMode.pos[1], 1, 16);
  if (match_buttons(states, 1, 0, 0, 0)) {
    appSetSongStep(songPos - 1, 0);
  } else if (match_buttons(states, 0, 1, 0, 0) || match_buttons(states, 0, 0, 0, 1)) {
    appSetSongStep(songPos - 1, (uint8_t)selectedPattern);
  } else if (match_buttons(states, 0, 0, 1, 0)) {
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
  extern void showSongMode();
  showSongMode();
}

ToernApp songApp = {
  "SONG",
  "SONG",
  CRGB(180, 100, 255),
  &songMode,
  APP_FLAG_SHOW_IN_APPS_MENU,
  nullptr,
  nullptr,
  nullptr,
  nullptr,
  nullptr,
  showSongApp,
  handleSongAppButtons,
  nullptr,
  nullptr,
  nullptr,
  nullptr
};
TOERN_REGISTER_APP(songApp);
#endif
