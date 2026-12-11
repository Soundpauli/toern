// =============================================================================
// Toern App Host, Registry, APPS Launcher & Beginner-Friendly App API
// =============================================================================
// Single dispatch point between Toern core (`toern.ino`) and all registered
// `.ino` apps (`toern_touchy.ino`, `toern_backing.ino`, or user `app_*.ino`).
// =============================================================================

static constexpr int TOERN_MAX_APPS = 16;
static ToernApp *g_registeredApps[TOERN_MAX_APPS] = {};
static int g_registeredAppCount = 0;
static ToernApp *g_homeApp = nullptr;

// APPS launcher mode (browse and open any registered app from MODE > APPS)
Mode appsLauncherMode = {
  "APPS",
  { 0, 0, 0, 0 },
  { 0, 0, 0, TOERN_MAX_APPS - 1 },
  { 0, 0, 0, 0 },
  { 0x00FF00, 0x000000, 0x000000, 0x00FFFF }
};

bool toernRegisterApp(ToernApp *app) {
  if (!app || !app->id || (!app->mode && !app->onLaunch && !app->onBackgroundLoop)) return false;
  for (int i = 0; i < g_registeredAppCount; i++) {
    if (g_registeredApps[i] == app) return true;
  }
  if (g_registeredAppCount >= TOERN_MAX_APPS) return false;
  g_registeredApps[g_registeredAppCount++] = app;
  return true;
}

int toernAppCount() {
  return g_registeredAppCount;
}

ToernApp *toernAppAt(int index) {
  if (index < 0 || index >= g_registeredAppCount) return nullptr;
  return g_registeredApps[index];
}

ToernApp *toernFindAppById(const char *id) {
  if (!id) return nullptr;
  for (int i = 0; i < g_registeredAppCount; i++) {
    if (g_registeredApps[i]->id && strcmp(g_registeredApps[i]->id, id) == 0) {
      return g_registeredApps[i];
    }
  }
  return nullptr;
}

ToernApp *toernFindAppByMode(const Mode *m) {
  if (!m) return nullptr;
  for (int i = 0; i < g_registeredAppCount; i++) {
    if (g_registeredApps[i]->mode == m) return g_registeredApps[i];
  }
  return nullptr;
}

ToernApp *toernActiveApp() {
  return toernFindAppByMode(currentMode);
}

ToernApp *toernHomeApp() {
  return g_homeApp;
}

bool toernAppHasFlag(uint16_t flag) {
  ToernApp *active = toernActiveApp();
  if (active && (active->flags & flag)) return true;
  if (g_homeApp && (g_homeApp->flags & flag)) return true;
  return false;
}

bool toernAppIsExclusive() {
  ToernApp *active = toernActiveApp();
  return active && (active->flags & APP_FLAG_EXCLUSIVE_LOOP);
}

bool toernAppPausesSequencer() {
  return toernAppHasFlag(APP_FLAG_PAUSE_SEQUENCER);
}

bool toernAppOwnsTouchPads() {
  ToernApp *active = toernActiveApp();
  return active && (active->flags & APP_FLAG_OWN_TOUCH_PADS);
}

bool toernAppAllowsChildScreens() {
  return toernAppHasFlag(APP_FLAG_ALLOW_CHILD_SCREENS);
}

bool toernAppMutesMainBus() {
  ToernApp *active = toernActiveApp();
  return active && (active->flags & APP_FLAG_MUTE_MAIN_BUS);
}

FLASHMEM void toernSetHomeApp(ToernApp *app, bool enabled) {
  if (enabled) {
    if (g_homeApp && g_homeApp != app) {
      ToernApp *prev = g_homeApp;
      g_homeApp = nullptr;
      if (prev->onEnable) prev->onEnable(false);
    }
    if (app && g_homeApp != app) {
      g_homeApp = app;
      if (app->onEnable) app->onEnable(true);
    }
  } else {
    if (app && g_homeApp == app) {
      g_homeApp = nullptr;
      if (app->onEnable) app->onEnable(false);
    }
  }
}

FLASHMEM void toernLaunchApp(ToernApp *app) {
  if (!app) return;
  if (app->onLaunch) {
    if (g_homeApp && g_homeApp != app) toernSetHomeApp(g_homeApp, false);
    app->onLaunch();
    return;
  }
  if (!app->mode) return;
  if (app->flags & APP_FLAG_STAY_HOME) {
    toernSetHomeApp(app, true);
  } else if (g_homeApp && g_homeApp != app) {
    toernSetHomeApp(g_homeApp, false);
  }
  switchMode(app->mode);
}

FLASHMEM void toernLaunchAppById(const char *id) {
  ToernApp *app = toernFindAppById(id);
  if (app) toernLaunchApp(app);
}

FLASHMEM void toernExitCurrentAppToMenu() {
  ToernApp *active = toernActiveApp();
  if (active && (active->flags & APP_FLAG_STAY_HOME)) {
    toernSetHomeApp(active, false);
  } else if (g_homeApp) {
    toernSetHomeApp(g_homeApp, false);
  }
  clearAllSubmenus();
  switchMode(&menu);
}

// --- Core dispatch hooks called by toern.ino ---

FLASHMEM bool toernAppConsumeButtons(const uint8_t states[NUM_ENCODERS]) {
  ToernApp *active = toernActiveApp();
  if (active && active->onButtons) {
    active->onButtons(states);
    return true;
  }
  if (g_homeApp && g_homeApp->onConsumeButton) {
    if (g_homeApp->onConsumeButton(states)) return true;
  }
  return false;
}

FLASHMEM bool toernAppHandleTouches() {
  ToernApp *active = toernActiveApp();
  if (!active || !active->onTouches) return false;
  if (!(active->flags & APP_FLAG_EXCLUSIVE_LOOP)) {
    handleTouchFillChord(false, false);
  }
  active->onTouches();
  return true;
}

FLASHMEM void toernAppOnModeSwitch(Mode *previousMode, Mode *nextMode) {
  ToernApp *prevApp = toernFindAppByMode(previousMode);
  ToernApp *nextApp = toernFindAppByMode(nextMode);
  if (prevApp && prevApp != nextApp && prevApp->onExit) {
    prevApp->onExit();
  }
  if (nextApp && nextApp != prevApp && nextApp->onEnter) {
    nextApp->onEnter();
  }
}

FLASHMEM bool toernAppAllowFastRecordHold(int encoderIndex) {
  if (g_homeApp && g_homeApp->onAllowFastRecordHold) {
    return g_homeApp->onAllowFastRecordHold(encoderIndex);
  }
  ToernApp *active = toernActiveApp();
  if (active && active->onAllowFastRecordHold) {
    return active->onAllowFastRecordHold(encoderIndex);
  }
  return false;
}

FLASHMEM bool toernAppServiceExclusiveLoop() {
  ToernApp *active = toernActiveApp();
  if (!active || !(active->flags & APP_FLAG_EXCLUSIVE_LOOP)) return false;
  toern_midi::rxTail = toern_midi::rxHead;
  checkEncoders();
  checkButtons();
  checkTouchInputs();
  active = toernActiveApp();
  if (active && (active->flags & APP_FLAG_EXCLUSIVE_LOOP)) {
    if (active->onLoop) active->onLoop();
    if (active->onDraw) active->onDraw();
  }
  yield();
  return true;
}

FLASHMEM bool toernAppDrawForeground() {
  ToernApp *active = toernActiveApp();
  if (!active) return false;
  if (active->onLoop) active->onLoop();
  if (active->onDraw) active->onDraw();
  return true;
}

void toernAppServiceBackground() {
  for (int i = 0; i < g_registeredAppCount; i++) {
    ToernApp *app = g_registeredApps[i];
    if (app && (app->flags & APP_FLAG_BACKGROUND_SERVICE) && app->onBackgroundLoop) {
      app->onBackgroundLoop();
    }
  }
}

// =============================================================================
// APPS Launcher Screen (browse & open any registered app)
// =============================================================================

static int appsLauncherCount() {
  int count = 0;
  for (int i = 0; i < g_registeredAppCount; i++) {
    if (g_registeredApps[i]->flags & APP_FLAG_SHOW_IN_APPS_MENU) count++;
  }
  return count;
}

static ToernApp *appsLauncherAt(int visibleIdx) {
  int idx = 0;
  for (int i = 0; i < g_registeredAppCount; i++) {
    if (g_registeredApps[i]->flags & APP_FLAG_SHOW_IN_APPS_MENU) {
      if (idx == visibleIdx) return g_registeredApps[i];
      idx++;
    }
  }
  return nullptr;
}

FLASHMEM void showAppsLauncher() {
  const int count = appsLauncherCount();
  static int lastSel = -2;
  if (count <= 0) {
    if (lastSel != -1) {
      lastSel = -1;
      FastLEDclear();
      drawText("NONE", 2, 10, UI_RED);
      drawText("EXIT", 2, 3, UI_WHITE);
      Encoder[0].writeRGBCode(0x000000);
      Encoder[1].writeRGBCode(0x000000);
      Encoder[2].writeRGBCode(0x000000);
      Encoder[3].writeRGBCode(0xFFFFFF);
      FastLEDshow();
    }
    return;
  }
  appsLauncherMode.maxValues[3] = (unsigned int)(count - 1);
  const int sel = constrain((int)appsLauncherMode.pos[3], 0, count - 1);
  ToernApp *app = appsLauncherAt(sel);
  if (!app) return;

  if (sel != lastSel) {
    lastSel = sel;
    FastLEDclear();
    const CRGB col = app->accentColor;
    drawText(app->menuLabel ? app->menuLabel : app->id, 2, 10, col);
    drawText("OPEN", 2, 3, UI_GREEN);
    // Page dots along top row
    int startX = (int)maxX - count + 1;
    if (startX < 1) startX = 1;
    for (int i = 0; i < count; i++) {
      light(startX + i, maxY, (i == sel) ? col : CRGB(24, 24, 24));
    }
    Encoder[0].writeRGBCode(0x00FF00);
    Encoder[1].writeRGBCode(0x000000);
    Encoder[2].writeRGBCode(0x000000);
    Encoder[3].writeRGBCode(((uint32_t)col.r << 16) | ((uint32_t)col.g << 8) | col.b);
    FastLEDshow();
  }
}

FLASHMEM void handleAppsLauncherButtons(const uint8_t states[NUM_ENCODERS]) {
  if (states[0] == 1) {
    const int count = appsLauncherCount();
    if (count > 0) {
      const int sel = constrain((int)appsLauncherMode.pos[3], 0, count - 1);
      ToernApp *app = appsLauncherAt(sel);
      if (app) toernLaunchApp(app);
    } else {
      switchMode(&menu);
    }
    return;
  }
  if (states[3] == 1 || states[3] == 2) {
    switchMode(&menu);
  }
}

// =============================================================================
// Beginner-Friendly App API Wrappers
// =============================================================================

FLASHMEM void appClearLeds() {
  FastLEDclear();
}

void appSetPixel(int x, int y, CRGB color) {
  if (x >= 1 && x <= (int)maxX && y >= 1 && y <= (int)maxY) {
    light(x, y, color);
  }
}

FLASHMEM void appDrawText(const char *text, int x, int y, CRGB color) {
  if (text) drawText(text, x, y, color);
}

FLASHMEM void appShowLeds() {
  FastLEDshow();
}

int appMatrixWidth() {
  return (int)maxX;
}

int appMatrixHeight() {
  return (int)maxY;
}

bool appReadTouch(int pad) {
  if (pad < 0 || pad > 4) return false;
  return readDebouncedTouch(pad);
}

int appGetEncoder(int enc) {
  if (!currentMode || enc < 0 || enc >= NUM_ENCODERS) return 0;
  return (int)currentMode->pos[enc];
}

void appSetEncoder(int enc, int value) {
  if (!currentMode || enc < 0 || enc >= NUM_ENCODERS) return;
  const int clamped = constrain(value, (int)currentMode->minValues[enc], (int)currentMode->maxValues[enc]);
  currentMode->pos[enc] = (unsigned int)clamped;
  Encoder[enc].writeCounter((int32_t)clamped);
}

void appSetEncoderColor(int enc, uint32_t rgb) {
  if (enc < 0 || enc >= NUM_ENCODERS) return;
  Encoder[enc].writeRGBCode(rgb);
}

void appPlayVoice(int voice, int pitch, int velocity) {
  if (voice < 1 || voice > 14) return;
  GLOB.currentChannel = voice;
  GLOB.y = voice + 1;
  noteUserActivity();
  triggerCurrentVoiceAudition(pitch, constrain(velocity, 1, 127));
}

void appStopVoice(int voice) {
  if (voice < 1 || voice > 14) return;
  stopSound(basePitchRowForChannel(voice), voice);
}

void appSetVoiceVolume(int voice, int vol) {
  if (voice < 1 || voice > 14) return;
  const unsigned int clamped = (unsigned int)constrain(vol, 0, 16);
  SMP.channelVol[voice] = clamped;
  applyVoiceAmpGainFromVol(voice, clamped);
}

void appSetVoiceFilter(int voice, int filterType, int value) {
  if (voice < 1 || voice > 14) return;
  if (SMP.filter_settings[voice][filterType] != value) {
    SMP.filter_settings[voice][filterType] = value;
    setFilters((FilterType)filterType, voice, false);
  }
}

FLASHMEM void appOpenSampleBrowser(int voice) {
  if (voice < 1 || voice > 8) return;
  GLOB.currentChannel = voice;
  GLOB.y = voice + 1;
  switchMode(&set_Wav);
}

FLASHMEM void appOpenFilterScreen(int voice) {
  if (voice < 1 || voice > 14) return;
  GLOB.currentChannel = voice;
  GLOB.y = voice + 1;
  fxType = 0;
  switchMode(&filterMode);
}

FLASHMEM void appExitToMenu() {
  toernExitCurrentAppToMenu();
}

FLASHMEM void appStartFastRecord(int voice) {
  if (voice < 1 || voice > 8) return;
  GLOB.currentChannel = voice;
  GLOB.y = voice + 1;
  fastRecWaitRelease = false;
  recordingStartBeat = 0;
  recordingBeatCount = 0;
  recordingBorderArmed = true;
  pendingStartFastRecord = true;
}

FLASHMEM void appStopFastRecord() {
  pendingStartFastRecord = false;
  if (fastRecordActive) stopFastRecord();
  fastRecWaitRelease = false;
}

FLASHMEM void appExitToDraw() {
  extern bool menuEnteredFromSingleMode;
  if (g_homeApp) toernSetHomeApp(g_homeApp, false);
  if (menuEnteredFromSingleMode && !imageMode) {
    switchMode(&singleMode);
    GLOB.singleMode = true;
  } else {
    switchMode(&draw);
    GLOB.singleMode = false;
  }
}

bool appIsPlaying() {
  return isNowPlaying;
}

void appPlay(bool fromStart) {
  play(fromStart);
}

void appPause() {
  pause(false);
}

FLASHMEM void appSetSongMode(bool enabled) {
  extern bool songModeActive;
  extern int patternMode;
  songModeActive = enabled;
  patternMode = enabled ? 2 : -1;
  saveSingleModeToEEPROM(3, patternMode);
}

void appSetSongStep(int pos0Based, uint8_t pattern) {
  if (pos0Based < 0 || pos0Based >= 64) return;
  SMP.songArrangement[pos0Based] = pattern;
}

uint8_t appGetSongStep(int pos0Based) {
  if (pos0Based < 0 || pos0Based >= 64) return 0;
  return SMP.songArrangement[pos0Based];
}

FLASHMEM void appGenerateSong() {
  stopAutogen();
  generateSong();
}

FLASHMEM bool appToggleAutogen() {
  return toggleAutogen();
}

FLASHMEM void appStopAutogen() {
  stopAutogen();
}

bool appIsAutogenActive() {
  return autogenActive();
}

FLASHMEM void appOpenModeSetting(int settingId) {
  extern void openModeSubmenuSetting(int settingId);
  openModeSubmenuSetting(settingId);
}

// =============================================================================
// Built-in Sequencer / Generator Apps: SONG, AGEN, AUTO
// =============================================================================

#if TOERN_APP_SONG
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

#if TOERN_APP_AGEN
FLASHMEM static void launchAgenApp() {
  appOpenModeSetting(69);
}

ToernApp agenApp = {
  "AGEN",
  "AGEN",
  CRGB(64, 255, 160),
  nullptr,
  APP_FLAG_SHOW_IN_APPS_MENU,
  launchAgenApp,
  nullptr,
  nullptr,
  nullptr,
  nullptr,
  nullptr,
  nullptr,
  nullptr,
  nullptr,
  nullptr,
  nullptr
};
TOERN_REGISTER_APP(agenApp);
#endif

#if TOERN_APP_AUTO
FLASHMEM static void launchAutoApp() {
  appOpenModeSetting(15);
}

ToernApp autoApp = {
  "AUTO",
  "AUTO",
  CRGB(255, 165, 0),
  nullptr,
  APP_FLAG_SHOW_IN_APPS_MENU,
  launchAutoApp,
  nullptr,
  nullptr,
  nullptr,
  nullptr,
  nullptr,
  nullptr,
  nullptr,
  nullptr,
  nullptr,
  nullptr
};
TOERN_REGISTER_APP(autoApp);
#endif
