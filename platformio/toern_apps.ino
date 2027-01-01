// =============================================================================
// Toern App Host, Registry, APPS Launcher & Beginner-Friendly App API
// =============================================================================
// Single dispatch point between Toern core (`toern.ino`) and all registered
// `platformio/apps/<name>/toern_app_*.ino` apps.
// =============================================================================

static constexpr int TOERN_MAX_APPS = 16;
static ToernApp *g_registeredApps[TOERN_MAX_APPS] = {};
static int g_registeredAppCount = 0;
static ToernApp *g_homeApp = nullptr;
static int appsLauncherLastSelection = -2;
static bool appsLauncherEntryHeld = true;
static bool appExitTouchHeld = true;
static uint32_t appExitTouchReadyAt = 0;
static int appsLauncherCount();
static ToernApp *appsLauncherAt(int visibleIdx);

// APPS launcher mode (the single MENU > APPS entry)
Mode appsLauncherMode = {
  "APPS",
  { 0, 0, 0, 0 },
  { 0, 0, 0, TOERN_MAX_APPS - 1 },
  { 0, 0, 0, 0 },
  { 0x000000, 0x000000, 0x000000, 0x007800 }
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

bool toernAppClaimsTouch(int pad) {
  if (pad < 0 || pad > 4) return false;
  for (int i = 0; i < g_registeredAppCount; ++i) {
    const ToernApp *app = g_registeredApps[i];
    if ((app->flags & APP_FLAG_BACKGROUND_SERVICE) && app->onTouchMask &&
        (app->onTouchMask() & (1u << pad))) return true;
  }
  return false;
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
  ToernApp *exiting = toernActiveApp();
  if (!exiting) exiting = g_homeApp;
  for(int visibleIndex=0;visibleIndex<appsLauncherCount();++visibleIndex)
    if(appsLauncherAt(visibleIndex)==exiting)appsLauncherMode.pos[3]=visibleIndex;
  if (g_homeApp) toernSetHomeApp(g_homeApp, false);
  clearAllSubmenus();
  const bool previousDebounce = bypassModeSwitchDebounce;
  bypassModeSwitchDebounce = true;
  switchMode(&appsLauncherMode);
  bypassModeSwitchDebounce = previousDebounce;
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
  if (!active) return false;
  const bool held=appReadTouch(0),wasHeld=appExitTouchHeld;
  appExitTouchHeld=held;
  const bool defaultExit=!(active->flags&APP_FLAG_CUSTOM_TOUCH1);
  if ((active->onTouches || (active->flags&APP_FLAG_OWN_TOUCH_PADS)) &&
      !(active->flags & APP_FLAG_EXCLUSIVE_LOOP)) {
    handleTouchFillChord(false, false);
  }
  if(active->onTouches)active->onTouches();
  if(active!=toernActiveApp())return true;
  if(defaultExit){
    appSyncTouch(0,held);
    if(held&&!wasHeld&&int32_t(millis()-appExitTouchReadyAt)>=0){
      toernExitCurrentAppToMenu();
      return true;
    }
  }
  return active->onTouches || (active->flags&APP_FLAG_OWN_TOUCH_PADS) ||
    (defaultExit&&(held||wasHeld));
}

FLASHMEM void toernAppOnModeSwitch(Mode *previousMode, Mode *nextMode) {
  if (nextMode == &appsLauncherMode && previousMode != nextMode) {
    appsLauncherLastSelection = -2;
    appsLauncherEntryHeld = true;
  }
  ToernApp *prevApp = toernFindAppByMode(previousMode);
  ToernApp *nextApp = toernFindAppByMode(nextMode);
#if TOERN_APP_TUNE
  if (toern_tune::monitorEnabled() &&
      (nextMode == &recordMode || (nextApp && strcmp(nextApp->id, "TUNE") != 0))) {
    toern_tune::stopSession();
  }
#endif
  if(nextApp&&nextApp!=prevApp){
    // Prime debounce, then ignore a pad carried through the mode transition.
    (void)appReadTouch(0);appExitTouchHeld=true;appExitTouchReadyAt=millis()+50;
  }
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
  serviceSettingsBackup();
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

FLASHMEM void toernAppServiceInput() {
  for(int i=0;i<g_registeredAppCount;++i)
    if(g_registeredApps[i]->onInputLoop)g_registeredApps[i]->onInputLoop();
}

// Apps may extend the shared editor without embedding their engines in core UI.
void toernAppServiceEditorLoop() {
  for (int i = 0; i < g_registeredAppCount; ++i)
    if (g_registeredApps[i]->onEditorLoop) g_registeredApps[i]->onEditorLoop();
}
void toernAppDrawEditorOverlays() {
  for (int i = 0; i < g_registeredAppCount; ++i)
    if (g_registeredApps[i]->onEditorDraw) g_registeredApps[i]->onEditorDraw();
}
void toernAppDrawPlayhead(unsigned column, unsigned page, const ToernPlayheadHit *hits, uint8_t count) {
  for (int i = 0; i < g_registeredAppCount; ++i)
    if (g_registeredApps[i]->onPlayheadDraw) g_registeredApps[i]->onPlayheadDraw(column, page, hits, count);
}
void toernAppSettingsLoaded() {
  for (int i = 0; i < g_registeredAppCount; ++i)
    if (g_registeredApps[i]->onSettingsLoaded) g_registeredApps[i]->onSettingsLoaded();
}

bool toernAppCapturePreferences(toern_app_preferences::Store &store) {
  uint8_t bytes[toern_app_preferences::maxPayload];bool changed=false;
  for(int i=0;i<g_registeredAppCount;++i){
    const ToernApp *app=g_registeredApps[i];const auto *prefs=app->preferences;
    if(!prefs||!prefs->save||!prefs->size||prefs->size>sizeof(bytes))continue;
    memset(bytes,0,prefs->size);prefs->save(bytes);
    changed|=store.put(app->id,prefs->version,bytes,prefs->size);
  }
  return changed;
}
void toernAppRestorePreferences(const toern_app_preferences::Store &store) {
  for(int i=0;i<g_registeredAppCount;++i){
    const auto *app=g_registeredApps[i];const auto *prefs=app->preferences;
    if(prefs&&prefs->load)prefs->load(store.get(app->id,prefs->version,prefs->size));
  }
}
void toernAppPreferencesReady() {
  for(int i=0;i<g_registeredAppCount;++i){
    const auto *prefs=g_registeredApps[i]->preferences;if(prefs&&prefs->ready)prefs->ready();
  }
}
bool toernAppPreferencesBusy() {
  for(int i=0;i<g_registeredAppCount;++i){
    const auto *prefs=g_registeredApps[i]->preferences;if(prefs&&prefs->busy&&prefs->busy())return true;
  }
  return false;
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
  for (int i = 0; i < g_registeredAppCount; i++) {
    ToernApp *app=g_registeredApps[i];
    if(!(app->flags&APP_FLAG_SHOW_IN_APPS_MENU))continue;
    int rank=0;
    for(int other=0;other<g_registeredAppCount;++other){
      const auto *candidate=g_registeredApps[other];
      if(!(candidate->flags&APP_FLAG_SHOW_IN_APPS_MENU))continue;
      if(candidate->menuOrder<app->menuOrder ||
          (candidate->menuOrder==app->menuOrder&&other<i))++rank;
    }
    if(rank==visibleIdx)return app;
  }
  return nullptr;
}

FLASHMEM void showAppsLauncher() {
  const int count = appsLauncherCount();
  const unsigned maximum = count > 0 ? (unsigned)(count - 1) : 0;
  if (appsLauncherMode.maxValues[3] != maximum) {
    appsLauncherMode.maxValues[3] = maximum;
    Encoder[3].writeMax((int32_t)maximum);
  }
  const int sel = count > 0 ? constrain((int)appsLauncherMode.pos[3], 0, count - 1) : -1;
  if (sel >= 0 && appsLauncherMode.pos[3] != (unsigned)sel) appSetEncoder(3, sel);
  if (sel == appsLauncherLastSelection) return;
  appsLauncherLastSelection = sel;
  FastLEDclear();
  ToernApp *app = sel >= 0 ? appsLauncherAt(sel) : nullptr;
  const CRGB color = app ? app->accentColor : UI_RED;
  drawText(app ? (app->menuLabel ? app->menuLabel : app->id) : "NONE", 2, 10, color);
  const int startX = max(1, (int)maxX - count + 1);
  for (int i = 0; i < count; ++i)
    light(startX + i, maxY, i == sel ? color : CRGB(24, 24, 24));
  // One control, as on other menu entries: turn/select, short press/launch,
  // long press/back. Inactive encoder rings are explicitly dark.
  for (int enc = 0; enc < 3; ++enc) Encoder[enc].writeRGBCode(0);
  drawIndicator('L', 'G', 4, false, true, 120);
  FastLEDshow();
}

FLASHMEM void handleAppsLauncherButtons(const uint8_t states[NUM_ENCODERS]) {
  if (appsLauncherEntryHeld) {
    bool held = false;
    for (int enc = 0; enc < NUM_ENCODERS; ++enc)
      held |= appButtonHeld(enc) || states[enc] != 0;
    if (!held) appsLauncherEntryHeld = false;
    return;
  }
  if (states[3] == 2) { appOpenMainMenu(); return; }
  if (states[3] != 1) return;
  const int count = appsLauncherCount();
  if (count <= 0) { appOpenMainMenu(); return; }
  const int sel = constrain((int)appsLauncherMode.pos[3], 0, count - 1);
  toernLaunchApp(appsLauncherAt(sel));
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
  return readDebouncedTouchRaw(pad);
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

void appTriggerVoice(int voice, int pitch, int velocity) {
  if (voice < 1 || voice > 14) return;
  noteUserActivity();
  triggerVoiceAudition(voice, pitch, constrain(velocity, 1, 127));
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
FLASHMEM void appExitToApps() {
  toernExitCurrentAppToMenu();
}

FLASHMEM void appStartFastRecord(int voice) {
  if (voiceSaving(voice)) return;
  if (isRecording || fastRecordActive || pendingStartFastRecord || countInActive || countInPending) return;
  if (voice < 1 || voice > 8) return;
  GLOB.currentChannel = voice;
  GLOB.y = voice + 1;
  fastRecWaitRelease = false;
  recordingStartBeat = 0;
  recordingBeatCount = 0;
  recordingBorderArmed = true;
  armedFastVoice = voice;
  pendingStartFastRecord = true;
}

FLASHMEM void appStopFastRecord() {
  if (fastRecordActive) stopFastRecord();
  else cancelFastArm();
  fastRecWaitRelease = false;
}

FLASHMEM bool appStartScratchRecord() {
#if TOERN_APP_FIREWORK
  return startScratchChopRecord();
#else
  return false;
#endif
}
FLASHMEM bool appScratchRecordActive() {
#if TOERN_APP_FIREWORK
  return scratchChopRecordActive();
#else
  return false;
#endif
}
FLASHMEM bool appScratchRecordReady() {
#if TOERN_APP_FIREWORK
  return scratchChopRecordReady();
#else
  return false;
#endif
}
FLASHMEM void appStopScratchRecord() {
#if TOERN_APP_FIREWORK
  stopScratchChopRecord();
#endif
}
FLASHMEM void appCancelScratchRecord() {
#if TOERN_APP_FIREWORK
  cancelScratchChopRecord();
#endif
}
FLASHMEM int appChopScratchToVoices() {
#if TOERN_APP_FIREWORK
  return chopScratchRecordToVoices();
#else
  return 0;
#endif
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

void appSetEncoderRange(int enc, int minimum, int maximum, int value) {
  if (!currentMode || enc < 0 || enc >= NUM_ENCODERS || minimum < 0 || maximum < minimum) return;
  currentMode->minValues[enc]=minimum;
  currentMode->maxValues[enc]=maximum;
  Encoder[enc].writeMin((int32_t)minimum);
  Encoder[enc].writeMax((int32_t)maximum);
  appSetEncoder(enc,value);
}
bool appButtonHeld(int enc) { return enc >= 0 && enc < NUM_ENCODERS && isPressed[enc]; }
bool appButtonWas(int enc, uint8_t state) { return enc >= 0 && enc < NUM_ENCODERS && oldButtons[enc] == state; }
void appSyncTouch(int pad, bool held) { if (pad >= 0 && pad < 4) touchState[pad]=lastTouchState[pad]=held; }
void appNoteActivity() { noteUserActivity(); }
FLASHMEM void appPrepareStandaloneAudio() {
  pause(true);
  allOff();
  for(int ch=1;ch<=8;++ch)samplePolyNoteOffAll(ch);
  releaseAllPolySynthVoices();
  stopSynthChannel(13);stopSynthChannel(14);
  subpatternSelector=subpatternReady=false;
  pulseClockForceIdle();waitForFourBars=false;
  stopSdPreviewForSdAccess();
}

static AudioConnection appStereoConnections[4];
static AudioStream *appStereoSource=nullptr;
FLASHMEM bool appConnectStereoOutput(AudioStream &source) {
  if(appStereoSource==&source)return true;
  if(appStereoSource)return false;
  toern_audio::StateGuard guard;
  const bool connected=appStereoConnections[0].connect(source,0,mixer_stereoR,3)==0
    &&appStereoConnections[1].connect(source,1,mixer_stereoL,3)==0
    &&appStereoConnections[2].connect(source,0,usbMixR,3)==0
    &&appStereoConnections[3].connect(source,1,usbMixL,3)==0;
  if(!connected){for(auto &connection:appStereoConnections)connection.disconnect();return false;}
  appStereoSource=&source;return true;
}
FLASHMEM void appDisconnectStereoOutput(AudioStream &source) {
  if(appStereoSource!=&source)return;
  toern_audio::StateGuard guard;
  for(auto &connection:appStereoConnections)connection.disconnect();
  appStereoSource=nullptr;
}
void appDrawIndicator(char size, char color, int encoderNumber) { drawIndicator(size,color,encoderNumber); }
void appIndicatorPositions(int encoderNumber, int &x1, int &x2, int &x3) { getIndicatorXPositions(encoderNumber,x1,x2,x3); }
int appGlyphWidth(unsigned char character) { return character>=32&&character<=126?alphabet[character-32][0]:3; }
uint8_t appGlyphColumn(unsigned char character, int column) {
  return character>=32&&character<=126&&column>=0&&column<appGlyphWidth(character)?alphabet[character-32][column+1]:0;
}
void appDisableHome() { if(g_homeApp)toernSetHomeApp(g_homeApp,false); }

ToernPatternAccess &appPattern() {
  static ToernPatternAccess access={note,GLOB.edit,GLOB.page,GLOB.x,beat,beatForUI,loopCount,editpage};
  return access;
}
unsigned appPatternWidth() { return maxX; }
float appBpm() { return SMP.bpm; }
bool appCanPerform() { return !childLockEnabled&&!imageMode&&!toernAppPausesSequencer()&&!fastRecordActive&&!isRecording; }
bool appInPatternEditor() { return currentMode==&draw||currentMode==&singleMode; }
bool appMuteNext() { return muteNext; }
void appClearPaint() { paintMode=unpaintMode=false; }
void appSyncEditorCursor() {
  if(!appInPatternEditor())return;
  appSetEncoder(3,GLOB.x);
  syncCtrlPageEncoder(GLOB.edit);
}
void appRequestRedraw() { menuRequestFullRedraw(); }
void appShowFailure() { showSaveFailureAnimation(false); }
void appUpdatePatternLength() { updateLastPage(); }
void appProtectPatternEdit(bool protect) { preventPaintUnpaint=protect; }
bool appPageMutesEnabled() { return pageMixActive(); }
void appCopyPageMutes(int fromPage,int toPage) { copyPageMutes(fromPage,toPage); }
int appSynthTranspose(int voice) { return voice==11?12*((int)octave[0]-4)+transpose:0; }
bool appVoiceDisabled(int voice) { return isChildVoiceDisabled(voice); }
bool appVoiceMuted(int voice,bool forEditor) { return forEditor?getMuteStateForUI(voice):getMuteState(voice); }
bool appVoiceFaderMuted(int voice) { return isNeoSliderControlledChannel(voice)&&neoSliderInMuteDz[voice-1]; }
void appSetControlVolume(int voice,int volume,int previousVolume) { applyChannelControlVolume(voice,volume,previousVolume); }
void appStopVoiceAudio(int voice) { stopMutedVoiceAudio(voice); }
ToernVoiceLevel appGetVoiceLevel(int voice) {
  if(voice<0||voice>=16)return {};
  return {SMP.channelVol[voice],SMP.mute[voice],lastChannelVolBeforeMute[voice],voice<=8?sampleVolOnReader[voice]:false};
}
void appRestoreVoiceLevel(int voice,const ToernVoiceLevel &level) {
  if(voice<1||voice>14)return;
  SMP.channelVol[voice]=level.volume;SMP.mute[voice]=level.mute;
  lastChannelVolBeforeMute[voice]=level.lastVolume;
  if(voice<=8)sampleVolOnReader[voice]=level.volumeOnReader;
  applyVoiceAmpGainFromVol(voice,level.volume);
  if(voice<=8)applyPlayAmplitude(voice,(isNeoSliderControlledChannel(voice)?playAmpForVoice(voice):sampleTriggerAmp[voice])*sampleChannelVolScale(voice));
  if(getMuteState(voice))stopMutedVoiceAudio(voice);
}
int appGetVoiceVolume(int voice) { return voice>=1&&voice<=14?SMP.channelVol[voice]:0; }
int appGetEditVoiceVolume(int voice) { return channelEditVolume(voice); }
void appSetEditVoiceVolume(int voice, int volume) { applyChannelEditVolume(voice, volume); }
int appGetVoiceFilter(int voice,int filterType) { return voice>=1&&voice<=14&&filterType>=0&&filterType<maxFilters?SMP.filter_settings[voice][filterType]:0; }
void appSelectVoice(int voice) { if(voice>=1&&voice<=14){GLOB.currentChannel=voice;GLOB.y=voice+1;} }
int appVoicePitchRow(int voice) { return basePitchRowForChannel(voice); }
CRGB appVoiceColor(int voice) { return voice>=0&&voice<15?col[voice]:CRGB::Black; }
void appCancelTransportStart() { pendingStartOnBar=waitForFourBars=false; }
bool appSongModeActive() { return songModeActive; }
int appSongPosition() { return currentSongPosition; }
float appMarqueePosition() { return marqueePos; }

bool appButtonsMatch(const uint8_t states[4],uint8_t a,uint8_t b,uint8_t c,uint8_t d) { return match_buttons(states,a,b,c,d); }

// App modules compile independently from apps/**/app.cpp and self-register.

// Shared grid audition and image-editor policy; app screens live in apps/.
void appTriggerGridNote(unsigned step, unsigned row, bool allowMuted) {
  if (step < 1 || step > APP_PATTERN_STEPS || row < 1 || row > APP_PATTERN_ROWS) return;
  triggerGridNote(step, row, allowMuted);
}
bool appImageModeEnabled() { return imageMode; }
void appSetImageMode(bool enabled) {
  imageMode = TOERN_APP_IMG && enabled;
  saveSingleModeToEEPROM(48, imageMode ? 1 : 0);
  if (imageMode) enforceImageModeConstraints();
}

#if TOERN_APP_TUNE
#include "apps/tune/host.h"
#endif
#if TOERN_APP_SCRIBE
#include "apps/scribe/host.h"
#endif

#if TOERN_APP_LOOPER
FLASHMEM bool looperConnect(AudioStream& stream, const unsigned char voices[4]) {
  static AudioConnection connections[7];
  for(auto &c:connections)c.disconnect();
  for(int ch=1;ch<=8;++ch)markLooperTap(ch,false);
  if(connections[0].connect(recInputHpfMix,0,stream,0))return false;
  for(unsigned i=0;i<4;++i){
    if(!voices[i])continue;
    auto* sum=samplePolySums[voices[i]];
    if(connections[i+1].connect(stream,i,*sum,3))return false;
    markLooperTap(voices[i],true);
  }
  if(connections[6].connect(stream,5,mixersynth_end,1))return false;
  mixersynth_end.gain(1,1);
  return true;
}
void looperPreparePattern(){
  if(note.bank){
    for(uint8_t ch=5;ch<=8;++ch)noteBankEraseChannel(*note.bank,ch);
    return;
  }
  for(unsigned x=1;x<=APP_PATTERN_STEPS;++x)
    for(unsigned y=1;y<=APP_PATTERN_ROWS;++y)
      if(note[x][y].channel>=5 && note[x][y].channel<=8)note[x][y]=Note{};
}
void looperPatternVoices(const unsigned char voices[4],const bool active[4]){
  for(unsigned i=0;i<4;++i){
    const unsigned ch=voices[i];
    if(ch && getMuteState(ch)==active[i])setMuteState(ch,!active[i]);
  }
}
unsigned looperGridSpan(){return std::max(1u,lastPage)*maxX;}
bool looperExtendGrid(unsigned steps){
  if(steps>unsigned(effectivePageCount())*maxX)return false;
  loopLength=std::max(1u,(steps+maxX-1)/maxX);
  return true;
}
FLASHMEM bool looperRecallSession(unsigned slot, bool reloadPattern) {
  if(samplePackID!=slot)loadSamplePack(slot,false,false);
  char path[64];
  if((reloadPattern || loadedPatternFile()!=slot) && toern_pattern_slots::resolve(path,sizeof(path),slot,0,
       [](const char* file){return SD.exists(file);}))loadPattern(false,slot);
  return samplePackID==slot;
}
FLASHMEM void looperOpenDraw() {
  appDisableHome();
  const bool previous = bypassModeSwitchDebounce;
  bypassModeSwitchDebounce = true;
  switchMode(&draw);
  bypassModeSwitchDebounce = previous;
  GLOB.singleMode=false;
}
#endif
