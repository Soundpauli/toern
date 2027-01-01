// Shared controller operations; hardware mapping and visual feedback live in apps.
static volatile bool controllerMuteAllLatched=false;
static const ToernController *g_controller=nullptr;
bool appRegisterController(const ToernController *controller) {
  if(!controller||(g_controller&&g_controller!=controller))return false;
  g_controller=controller;return true;
}
void appControllerBegin(){if(g_controller&&g_controller->begin)g_controller->begin();}
void appControllerNoteFlash(unsigned channel){if(g_controller&&g_controller->noteFlash)g_controller->noteFlash(channel);}
void appControllerStateChanged(){if(g_controller&&g_controller->stateChanged)g_controller->stateChanged();}
void appControllerPageCopied(uint8_t sourceSlot,unsigned sourcePage,uint8_t targetSlot,unsigned targetPage){if(g_controller&&g_controller->pageCopied)g_controller->pageCopied(sourceSlot,sourcePage,targetSlot,targetPage);}
bool appControllerKeysViewActive(){return g_controller&&g_controller->keysViewActive&&g_controller->keysViewActive();}
void appDrawControllerOverlay(){if(g_controller&&g_controller->drawOverlay)g_controller->drawOverlay();}

bool appControllerGetChildLock() { return childLockEnabled; }
uint32_t appControllerGetVoiceColor(unsigned ch) {
  if (ch < 1 || ch > 8) return 0;
  const CRGB &c = col[ch];
  return ((uint32_t)c.r << 16) | ((uint32_t)c.g << 8) | c.b;
}
unsigned appControllerGetCurrentChannel() { return GLOB.currentChannel; }
void appControllerSelectVoice(unsigned ch) {
  if (ch < 1 || ch > 8) return;
  GLOB.currentChannel = ch;
  GLOB.y = ch + 1;
}
void appControllerNudgeVoice(int dy) {
  if (dy == 0 || childLockEnabled || toernAppPausesSequencer()) return;
  // Sample 1–8 plus synths; no wrap (stop at ends).
  static const int kCh[] = {1, 2, 3, 4, 5, 6, 7, 8, 11, 13, 14};
  const int n = (int)(sizeof(kCh) / sizeof(kCh[0]));
  int idx = 0;
  for (int i = 0; i < n; i++) {
    if (kCh[i] == (int)GLOB.currentChannel) {
      idx = i;
      break;
    }
  }
  int next = idx + dy;
  while (next >= 0 && next < n && isChildVoiceDisabled(kCh[next])) next += dy;
  if (next < 0 || next >= n) return;  // no round-robin
  const int ch = kCh[next];
  GLOB.currentChannel = (unsigned int)ch;
  const int home = basePitchRowForChannel(ch);
  if (home > 0) {
    GLOB.y = (unsigned int)home;
  }
  if (currentMode == &draw || currentMode == &singleMode) {
    currentMode->pos[0] = GLOB.y;
    applyDrawSingleYEncoderLimits();
  }
}
bool appControllerSliderOwnsChannel(unsigned ch) {
  // Fader is master only while away from the bottom stop. Parked/muted via
  // exttouch → Launchpad may take over volume and mute.
  if (!isNeoSliderControlledChannel((int)ch)) return false;
  return !neoSliderInMuteDz[ch - 1];
}
unsigned appControllerGetChannelVolume(unsigned ch) {
  if (ch >= maxY) return 0;
  // Exttouch faders (or Launchpad override) own live level for voices 1–4.
  if (isNeoSliderControlledChannel((int)ch) && neoSliderLastVol[ch - 1] >= 0) {
    return (unsigned)constrain(neoSliderLastVol[ch - 1], 0, 16);
  }
  return (unsigned)editVoiceVolume(ch);
}
void appControllerSetChannelVolume(unsigned ch, int vol) {
  if (ch < 1 || ch > 8) return;
  // Fader mid-travel: ignore pad writes. Parked at bottom: Launchpad is master.
  if (appControllerSliderOwnsChannel(ch)) return;
  vol = constrain(vol, 0, 16);
  if (SMP_PATTERN_MODE && !appPerformanceActive() && !isNeoSliderControlledChannel(ch)) {
    editPatternVolume(ch, vol);
    return;
  }
  SMP.channelVol[ch] = (unsigned int)vol;
  if (ch < maxY) lastChannelVolBeforeMute[ch] = (uint8_t)vol;
  if (isNeoSliderControlledChannel((int)ch)) {
    const int i = (int)ch - 1;
    neoSliderControllerOverride[i] = true;
    neoSliderLastVol[i] = vol;
    neoSliderLedVolWanted[i] = vol;
    neoSliderVelScale[i] = (float)vol / 16.0f;
    if (vol > 0) {
      setMuteState((int)ch, false);
      SMP.mute[ch] = 0u;
      applyPlayAmplitude((int)ch, neoSliderLastVelNorm[i] * neoSliderVelScale[i]);
    } else {
      setMuteState((int)ch, true);
      SMP.mute[ch] = 1u;
      applyPlayAmplitude((int)ch, 0.0f);
    }
  }
  applyVoiceAmpGainFromVol((int)ch, vol);
}
#if TOERN_APP_MIDIMAP
static volatile bool mixerRecHeld = false;

FLASHMEM void appMixerSetVolume(unsigned ch, int volume) {
  if (ch < 1 || ch > 8 || isChildVoiceDisabled(ch) || appControllerSliderOwnsChannel(ch)) return;
  volume = constrain(volume, 0, 16);
  const bool wasMuted = getMuteStateForUI(ch);
  const int oldVolume = appControllerGetChannelVolume(ch);
  if (isNeoSliderControlledChannel(ch)) {
    const unsigned i = ch - 1;
    neoSliderControllerOverride[i] = true;
    neoSliderLastVol[i] = neoSliderLedVolWanted[i] = volume;
    neoSliderVelScale[i] = 1.0f;  // The reader applies the mixer's volume once.
    applyPatternVolume(ch, volume);
  } else if (SMP_PATTERN_MODE && !appPerformanceActive()) {
    if (editVoiceVolume(ch) != volume) writePatternVolume(ch, volume, false);
  } else if (SMP.channelVol[ch] != (unsigned)volume) {
    applyPatternVolume(ch, volume);
  }
  if (!childLockEnabled && !appControllerMuteAllActive() && wasMuted != (volume == 0))
    setMuteState(ch, volume == 0);
  if (oldVolume != volume || wasMuted != (volume == 0))
    appMixerShowFader(ch, volume);
}

FLASHMEM void appMixerToggleMute(unsigned ch) {
  if (ch < 1 || ch > 8 || childLockEnabled || appControllerMuteAllActive()) return;
  const bool muted = getMuteStateForUI(ch);
  if (muted && isNeoSliderControlledChannel(ch) && neoSliderInMuteDz[ch - 1])
    neoSliderControllerOverride[ch - 1] = true;
  setMuteState(ch, !muted);
}

static void stepFilterPage(int delta);

static bool mixerCanNavigate() {
  return !toernAppPausesSequencer() && !fastRecordActive && !isRecording;
}

FLASHMEM unsigned appMixerSingleVoice() {
  return currentMode == &singleMode && GLOB.currentChannel >= 1 && GLOB.currentChannel <= 8
      ? GLOB.currentChannel : 0;
}

FLASHMEM void appMixerToggleSingleVoice(unsigned ch) {
  if (ch < 1 || ch > 8 || childLockEnabled || !mixerCanNavigate()) return;
  Mode *target = appMixerSingleVoice() == ch ? &draw : &singleMode;
  const unsigned previousVoice = GLOB.currentChannel;
  const unsigned previousRow = GLOB.y;
  appControllerSelectVoice(ch);
  target->pos[0] = GLOB.y;
  if (currentMode == &menu) exitActiveSubmenuToParentPage();
  if (currentMode != target) switchMode(target);
  if (currentMode != target) {
    GLOB.currentChannel = previousVoice;
    GLOB.y = previousRow;
    return;
  }
  GLOB.singleMode = target == &singleMode;
  applyDrawSingleYEncoderLimits();
  invalidateGridEncoderFeedback();
}

FLASHMEM bool appMixerTurnEncoder(unsigned encoder, int delta) {
  if (encoder < 1 || encoder > 8 || !mixerCanNavigate()) return false;
  if (currentMode == &filterMode || currentMode == &menu) {
    if (encoder < 4) return false;
    if (encoder == 4 && currentMode == &filterMode) {
      stepFilterPage(delta);
      return true;
    }
    appMixerQueueEncoderTurn(encoder == 4 ? 3 : encoder - 5, delta);
    return true;
  }
  if (!isChildVoiceDisabled(encoder)) turnVoiceFastFilter(encoder, delta);
  return false;
}

FLASHMEM bool appMixerMoveCursor(int dx, int dy) {
  if (!mixerCanNavigate()) return false;
  if (appControllerInDrawMode()) appControllerNudgeCursor(dx, dy);
  else if (currentMode == &filterMode && dx) stepFilterPage(dx);
  else if (currentMode == &menu && dy) appMixerQueueEncoderTurn(3, -dy);
  else return false;
  return true;
}

FLASHMEM void appMixerOpenVoiceFilter(unsigned ch) {
  if (ch < 1 || ch > 8 || childLockEnabled || !mixerCanNavigate()) return;
  static Mode *returnMode = &draw;
  if (currentMode == &filterMode && GLOB.currentChannel == ch) {
    switchMode(returnMode);
    if (currentMode == returnMode) GLOB.singleMode = returnMode == &singleMode;
    return;
  }
  if (currentMode != &filterMode) returnMode = currentMode == &singleMode ? &singleMode : &draw;
  const unsigned previousVoice = GLOB.currentChannel;
  const unsigned previousRow = GLOB.y;
  if (currentMode == &filterMode) {
    // Rebind the controls before the next filter scan can commit stale values.
    GLOB.currentChannel = ch;
    GLOB.y = ch + 1;
    initSliders(filterPage[ch], ch);
    updateFilterEncoderColors();
    return;
  }
  appOpenFilterScreen(ch);
  if (currentMode != &filterMode) {
    GLOB.currentChannel = previousVoice;
    GLOB.y = previousRow;
  }
}

FLASHMEM unsigned appMixerFilterVoice() {
  return currentMode == &filterMode ? GLOB.currentChannel : 0;
}

FLASHMEM void appMixerOpenMenu() {
  if (currentMode == &menu || childLockEnabled || !mixerCanNavigate()) return;
  extern bool menuEnteredFromSingleMode;
  menuEnteredFromSingleMode = currentMode == &singleMode;
  switchMode(&menu);
}

FLASHMEM bool appMixerMenuOpen() { return currentMode == &menu; }

FLASHMEM void appMixerBackToDraw() {
  if (currentMode == &draw || !mixerCanNavigate()) return;
  if (currentMode == &menu) exitActiveSubmenuToParentPage();
  switchMode(&draw);
}

FLASHMEM void appMixerConfirmMenu() {
  if (currentMode != &menu || !mixerCanNavigate()) return;
  // A short E4 press goes through the stock menu's button dispatcher.
  appInjectPanelButtons(1u << 3);
  appInjectPanelButtons(0);
}

FLASHMEM void appMixerSetRecordHeld(bool held) {
  mixerRecHeld = held && appControllerInDrawMode();
}

bool appMixerRecHeld() { return mixerRecHeld; }
FLASHMEM bool appMixerRecording() { return fastRecordActive || isRecording; }
#endif

bool appControllerGetMuted(unsigned ch) { return getMuteStateForUI((int)ch); }
void appControllerSetMuted(unsigned ch, bool muted) {
  if (ch < 1 || ch > 8) {
    setMuteState((int)ch, muted);
    return;
  }
  // Mid-travel fader owns mute; parked bottom (or no fader) → Launchpad may toggle.
  if (!SMP_PATTERN_MODE && appControllerSliderOwnsChannel(ch)) return;

  const bool slider = isNeoSliderControlledChannel((int)ch);
  if(SMP_PATTERN_MODE){
    // P-MODE mute is a note gate, never a write to the shared live fader gain.
    if(slider){
      const int i=(int)ch-1;
      if(neoSliderInMuteDz[i])neoSliderControllerOverride[i]=true;
      if(!muted&&neoSliderLastVol[i]<=0){
        int restore=(int)SMP.channelVol[ch];
        if(restore<=0)restore=lastChannelVolBeforeMute[ch];
        if(restore<=0)restore=DEFAULT_CHANNEL_VOLUME;
        restore=constrain(restore,1,16);
        SMP.channelVol[ch]=restore;lastChannelVolBeforeMute[ch]=restore;
        neoSliderLastVol[i]=neoSliderLedVolWanted[i]=restore;
        neoSliderVelScale[i]=(float)restore/16.0f;
        applyPlayAmplitude((int)ch,neoSliderLastVelNorm[i]*neoSliderVelScale[i]);
        applyVoiceAmpGainFromVol((int)ch,restore);
      }
    }
    setMuteState((int)ch,muted);
    return;
  }
  if (muted) {
    // Store live level before silencing so unmute can restore it.
    int cur = 0;
    if (slider && neoSliderLastVol[ch - 1] > 0) cur = neoSliderLastVol[ch - 1];
    else cur = constrain((int)SMP.channelVol[ch], 0, 16);
    if (cur > 0) lastChannelVolBeforeMute[ch] = (uint8_t)cur;

    if (slider) {
      const int i = (int)ch - 1;
      neoSliderControllerOverride[i] = true;
      neoSliderVelScale[i] = 0.0f;
      neoSliderLastVol[i] = 0;
      neoSliderLedVolWanted[i] = 0;
      applyPlayAmplitude((int)ch, 0.0f);
    }
    setMuteState((int)ch, true);
    return;
  }

  // Unmute: restore the volume saved on the previous mute.
  int restore = (int)lastChannelVolBeforeMute[ch];
  if (restore <= 0) restore = DEFAULT_CHANNEL_VOLUME;
  restore = constrain(restore, 1, 16);
  SMP.channelVol[ch] = (unsigned int)restore;
  lastChannelVolBeforeMute[ch] = (uint8_t)restore;
  if (slider) {
    const int i = (int)ch - 1;
    neoSliderControllerOverride[i] = true;
    neoSliderLastVol[i] = restore;
    neoSliderLedVolWanted[i] = restore;
    neoSliderVelScale[i] = (float)restore / 16.0f;
    applyPlayAmplitude((int)ch, neoSliderLastVelNorm[i] * neoSliderVelScale[i]);
  }
  applyVoiceAmpGainFromVol((int)ch, restore);
  setMuteState((int)ch, false);
}
void appControllerApplySoloMute(unsigned ch, bool muted) {
  // Solo must never clobber NeoSlider / Launchpad override volume.
  if (ch < 1 || ch >= maxY) return;
  if (isNeoSliderControlledChannel((int)ch) && neoSliderInMuteDz[ch - 1] && !muted) {
    // Soloing a parked voice: allow audio without clearing the parked fader.
    neoSliderControllerOverride[ch - 1] = true;
  }
  setMuteState((int)ch, muted);
}
bool appControllerIsPlaying() { return isNowPlaying; }


bool appControllerMuteAllActive() { return controllerMuteAllLatched; }
bool appControllerInDrawMode() {
  return currentMode == &draw || currentMode == &singleMode;
}
bool appControllerIsSingleMode() {
  return currentMode == &singleMode || GLOB.singleMode;
}
void appControllerEnterDrawMode() {
  if (toernAppPausesSequencer()) return;
  if (currentMode == &draw || currentMode == &singleMode) return;
  switchMode(&draw);
}
void appControllerToggleSingleMode() {
  if (toernAppPausesSequencer() || childLockEnabled) return;
  if (currentMode == &singleMode) {
    GLOB.singleMode = false;
    switchMode(&draw);
  } else {
    switchMode(&singleMode);
    GLOB.singleMode = true;
  }
}
void appControllerNudgeCursor(int dx, int dy) {
  if (toernAppPausesSequencer() || childLockEnabled) return;
  if (currentMode != &draw && currentMode != &singleMode) {
    appControllerEnterDrawMode();
    if (currentMode != &draw && currentMode != &singleMode) return;
  }
  const int xmax = childLockEnabled ? (int)maxX : (int)MAX_STEPS;
  int nx = (int)GLOB.x + dx;
  int ny = (int)GLOB.y + dy;
  if (nx < 1) nx = 1;
  else if (nx > xmax) nx = xmax;
  if (ny < 1) ny = 1;
  else if (ny > (int)maxY) ny = maxY;
  GLOB.x = (unsigned int)nx;
  GLOB.y = (unsigned int)ny;
  currentMode->pos[3] = GLOB.x;
  currentMode->pos[0] = GLOB.y;
  Encoder[3].writeCounter((int32_t)GLOB.x);
  applyDrawSingleYEncoderLimits();
  // Keep edit page in sync when the cursor crosses a page boundary.
  if (maxX > 0) {
    const int page = ((int)GLOB.x - 1) / (int)maxX + 1;
    if (page >= 1 && page != editpage) {
      editpage = page;
      GLOB.edit = (unsigned int)page;
      syncCtrlPageEncoder((unsigned)page);
    }
  }
}
unsigned appControllerPageStepCount() { return maxX > 0 ? maxX : 16; }
unsigned appControllerEditPage() {
  return editpage >= 1 ? (unsigned)editpage : 1u;
}
unsigned appControllerPageCount() {
  int n = encoderPageMax();
  return n > 0 ? (unsigned)n : 1u;
}
unsigned appControllerKeysPageCount() {
  if (childLockEnabled) return 1u;
  int maxPg = effectivePageCount();
  return maxPg > 0 ? (unsigned)maxPg : 1u;
}
void appControllerSetEditPage(unsigned page) {
  int maxPg = childLockEnabled ? 1 : effectivePageCount();
  if (maxPg < 1) maxPg = 1;
  int p = constrain((int)page, 1, maxPg);
  editpage = p;
  GLOB.edit = (unsigned int)p;
  showPageSelectionOverlay();
  if (patternMode == 3) {
    if (isNowPlaying) {
      pendingPage = (GLOB.edit != GLOB.page) ? GLOB.edit : 0;
    } else {
      GLOB.page = (unsigned int)p;
      if (maxX > 0) beat = beatForUI = (unsigned int)(p - 1) * maxX + 1u;
      pendingPage = 0;
    }
  } else if (SMP_PATTERN_MODE) {
    // setMuteState already writes the addressed page. Do not copy the newly
    // selected/playing page's mutes back into the outgoing edit page.
    if (!isNowPlaying) {
      GLOB.page = (unsigned int)p;
      if (maxX > 0) beat = beatForUI = (unsigned int)(p - 1) * maxX + 1u;
    }
    pendingPage = 0;
  } else {
    if (!isNowPlaying) {
      GLOB.page = (unsigned int)p;
      if (maxX > 0) beat = beatForUI = (unsigned int)(p - 1) * maxX + 1u;
    }
    pendingPage = 0;
  }
  if ((currentMode == &draw || currentMode == &singleMode) && ctrlPageEncoder() >= 0
      && !gridGainOwnsPage(gridTurnsForMode())) {
    int encMax = max(encoderPageMax(), p);
    Encoder[ctrlPageEncoder()].writeMax((int32_t)encMax);
    syncCtrlPageEncoder((unsigned)p);
  }
  // Keep cursor on this page (preserve local column when possible).
  if (maxX > 0) {
    int local = ((int)GLOB.x - 1) % (int)maxX;
    if (local < 0) local = 0;
    GLOB.x = (unsigned int)((p - 1) * (int)maxX + local + 1);
    if (currentMode == &draw || currentMode == &singleMode) {
      currentMode->pos[3] = GLOB.x;
      Encoder[3].writeCounter((int32_t)GLOB.x);
    }
  }
  if (voiceMode && !songModeActive) {
    int ch = (int)GLOB.currentChannel;
    if (ch >= 0 && ch < 16 && p >= 1 && p <= 255) {
      voiceEditPage[ch] = (uint8_t)p;
      voiceCuePage(ch, p);
    }
  }
  appControllerStateChanged();
}
void appControllerFocusGridCell(unsigned step, unsigned row) {
  if (step < 1 || row < 1) return;
  GLOB.x = step;
  GLOB.y = row;
  if (currentMode == &draw || currentMode == &singleMode) {
    currentMode->pos[3] = GLOB.x;
    currentMode->pos[0] = GLOB.y;
    Encoder[3].writeCounter((int32_t)GLOB.x);
    applyDrawSingleYEncoderLimits();
  }
}
unsigned appControllerCursorStep() { return GLOB.x; }
unsigned appControllerCursorRow() { return GLOB.y; }
unsigned appControllerPlayheadStep() {
  return isNowPlaying ? beatForUI : 0u;
}
unsigned appControllerPlayheadPage() {
  if (!isNowPlaying || maxX < 1) return appControllerEditPage();
  const unsigned bf = beatForUI > 0 ? beatForUI : 1u;
  return ((bf - 1) / maxX) + 1u;
}
uint8_t appControllerNoteChannelAt(unsigned step, unsigned row) {
  if (step < 1 || step >= maxlen || row < 1 || row > maxY) return 0;
  if (note.bank) {
    Note focused{};
    if (noteBankVoice(*note.bank, (uint16_t)step, (uint8_t)row, (uint8_t)GLOB.currentChannel, focused)) return focused.channel;
    return noteBankCell(*note.bank, (uint16_t)step, (uint8_t)row, noteDisplayFocus).channel;
  }
  return note[step][row].channel;
}
void appControllerToggleNoteAt(unsigned step, unsigned row) {
  if (toernAppPausesSequencer() || childLockEnabled || imageMode) return;
  if (appViewingPerformance()) return;
  if (step < 1 || step >= maxlen || row < 1 || row > 15) return;
  if (currentMode != &draw && currentMode != &singleMode) {
    appControllerEnterDrawMode();
    if (currentMode != &draw && currentMode != &singleMode) return;
  }
  GLOB.x = step;
  GLOB.y = row;
  currentMode->pos[3] = GLOB.x;
  currentMode->pos[0] = GLOB.y;
  Encoder[3].writeCounter((int32_t)GLOB.x);
  applyDrawSingleYEncoderLimits();
  if (maxX > 0) {
    const int page = ((int)GLOB.x - 1) / (int)maxX + 1;
    if (page >= 1 && page != editpage) {
      editpage = page;
      GLOB.edit = (unsigned int)page;
      syncCtrlPageEncoder((unsigned)page);
    }
  }
  if (currentMode == &draw) {
    // Drum-grid UX: brush = home voice for this row (y = channel+1).
    const int brush = (int)row - 1;
    if (brush >= 1 && brush <= 8 && !isChildVoiceDisabled(brush)) {
      GLOB.currentChannel = (unsigned int)brush;
    }
  }
  const bool hasVoice = note.bank
    ? noteBankHasVoice(*note.bank, (uint16_t)step, (uint8_t)row, (uint8_t)GLOB.currentChannel)
    : note[step][row].channel == GLOB.currentChannel;
  const bool occupied = note.bank
    ? noteBankCellOccupied(*note.bank, (uint16_t)step, (uint8_t)row)
    : note[step][row].channel != 0;
  freshPaint = true;
  if (GLOB.singleMode || currentMode == &singleMode) {
    if (hasVoice) unpaint();
    else paint();
  } else if (occupied) {
    unpaint();
  } else {
    paint();
  }
}
void appControllerTogglePlayPause() {
  if (toernAppPausesSequencer()) return;
  if (!isNowPlaying) {
    play(true);
    return;
  }
  if (millis() - playStartTime > 200) pause(false);
}
void appControllerToggleMuteAll() {
  if(childLockEnabled)return;
  // Temporary global gate, independent of stored page/letter mute maps.
  controllerMuteAllLatched=!controllerMuteAllLatched;
  applyMutesAfterPMODSwitch();
  if(controllerMuteAllLatched)silenceAllVoicesForFullMute();
}
