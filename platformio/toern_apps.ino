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
  if(ctrlMode==0)appSetEncoder(1,GLOB.edit);
}
void appRequestRedraw() { menuRequestFullRedraw(); }
void appShowFailure() { showSaveFailureAnimation(false); }
void appUpdatePatternLength() { updateLastPage(); }
void appProtectPatternEdit(bool protect) { preventPaintUnpaint=protect; }
bool appPageMutesEnabled() { return SMP_PATTERN_MODE; }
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
