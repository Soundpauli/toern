
extern int8_t channelDirection[maxFiles];
extern uint16_t g_wavPickCount;
extern uint16_t g_folderPickCount;
extern int g_wavFileCount;
extern char g_wavPickName[][65];
extern uint8_t g_wavPickType[];
extern uint32_t g_wavPickSize[];
extern char g_folderPickName[][65];
extern char g_browseDir[][128];
extern bool g_browseListDirty;
extern void sampleBrowserRefreshList(int channel);
extern void sampleBrowserSyncBrowseFromStoredPath(int channel);
extern unsigned int sampleBrowserHashName(const char*);
extern uint8_t sampleBrowserEntryTypeAt(int idx);
FLASHMEM void previewSample(bool setMaxSampleLength);
FLASHMEM void previewSample(bool setMaxSampleLength, bool playAudio);
FLASHMEM void previewSampleNow();
void generateNextNumericName(int folderIdx, char* outName, size_t outSize);
extern int previewTriggerMode;
extern const int PREVIEW_MODE_ON;
extern const int PREVIEW_MODE_PRESS;
extern const int PREVIEW_MODE_SYNC;
extern bool g_suppressNextWavPreviewAfterFolderNav;
extern void sampleBrowserClampBrowseIndex(int channel);
extern void updatePreviewVolume();
extern bool encoderI2cWritesAllowed();
extern bool isNowPlaying;

// Track last sample selection in showWave() across calls
static int lastEncoder3Value_forShowWave = -1;

// Path actually in the voice buffer. samplePathRel also tracks the browse/preview
// row (so encoder-2 load works), so the SMP ">" mark must not use that field.
static char voiceLoadedPathRel[maxFiles][128] = {};
static bool voiceSourceFromKit[maxFiles] = {};
const char *getVoiceLoadedPathRel(unsigned ch) {
  return ch>=1&&ch<=8?voiceLoadedPathRel[ch]:"";
}
void restoreVoiceSourceBrowsePath(unsigned ch) {
  const char *path=getVoiceLoadedPathRel(ch);
  if(path[0]) {
    strncpy(SMP.samplePathRel[ch],path,127);
    SMP.samplePathRel[ch][127]=0;
  }
}

static void setVoiceLoadedPathRel(int ch, const char *rel) {
  if (ch < 1 || ch >= maxFiles) return;
  voiceSourceFromKit[ch]=false;
  if (!rel || !rel[0]) {
    voiceLoadedPathRel[ch][0] = '\0';
    return;
  }
  strncpy(voiceLoadedPathRel[ch], rel, 127);
  voiceLoadedPathRel[ch][127] = '\0';
}

// Boot loads the kit before autoLoad restores samplePathRel/sp0Active. Call this
// after pattern restore (and after kit load). KIT origins come from their WAVs;
// browsing/previewing another file must not replace the loaded sample identity.
void syncVoiceLoadedPathsFromStored() {
  for (int ch = 1; ch <= 8; ch++) {
    if (SMP.sp0Active[ch] && SMP.samplePathRel[ch][0] && !voiceSourceFromKit[ch]) {
      setVoiceLoadedPathRel(ch, SMP.samplePathRel[ch]);
    } else if(voiceLoadedPathRel[ch][0]) {
      strncpy(SMP.samplePathRel[ch],voiceLoadedPathRel[ch],127);
      SMP.samplePathRel[ch][127]=0;
    } else {
      SMP.samplePathRel[ch][0]=0;
    }
  }
}

// SD preview must never overlap AudioPlaySdWav's ISR reads (eDMA bus fault 0x400E80B0).
static char g_queuedSdPreviewPath[160];
static bool g_queuedSdPreview = false;
static elapsedMillis g_sdPreviewQuietMs;
static bool g_previewPlayImmediate = false;
static const unsigned SD_PREVIEW_SETTLE_MS = 70;
// Live peak1 capture only when the file scan has nothing to show yet.
bool g_previewUseLivePeaks = true;

static inline bool previewPlaysOnSelect() {
  return previewTriggerMode == PREVIEW_MODE_ON ||
         (previewTriggerMode == PREVIEW_MODE_SYNC && !isNowPlaying);
}

// --- PREV==PRSS: incremental SD peak scanner (no audio playback) ------------
// This avoids AudioPlaySdWav SD reads in the audio thread (which can click/crash).
struct PeakScanState {
  File f;
  bool active = false;
  char path[160] = {0};
  uint32_t dataStart = 0;
  uint32_t dataSize = 0;
  uint32_t totalSamples = 0;     // 16-bit samples
  uint32_t sampleIdx = 0;
  uint16_t outIndex = 0;         // 0..maxPeaks-1 (matches peakIndex progression)
  uint32_t samplesInWindow = 0;  // samples accumulated in current window
  int16_t windowPeak = 0;        // max abs within current window
};

static PeakScanState g_peakScan;
static bool g_encoder0PressedMode = false;  // Track if encoder(0) is pressed - makes preview behave like seek > 0

// Expose encoder(0) pressed mode state for main loop
bool isEncoder0PressedMode() {
  return g_encoder0PressedMode;
}

void setEncoder0PressedMode(bool state) {
  g_encoder0PressedMode = state;
}

extern Mode set_Wav;
extern Mode *currentMode;

volatile bool g_pendingSyncPreviewPlay = false;

bool shouldSkipVoiceTriggerForSyncPreview(int ch) {
  if (previewTriggerMode != PREVIEW_MODE_SYNC) return false;
  if (currentMode != &set_Wav) return false;
  if (ch < 1 || ch > 8) return false;
  if (ch != (int)GLOB.currentChannel) return false;
  return sampleIsLoaded;
}

void triggerSetWavSyncPreview(uint8_t vel) {
  (void)vel;
  if (!sampleIsLoaded) return;
  g_pendingSyncPreviewPlay = true;
}

void serviceSetWavSyncPreview() {
  if (!g_pendingSyncPreviewPlay) return;
  g_pendingSyncPreviewPlay = false;
  if (currentMode != &set_Wav) return;
  if (previewTriggerMode != PREVIEW_MODE_SYNC) return;
  g_previewPlayImmediate = true;
  previewSample(false);
}

static bool buildCurrentBrowseSamplePath(char *out, size_t outSize) {
  if (!out || outSize == 0) return false;
  out[0] = '\0';
  int ch = constrain((int)GLOB.currentChannel, 1, 8);
  int idx = (int)currentMode->pos[3] - 1;
  if (idx < 0 || idx >= (int)g_wavPickCount) return false;
  if (sampleBrowserEntryTypeAt(idx) != 2) return false;
  const int length = g_browseDir[ch][0]
      ? snprintf(out, outSize, "samples/%s/%s", g_browseDir[ch], g_wavPickName[idx])
      : snprintf(out, outSize, "samples/%s", g_wavPickName[idx]);
  return length > 0 && (size_t)length < outSize;
}

bool captureSelectedSampleForDelete(char *out, size_t outSize) {
  if (currentMode != &set_Wav || fastRecordActive || isRecording) return false;
  if (g_browseListDirty) sampleBrowserRefreshList((int)GLOB.currentChannel);
  return buildCurrentBrowseSamplePath(out, outSize);
}

void restoreSampleBrowserSelection(unsigned selection) {
  const int ch = constrain((int)GLOB.currentChannel, 1, 8);
  set_Wav.pos[3] = selection;
  sampleBrowserClampBrowseIndex(ch);
  SMP.wav[ch].fileID = set_Wav.pos[3];
  Encoder[0].writeCounter((int32_t)set_Wav.pos[0]);
  Encoder[1].writeCounter((int32_t)set_Wav.pos[2]); // SET_WAV maps seek-end to physical encoder 2.
  Encoder[2].writeCounter((int32_t)0);
  Encoder[3].writeCounter((int32_t)set_Wav.pos[3]);
}

// PREV=SYNC while playing (and PRESS without manual preview) skip previewSample(),
// which is the only place that used to write samplePathRel. Commit the browse row
// so loadWav/loadPreviewToChannel open the selected file, not an empty/stale path.
static bool commitCurrentBrowsePathToChannel(int ch) {
  ch = constrain(ch, 1, 8);
  int idx = (int)currentMode->pos[3] - 1;
  if (idx < 0 || idx >= (int)g_wavPickCount) return false;
  if (sampleBrowserEntryTypeAt(idx) != 2) return false;
  char rel[128];
  if (g_browseDir[ch][0]) snprintf(rel, sizeof(rel), "%s/%s", g_browseDir[ch], g_wavPickName[idx]);
  else snprintf(rel, sizeof(rel), "%s", g_wavPickName[idx]);
  strncpy(SMP.samplePathRel[ch], rel, 127);
  SMP.samplePathRel[ch][127] = 0;
  return true;
}

// --- Audio-safe SD I/O (cooperative chunks + live-buffer reload lock) --------
// While the sequencer plays, keep SD work small and never rewrite a live sample
// slot without muting that channel's triggers first.
volatile bool channelSampleReloadBusy[maxFiles] = { false };

void stopSdPreviewIfPlaying() {
  extern AudioPlaySdWavPreview playSdWav1;
  extern AudioEffectEnvelope envelope0;
  if (playSdWav1.isPlaying()) {
    // SD preview bypasses envelope0. Fade its own route before closing the
    // reader, otherwise pressing LOAD cuts an arbitrary PCM sample to zero.
    sdPreviewFade.fadeOut(3);
    if (NVIC_IS_ENABLED(IRQ_SOFTWARE)) {
      elapsedMicros waited;
      while (waited < 8000) {
        yield();
        delayMicroseconds(100);
      }
    }
    playSdWav1.stop();
  }
  envelope0.noteOff();
}

static void stopSdPreviewAndWait() {
  const bool needSettle = g_peakScan.active || playSdWav1.isPlaying();
  stopPeakScan();
  stopSdPreviewIfPlaying();
  if (!needSettle) {
    previewIsPlaying = false;
    return;
  }
  elapsedMicros waited;
  while (playSdWav1.isPlaying() && waited < 10000) {
    yield();
  }
  // Give the audio ISR one block to drop its File before we SD.open again.
  delayMicroseconds(3000);
  previewIsPlaying = false;
}

// Any main-loop SD walk (directory listing) must not run under the preview's ISR reads.
void stopSdPreviewForSdAccess() {
  g_queuedSdPreview = false;
  stopSdPreviewAndWait();
}

static void startSdPreviewNow(const char *path) {
  if (!path || !path[0]) return;
  g_queuedSdPreview = false;
  stopSdPreviewAndWait();
  updatePreviewVolume();
  previewIsPlaying = true;
  sampleIsLoaded = true;
  sdPreviewFade.fadeIn(2); // a file that opens off zero would click
  playSdWav1.play(path);
}

static void requestSdPreview(const char *path) {
  if (!path || !path[0]) return;
  strncpy(g_queuedSdPreviewPath, path, sizeof(g_queuedSdPreviewPath) - 1);
  g_queuedSdPreviewPath[sizeof(g_queuedSdPreviewPath) - 1] = 0;
  g_queuedSdPreview = true;
  g_sdPreviewQuietMs = 0;
}

void serviceSdPreviewRequests() {
  if (!g_queuedSdPreview) return;
  if (g_sdPreviewQuietMs < SD_PREVIEW_SETTLE_MS) return;
  g_queuedSdPreview = false;
  startSdPreviewNow(g_queuedSdPreviewPath);
}

// When true, SD bursts keep yielding for the Audio library even if the sequencer is paused
// (voices may still be in release after pause → autosave).
static volatile bool sdIoKeepAudioFed = false;

void sdIoBeginAudioSafe() { sdIoKeepAudioFed = true; }
void sdIoEndAudioSafe() { sdIoKeepAudioFed = false; }

size_t sdIoChunkSize() {
  extern bool isNowPlaying;
  // Prefer smaller chunks whenever we must keep audio fed (playing or pause-autosave).
  return (isNowPlaying || sdIoKeepAudioFed) ? (size_t)8192 : (size_t)65536;
}

void sdIoYield() {
  extern bool isNowPlaying;
  yield();
  // Sequencer paused ≠ audio idle: keep DMA/update fed during SD writes after pause.
  if (isNowPlaying || sdIoKeepAudioFed) {
    delayMicroseconds(80);
  }
}

void sdIoYieldWithMidi() {
  // Only immutable-data save/copy paths opt in. Loaders must not start the
  // sequencer while its pattern or sample buffers are being replaced.
  extern void checkMidi();
  checkMidi();
  sdIoYield();
}

bool isChannelSampleReloadBusy(unsigned int ch) {
  if (ch >= maxFiles) return false;
  return channelSampleReloadBusy[ch];
}

void beginChannelSampleReload(unsigned int ch) {
  if (ch >= maxFiles) return;
  extern void cancelKitSaveForSampleChange(unsigned ch);
  extern void samplePolyStopAll(int ch);
  extern bool samplePolyAnyPlaying(int ch);
  cancelKitSaveForSampleChange(ch);
  bool fade = false;
  {
    toern_audio::StateGuard guard;
    channelSampleReloadBusy[ch] = true;
    if (samplePolyAnyPlaying((int)ch)) {
      applyPlayAmplitude((int)ch, 0.0f);
      fade = true;
    }
  }
  // The reader ramps per audio block. Let it reach silence BEFORE stopping or
  // rewriting PCM; keep audio/PIT interrupts enabled throughout the wait.
  if (fade && NVIC_IS_ENABLED(IRQ_SOFTWARE)) {
    elapsedMicros waited;
    while (waited < 8000) {
      yield();
      delayMicroseconds(100);
    }
  }
  // noteOff alone leaves a releasing player reading the buffer being rewritten.
  {
    toern_audio::StateGuard guard;
    samplePolyStopAll((int)ch);
  }
  samplerRemoveSamples(ch);
}

void endChannelSampleReload(unsigned int ch) {
  if (ch >= maxFiles) return;
  toern_audio::StateGuard guard;
  // Readers are stopped; restore level for the next note (including RAM
  // preview, whose trigger does not go through triggerSamplerVoice).
  applyPlayAmplitude((int)ch, playAmpForVoice((int)ch));
  channelSampleReloadBusy[ch] = false;
}

static bool findWavDataChunk(File &f, uint32_t &outStart, uint32_t &outSize) {
  outStart = 0;
  outSize = 0;
  uint8_t hdr[12];
  f.seek(0);
  if (f.read(hdr, sizeof(hdr)) != (int)sizeof(hdr)) {
    return false;
  }
  if (!(hdr[0]=='R' && hdr[1]=='I' && hdr[2]=='F' && hdr[3]=='F' && hdr[8]=='W' && hdr[9]=='A' && hdr[10]=='V' && hdr[11]=='E')) {
    return false;
  }
  
  // Check RIFF chunk size
  uint32_t riffSize = (uint32_t)hdr[4] | ((uint32_t)hdr[5] << 8) | ((uint32_t)hdr[6] << 16) | ((uint32_t)hdr[7] << 24);
  uint32_t fileSize = f.size();
  uint32_t expectedRiffSize = fileSize - 8; // RIFF size = file size - 8 bytes (RIFF + size fields)
  
  if (riffSize != expectedRiffSize) {
  }
  
  f.seek(12);
  uint32_t maxIterations = 100; // Prevent infinite loops from malformed files
  uint32_t iterations = 0;
  while (f.available() && iterations < maxIterations) {
    iterations++;
    char id[4];
    if (f.read((uint8_t*)id, 4) != 4) {
      break;
    }
    uint8_t szb[4];
    if (f.read(szb, 4) != 4) {
      break;
    }
    uint32_t sz = (uint32_t)szb[0] | ((uint32_t)szb[1] << 8) | ((uint32_t)szb[2] << 16) | ((uint32_t)szb[3] << 24);
    
    // Safety check: chunk size should be reasonable (not larger than file)
    uint32_t currentPos = f.position();
    if (sz > fileSize || (currentPos + sz) > fileSize) {
      break;
    }
    
    if (id[0]=='d' && id[1]=='a' && id[2]=='t' && id[3]=='a') {
      outStart = currentPos;
      outSize = sz;
      return (outSize >= 2);
    }
    
    // Skip this chunk (skip size includes padding for even alignment)
    uint32_t skip = sz + (sz & 1);
    uint32_t nextPos = currentPos + skip;
    if (nextPos > fileSize || !f.seek(nextPos)) {
      break;
    }
  }
  
  if (iterations >= maxIterations) {
  } else {
  }
  return false;
}

static void stopPeakScan() {
  if (g_peakScan.active) {
    if (g_peakScan.f) {
      g_peakScan.f.close();
    }
    g_peakScan.active = false;
    yield();  // Yield to ensure file is fully closed before any other SD operations
  }
}

// Public wrapper to start peak scan
void startPeakScan(const char *path, bool resetPeaks = true) {
  stopPeakScan();
  if (playSdWav1.isPlaying() || g_queuedSdPreview) return;
  strncpy(g_peakScan.path, path, sizeof(g_peakScan.path) - 1);
  g_peakScan.path[sizeof(g_peakScan.path) - 1] = 0;

  if (!SD.exists(g_peakScan.path)) return;
  g_peakScan.f = SD.open(g_peakScan.path, FILE_READ);
  if (!g_peakScan.f) return;

  uint32_t ds = 0, dz = 0;
  if (!findWavDataChunk(g_peakScan.f, ds, dz)) {
    // fallback: many of your own WAVs are standard 44-byte headers
    ds = 44;
    dz = (uint32_t)max(0, (int)g_peakScan.f.size() - 44);
  }
  if (dz < 2) { g_peakScan.f.close(); return; }

  g_peakScan.dataStart = ds;
  g_peakScan.dataSize = dz;
  g_peakScan.totalSamples = dz / 2;
  
  if (resetPeaks) {
    g_peakScan.sampleIdx = 0;
    g_peakScan.outIndex = 0;
    peakIndex = 0;
    memset(peakValues, 0, sizeof(peakValues));
  } else {
    g_peakScan.outIndex = (uint16_t)peakIndex;
    g_peakScan.sampleIdx = (uint32_t)peakIndex * 640;
    if (g_peakScan.sampleIdx >= g_peakScan.totalSamples) {
       stopPeakScan();
       return;
    }
  }
  
  g_peakScan.samplesInWindow = 0;
  g_peakScan.windowPeak = 0;
  g_peakScan.active = true;

  g_peakScan.f.seek(g_peakScan.dataStart + (g_peakScan.sampleIdx * 2));
}

static void servicePeakScan(uint32_t maxBytesThisCall) {
  if (!g_peakScan.active) return;
  
  if (playSdWav1.isPlaying()) {
    stopPeakScan();
    return;
  }
  
  if (!g_peakScan.f.available()) { stopPeakScan(); return; }

  const uint32_t WINDOW_SAMPLES = 640;
  uint8_t buf[2048];  
  uint32_t bytesLeft = maxBytesThisCall;
  uint32_t bytesProcessed = 0;
  const uint32_t YIELD_INTERVAL = 2048; // Yield every 2KB to keep UI responsive
  
  while (bytesLeft > 0 && g_peakScan.active && g_peakScan.outIndex < (uint16_t)maxPeaks) {
    // Yield periodically to prevent blocking
    if (bytesProcessed >= YIELD_INTERVAL) {
      yield();
      bytesProcessed = 0;
    }
    
    uint32_t toRead = min((uint32_t)sizeof(buf), bytesLeft);
    int n = g_peakScan.f.read(buf, (int)toRead);
    if (n <= 0) { stopPeakScan(); break; }
    bytesLeft -= (uint32_t)n;
    bytesProcessed += (uint32_t)n;

    int samplesInChunk = n / 2;
    for (int i = 0; i < samplesInChunk; i++) {
      int lo = buf[i * 2];
      int hi = (int8_t)buf[i * 2 + 1];
      int16_t v = (int16_t)((hi << 8) | lo);
      int16_t a = (v < 0) ? (int16_t)(-v) : v;
      if (a > g_peakScan.windowPeak) g_peakScan.windowPeak = a;

      g_peakScan.sampleIdx++;
      g_peakScan.samplesInWindow++;

      if (g_peakScan.samplesInWindow >= WINDOW_SAMPLES) {
        // Bounds check before writing to prevent buffer overflow
        if (g_peakScan.outIndex >= (uint16_t)maxPeaks) {
          stopPeakScan();
          break;
        }
        peakValues[g_peakScan.outIndex] = (float)g_peakScan.windowPeak / 32768.0f;
        g_peakScan.outIndex++;
        g_peakScan.samplesInWindow = 0;
        g_peakScan.windowPeak = 0;
        peakIndex = (int)g_peakScan.outIndex; // progressive display
        if (g_peakScan.outIndex >= (uint16_t)maxPeaks) { stopPeakScan(); break; }
      }

      if (g_peakScan.sampleIdx >= g_peakScan.totalSamples) {
        if (g_peakScan.samplesInWindow > 0 && g_peakScan.outIndex < (uint16_t)maxPeaks) {
          peakValues[g_peakScan.outIndex] = (float)g_peakScan.windowPeak / 32768.0f;
          g_peakScan.outIndex++;
          peakIndex = (int)g_peakScan.outIndex;
        }
        stopPeakScan();
        break;
      }
    }
  }
}

// Call when leaving SET_WAV: SD preview, RAM preview (ch0), and peak scan must stop immediately.
void stopAllSetWavPreviewAudio() {
  g_queuedSdPreview = false;
  g_pendingSyncPreviewPlay = false;
  stopSdPreviewAndWait();
  envelope0.noteOff();
  samplerRemoveSamples(0);
  previewIsPlaying = false;
  sampleIsLoaded = false;
}

FLASHMEM void previewSample(bool setMaxSampleLength, bool playAudio) {
  g_previewPlayImmediate = false;

  stopSdPreviewAndWait();

  int ch = constrain((int)GLOB.currentChannel, 1, 8);
  if (g_browseListDirty) sampleBrowserRefreshList(ch);
  int idx = (int)currentMode->pos[3] - 1;
  if (idx < 0 || idx >= (int)g_wavPickCount) return;
  if (sampleBrowserEntryTypeAt(idx) != 2) return;

  char rel[128];
  rel[0] = '\0';
  if (g_browseDir[ch][0]) snprintf(rel, sizeof(rel), "%s/%s", g_browseDir[ch], g_wavPickName[idx]);
  else snprintf(rel, sizeof(rel), "%s", g_wavPickName[idx]);
  strncpy(SMP.samplePathRel[ch], rel, 127);
  SMP.samplePathRel[ch][127] = 0;

  char OUTPUTf[160];
  snprintf(OUTPUTf, sizeof(OUTPUTf), "samples/%s", rel);

  // Instant SD audition (ON, PRESS 1000, SYNC pattern hits). Never RAM-load the whole file here —
  // that path OOMs/crashes on long wavs. Trimmed windows still use the RAM slice below.
  bool usingFullRange = !g_encoder0PressedMode && (GLOB.seek == 0) && (GLOB.seekEnd == 100 || GLOB.seekEnd == 0);
  if (usingFullRange) {
    if (!playAudio) {
      sampleIsLoaded = true;
      return;
    }
    if (GLOB.seekEnd == 0) {
      GLOB.seekEnd = 100;
      currentMode->pos[2] = GLOB.seekEnd;
      if (encoderI2cWritesAllowed()) Encoder[1].writeCounter((int32_t)GLOB.seekEnd);
    }

    previewCache.valid = false;
    previewCache.lengthBytes = 0;
    previewCache.plen = 0;

    static char lastPreviewRel[128] = {0};
    bool isNewSample = (strcasecmp(lastPreviewRel, rel) != 0);
    if (isNewSample) {
      strncpy(lastPreviewRel, rel, sizeof(lastPreviewRel) - 1);
      lastPreviewRel[sizeof(lastPreviewRel) - 1] = 0;
    }

    // PRESS / SYNC-while-playing already have a peak-scan waveform — don't wipe it.
    // ON starts from empty and fills from live peak1 while playSdWav1 runs.
    bool keepPeaks = (peakIndex > 0) &&
                     (previewTriggerMode == PREVIEW_MODE_PRESS ||
                      (previewTriggerMode == PREVIEW_MODE_SYNC && isNowPlaying));
    g_previewUseLivePeaks = !keepPeaks;
    if (!keepPeaks) {
      peakIndex = 0;
      memset(peakValues, 0, sizeof(peakValues));
    }

    startSdPreviewNow(OUTPUTf);
    return;
  }

  if (!previewCache.valid || strcasecmp(previewCache.pathRel, rel) != 0) {
    yield(); // Yield before SD.open() to prevent blocking main sequencer
    File previewFile = SD.open(OUTPUTf);
    if (!previewFile) {
      return;
    }
    beginChannelSampleReload(0);

    int fileSize = previewFile.size();
    uint32_t dataStart = 44, dataSize = 0;
    if (!findWavDataChunk(previewFile, dataStart, dataSize)) {
      dataStart = 44;
      dataSize = (uint32_t)max(0, fileSize - 44);
    }

    // All samples are 44.1kHz Mono - no need to check sample rate
    // For 44.1kHz, the original code used PrevSampleRate = 3 (byte 0x44 at offset 24)
    // Keep the original calculation: dataSize / (PrevSampleRate * 2) for compatibility
    PrevSampleRate = 3;  // 44.1kHz Mono (original mapping: byte 68 = 0x44)

    // IMPORTANT: Use WAV data chunk size (not file size). This avoids playing non-audio chunks at the end.
    // Original calculation: dataSize / (PrevSampleRate * 2) = dataSize / 6 for 44.1kHz
    GLOB.smplen = (int)(dataSize / (uint32_t)(PrevSampleRate * 2));

    bool loadPartial = (!setMaxSampleLength) && ((int)dataSize > (int)sizeof(sampled[0]));

    // Load full sample into RAM buffer (no blanket memset to keep this fast on large files)
    int plen = 0;
    int readStartBytes = (int)dataStart;
    int bytesToReadAll = (int)dataSize;
    if (loadPartial) {
      // Compute requested window in bytes based on seek/seekEnd (after smplen computed)
      const auto window = toern_sample::window(dataSize / 2, GLOB.seek, GLOB.seekEnd);
      int startOffsetBytes = (int)(window.first * 2);
      int endOffsetBytes = (int)(window.end * 2);
      if (endOffsetBytes <= startOffsetBytes) {
        startOffsetBytes = 0;
        endOffsetBytes = min((int)dataSize, (int)sizeof(sampled[0]));
      }
      readStartBytes = (int)dataStart + startOffsetBytes;
      bytesToReadAll = min(endOffsetBytes - startOffsetBytes, (int)sizeof(sampled[0]));
    }

    previewFile.seek(readStartBytes);
    const size_t PREVIEW_IO_CHUNK = sdIoChunkSize();
    while (plen < bytesToReadAll) {
      size_t toRead = min(PREVIEW_IO_CHUNK, (size_t)(bytesToReadAll - plen));
      size_t bytesRead = previewFile.read(&sampled[0][plen], toRead);
      if (bytesRead == 0) break;
      plen += (int)bytesRead;
      sdIoYield();
    }
    previewFile.close();
    endChannelSampleReload(0);

    strncpy(previewCache.pathRel, rel, sizeof(previewCache.pathRel) - 1);
    previewCache.pathRel[sizeof(previewCache.pathRel) - 1] = 0;
    previewCache.lengthBytes = plen;
    previewCache.rate = PrevSampleRate;
    previewCache.valid = true;
    previewCache.plen = plen;
  } else {
    PrevSampleRate = previewCache.rate;  // Keep for compatibility, should be 3 for 44.1kHz
    // Original calculation: lengthBytes / (PrevSampleRate * 2)
    GLOB.smplen = previewCache.lengthBytes / (PrevSampleRate * 2);
  }

  // --- Calculate offsets from seek percentages ---
  int startOffset = (GLOB.smplen * GLOB.seek) / 100;
  int endOffset = (GLOB.smplen * GLOB.seekEnd) / 100;
  endOffset = min(endOffset, GLOB.smplen);

  if (setMaxSampleLength) {
    endOffset = GLOB.smplen;
    GLOB.seekEnd = 100;
    currentMode->pos[2] = GLOB.seekEnd;
    if (encoderI2cWritesAllowed()) Encoder[1].writeCounter((int32_t)GLOB.seekEnd);
  }

  // Use original calculation: offset * PrevSampleRate * 2
  int startOffsetBytes = startOffset * PrevSampleRate * 2;
  int endOffsetBytes = endOffset * PrevSampleRate * 2;

  // Clamp offsets to buffer size
  if (startOffsetBytes >= previewCache.lengthBytes) startOffsetBytes = 0;
  if (endOffsetBytes > previewCache.lengthBytes) endOffsetBytes = previewCache.lengthBytes;

  // Ensure alignment for 16-bit playback
  startOffsetBytes &= ~1;
  endOffsetBytes &= ~1;

   // Clamp into the file/buffer
  startOffsetBytes = constrain(startOffsetBytes, 0, previewCache.lengthBytes);
  endOffsetBytes   = constrain(endOffsetBytes,   0, previewCache.lengthBytes);

  // If the end lies before (or equal to) the start, nothing to play
  if (endOffsetBytes <= startOffsetBytes) {
    return;
  }

  // Compute number of payload bytes, force even
  int byteCount = (endOffsetBytes - startOffsetBytes) & ~1;

  // Convert bytes -> 16-bit frames
  int16_t* samplePtr   = (int16_t*)&sampled[0][startOffsetBytes];
  size_t    frameCount = byteCount / 2;

  // Finally hand off only valid data to the sampler
  beginChannelSampleReload(0);
  samplerAddSample(0,
    36,              // midi note root
    samplePtr,       // pointer to your aligned data
    frameCount,      // number of 16-bit samples
    rateFactor
  );
  endChannelSampleReload(0);
  sampleIsLoaded = true;

  if (playAudio) {
    samplerNoteEvent(0, 12 * PrevSampleRate, defaultVelocity, true, false);
  }
}

FLASHMEM void previewSample(bool setMaxSampleLength) {
  previewSample(setMaxSampleLength, true);
}

FLASHMEM void previewSampleNow() {
  g_previewPlayImmediate = true;
  previewSample(false);
}

static void loadEmptySampleToChannel(unsigned int sampleID) {
  if (sampleID >= maxFiles) {
    return;
  }

  beginChannelSampleReload(sampleID);

  // Only clear the pad region we register with the sampler (avoid ~1.7MB memset while playing).
  SampleRate[sampleID] = 3;
  loadedSampleRate[sampleID] = 3;

  const int END_PAD_SAMPLES = 1024;
  int bufferSamples = (int)(sizeof(sampled[sampleID]) / 2);
  int samplerLen = min(END_PAD_SAMPLES, bufferSamples);
  if (samplerLen < 1) {
    samplerLen = 1;
  }
  memset(sampled[sampleID], 0, (size_t)samplerLen * 2);

  loadedSampleLen[sampleID] = 0;
  samplerAddSample(sampleID, 36, (int16_t *)sampled[sampleID], samplerLen, rateFactor);
  channelDirection[sampleID] = 1;
  endChannelSampleReload(sampleID);
  setVoiceLoadedPathRel((int)sampleID, nullptr);
  SMP.samplePathRel[sampleID][0]=0;
}

#include "src/toern_kit_source.h"
FLASHMEM void loadSample(unsigned int packID, unsigned int sampleID) {
  if (sampleID >= maxFiles) return;
  drawNoSD();
  stopSdPreviewIfPlaying();

  char OUTPUTf[64];
  
  // Check if we're loading from samplepack 0 (check if file exists first)
  snprintf(OUTPUTf, sizeof(OUTPUTf), "kits/0/%d.wav", sampleID);
  if (!SD.exists(OUTPUTf)) snprintf(OUTPUTf, sizeof(OUTPUTf), "0/%d.wav", sampleID);
  bool loadingFromSp0 = (packID == 0 && SD.exists(OUTPUTf));
  // If we are loading from a regular samplepack, this voice is no longer "SP0 custom".
  // (SP0 custom should only be true when we use 0/<voice>.wav)
  if (packID != 0 && sampleID < maxFiles) {
    SMP.sp0Active[sampleID] = false;
  } else if (loadingFromSp0 && sampleID < maxFiles) {
    SMP.sp0Active[sampleID] = true;
  }
  
  if (loadingFromSp0) {
    // Loading from samplepack 0 - path is already correct
  } else if (packID == 0) {
    // No numeric fallback: if samplepack 0 doesn't have this voice file, treat as missing.
    OUTPUTf[0] = '\0';
  } else {
    // Loading from regular samplepack
    snprintf(OUTPUTf, sizeof(OUTPUTf), "kits/%d/%d.wav", packID, sampleID);
    if (!SD.exists(OUTPUTf)) snprintf(OUTPUTf, sizeof(OUTPUTf), "%d/%d.wav", packID, sampleID);
  }

  if (!OUTPUTf[0] || !SD.exists(OUTPUTf)) {
    loadEmptySampleToChannel(sampleID);
    return;
  }
  // IMPORTANT: do not auto-unmute on successful load.
  // Loading a sample/samplepack should preserve the user's mute states.

  

  File loadSample = SD.open(OUTPUTf);
  if (!loadSample) {
    if(storageTransferIs(true,false))storageTransferFailure();
    loadEmptySampleToChannel(sampleID);
    sdIoYield();
    return;
  }
  char kitOrigin[toern_kit_io::sourcePathBytes]={};
  toern_kit_io::readSourcePath(loadSample,kitOrigin);

  {
    int fileSize = loadSample.size();
    // All samples are 44.1kHz Mono - no need to check sample rate
    // For 44.1kHz, the original code used SampleRate = 3 (byte 0x44 at offset 24)
    SampleRate[sampleID] = 3;  // 44.1kHz Mono (original mapping: byte 68 = 0x44)

    // Use WAV data chunk size, not file size (prevents reading/listening beyond audio data).
    uint32_t dataStart = 44, dataSize = 0;
    if (!findWavDataChunk(loadSample, dataStart, dataSize)) {
      dataStart = 44;
      dataSize = (uint32_t)max(0, fileSize - 44);
    }

    if (fileSize <= 0 || dataSize == 0) {
      loadSample.close();
      loadEmptySampleToChannel(sampleID);
      sdIoYield();
      return;
    }

    // Original calculation: dataSize / (SampleRate * 2) = dataSize / 6 for 44.1kHz
    GLOB.smplen = (int)(dataSize / (uint32_t)(SampleRate[sampleID] * 2));

    // Work directly in PCM frames: the legacy display unit (frames/3) loses
    // remainder frames and must not define playback length. No hidden 1% trim.
    const auto window = toern_sample::window(dataSize / 2, GLOB.seek, GLOB.seekEnd);
    unsigned int startOffsetBytes = window.first * 2;
    unsigned int endOffsetBytes = window.end * 2;

    // Mute this voice before overwriting its live RAM buffer.
    beginChannelSampleReload(sampleID);

    loadSample.seek((uint32_t)dataStart + startOffsetBytes);
    unsigned int i = 0;
    // Do not memset the whole ~1.6MB slot — only the loaded span + pad is used (playLen).
    // Smaller chunks while playing + sdIoYield keep audio stable.
    const size_t CHUNK = sdIoChunkSize();
    size_t bytesToRead = min((size_t)(endOffsetBytes - startOffsetBytes), sizeof(sampled[sampleID]));
    while (i < bytesToRead) {
      size_t toRead = min(CHUNK, bytesToRead - (size_t)i);
      size_t bytesRead = loadSample.read(&sampled[sampleID][i], toRead);
      if (bytesRead == 0) break;
      i += (unsigned int)bytesRead;
      storageTransferBytes(i,bytesToRead);
      sdIoYield();
    }
    if(i<bytesToRead&&storageTransferIs(true,false))storageTransferFailure();
    loadSample.close();

    // i is bytes read; convert to 16-bit samples
    i = i / 2;
    loadedSampleRate[sampleID] = SampleRate[sampleID];  // e.g. 44100, or whatever

    // Add a small zero-tail pad to let downstream FX (filter/bitcrusher) settle to zero.
    // This helps eliminate end-clicks when the player stops at the end of the buffer.
    const int END_PAD_SAMPLES = 1024; // ~23ms @ 44.1kHz
    int bufferSamples = (int)(sizeof(sampled[sampleID]) / 2);
    int samplesRead = (int)i;
    if (samplesRead < 0) samplesRead = 0;
    if (samplesRead > bufferSamples) samplesRead = bufferSamples;
    int pad = END_PAD_SAMPLES;
    if (pad > (bufferSamples - samplesRead)) pad = (bufferSamples - samplesRead);
    
    // Explicitly zero the pad area to ensure no old data remains
    if (pad > 0 && (samplesRead + pad) <= bufferSamples) {
      memset(&sampled[sampleID][samplesRead * 2], 0, pad * 2);
    }
    
    int playLen = samplesRead + pad;

    loadedSampleLen[sampleID] = playLen;
    samplerAddSample(sampleID, 36, (int16_t *)sampled[sampleID], playLen, rateFactor);
    channelDirection[sampleID] = 1;
    endChannelSampleReload(sampleID);
    // Optional KIT metadata restores the original samples/ location, even
    // though playback uses this KIT's self-contained PCM copy.
    if(kitOrigin[0]) {
      strncpy(SMP.samplePathRel[sampleID],kitOrigin,127);
      SMP.samplePathRel[sampleID][127]=0;
      setVoiceLoadedPathRel((int)sampleID,kitOrigin);
      voiceSourceFromKit[sampleID]=true;
    } else if (loadingFromSp0) {
      setVoiceLoadedPathRel((int)sampleID, SMP.samplePathRel[sampleID]);
    } else {
      if (sampleID < maxFiles) SMP.samplePathRel[sampleID][0] = '\0';
      setVoiceLoadedPathRel((int)sampleID, nullptr);
    }
  }
  sdIoYield();
}



#if TOERN_APP_LOOPER
FLASHMEM void looperInstallTake(unsigned ch, int take, unsigned frames, LooperTakeReader read) {
  if (ch < 5 || ch > 8 || !frames) return;
  beginChannelSampleReload(ch);
  auto *buffer = reinterpret_cast<int16_t *>(sampled[ch]);
  const unsigned capacity = sizeof(sampled[ch]) / sizeof(*buffer);
  frames = std::min(frames, capacity);
  for (unsigned offset = 0; offset < frames;) {
    const unsigned count = std::min(frames - offset, 4096u);
    read(take, offset, buffer + offset, count);
    offset += count;
    sdIoYield();
  }
  const unsigned pad = std::min(1024u, capacity - frames);
  memset(buffer + frames, 0, pad * sizeof(*buffer));
  SampleRate[ch] = loadedSampleRate[ch] = 3;
  loadedSampleLen[ch] = frames + pad;
  samplerAddSample(ch, SAMPLE_POLY_ROOT, buffer, loadedSampleLen[ch], 1);
  channelDirection[ch] = 1;
  SMP.samplePathRel[ch][0] = 0;
  setVoiceLoadedPathRel(ch, nullptr);
  endChannelSampleReload(ch);
}
#endif


// Gradient: green (0–500 KB) → blue (500–1200 KB) → red (approaching 1707 KB)
static CRGB fileSizeToColor(uint32_t bytes) {
  const uint32_t KB = 1024;
  const uint32_t T_GREEN = 500  * KB;
  const uint32_t T_BLUE  = 1200 * KB;
  const uint32_t T_RED   = 1707 * KB;

  if (bytes <= T_GREEN) {
    return CRGB(0, 255, 0);
  } else if (bytes <= T_BLUE) {
    float t = (float)(bytes - T_GREEN) / (float)(T_BLUE - T_GREEN);
    return CRGB(0, (uint8_t)(255 * (1.0f - t)), (uint8_t)(255 * t));
  } else {
    float t = (float)(bytes - T_BLUE) / (float)(T_RED - T_BLUE);
    if (t > 1.0f) t = 1.0f;
    return CRGB((uint8_t)(255 * t), 0, (uint8_t)(255 * (1.0f - t)));
  }
}

// Directory row selected: clear waveform/EQ band; green root ".", then per path segment yellow ">" + first char of folder
// e.g. sampleswap/drums/Kicks -> .>s>d>K
static void drawSampleBrowserDepthVisual(int ch) {
  extern unsigned int maxX;
  extern void light(unsigned int x, unsigned int y, CRGB color);
  extern void drawChar(char c, int x, int y, CRGB color);
  ch = constrain(ch, 1, 8);
  const char* p = g_browseDir[ch];
  const CRGB rootCol = CRGB(0, 220, 0);
  const CRGB chevCol = CRGB(255, 220, 0);
  const CRGB initialCol = CRGB(200, 230, 255);
  const int textY = 6;

  for (unsigned int x = 1; x <= maxX; x++) {
    for (int y = 2; y <= 10; y++) {
      light(x, (unsigned int)y, CRGB::Black);
    }
  }

  int x = 1;
  drawChar('.', x, textY, rootCol);
  x += (int)alphabet['.' - 32][0] + 1;

  if (!p) return;

  while (*p) {
    while (*p == '/') p++;
    if (!*p) break;

    const char* seg = p;
    while (*p && *p != '/') p++;

    int gw = (int)alphabet['>' - 32][0] + 1;
    if (x + gw > (int)maxX + 1) break;
    drawChar('>', x, textY, chevCol);
    x += gw;

    char fc = *seg;
    if (fc < 32 || fc > 126) fc = '?';
    int cw = (int)alphabet[(uint8_t)fc - 32][0] + 1;
    if (x + cw > (int)maxX + 1) break;
    drawChar(fc, x, textY, initialCol);
    x += cw;
  }
}

static int g_lastChannelInShowWave = -1;
void invalidateShowWaveBrowserSync() {
  g_lastChannelInShowWave = -1;
}

FLASHMEM void configureSampleTrimEncoders(bool syncCounters) {
  if (currentMode != &set_Wav) return;
  // Own both physical ranges after changing encoder configuration. In
  // particular, do not inherit DRAW's minimum of 1 for the seek-start knob.
  Encoder[0].writeMin((int32_t)0);
  Encoder[0].writeMax((int32_t)99);
  Encoder[0].writeStep((int32_t)1);
  Encoder[1].writeMin((int32_t)1);
  Encoder[1].writeMax((int32_t)100);
  Encoder[1].writeStep((int32_t)1);
  // Reasserting ranges after a slow preview must not rewind a turn that the
  // encoder poll has already delivered but showWave has not processed yet.
  if (!syncCounters) return;
  const int end = GLOB.seekEnd == 0 ? 100 : constrain((int)GLOB.seekEnd, 1, 100);
  const int start = constrain((int)GLOB.seek, 0, end - 1);
  GLOB.seek = currentMode->pos[0] = start;
  GLOB.seekEnd = currentMode->pos[2] = end;
  Encoder[0].writeCounter((int32_t)start);
  Encoder[1].writeCounter((int32_t)end);
}

FLASHMEM void showWave() {
  // ---- Helpers -------------------------------------------------------------
  auto resetSeekRange = []() {
    currentMode->pos[0] = 0;
    GLOB.seek = 0;
    currentMode->pos[2] = 100;
    GLOB.seekEnd = 100;
    if (encoderI2cWritesAllowed()) {
      Encoder[0].writeCounter((int32_t)0);
      Encoder[1].writeCounter((int32_t)100);
    }
  };

  auto refreshPeaksDisplay = [&]() {
    processPeaks();
  };

  // ---- Early exits / setup -------------------------------------------------
  extern bool readRecTouchHeld();
  extern Mode recordMode;
  if (readRecTouchHeld()) {
    switchMode(&recordMode);
    return;
  }
  
  yield(); // Allow other tasks to run, especially important during file operations
  
  int ch = constrain((int)GLOB.currentChannel, 1, 8);
  if (g_lastChannelInShowWave != GLOB.currentChannel) {
    g_lastChannelInShowWave = GLOB.currentChannel;
    ch = constrain((int)GLOB.currentChannel, 1, 8);
    // Cover boot: kit load ran before autoLoad restored samplePathRel.
    if (!voiceLoadedPathRel[ch][0] && SMP.sp0Active[ch] && SMP.samplePathRel[ch][0]) {
      setVoiceLoadedPathRel(ch, SMP.samplePathRel[ch]);
    }
    restoreVoiceSourceBrowsePath((unsigned)ch);
    sampleBrowserRefreshList(ch);
    sampleBrowserSyncBrowseFromStoredPath(ch);
    SMP.wav[ch].fileID = (unsigned int)currentMode->pos[3];
    SMP.wav[ch].oldID = 0;
    lastEncoder3Value_forShowWave = -1;
  }

  int fileIdx = (int)SMP.wav[ch].fileID;
  if (fileIdx < 1) fileIdx = 1;
  char OUTPUTf[160];
  OUTPUTf[0] = 0;
  buildSamplePath(0, 0, OUTPUTf, sizeof(OUTPUTf));
  
  firstcheck = false;
  nofile = false;

  FastLEDclear();

  if (g_browseListDirty) sampleBrowserRefreshList(ch);

  // Selection type first: dir browse = only enc 1+4; file/waveform = also yellow+green (#2+#3).
  int encoderSampleValue = (int)currentMode->pos[3];
  int maxList = max(1, (int)g_wavPickCount);
  if (encoderSampleValue < 1) encoderSampleValue = 1;
  if (encoderSampleValue > maxList) encoderSampleValue = maxList;
  if (encoderSampleValue != (int)currentMode->pos[3]) {
    currentMode->pos[3] = encoderSampleValue;
  }
  sampleBrowserClampBrowseIndex(ch);
  encoderSampleValue = (int)currentMode->pos[3];
  int selectedIdx = encoderSampleValue - 1;
  bool selectedIsFile = (selectedIdx >= 0 && selectedIdx < (int)g_wavPickCount &&
                         sampleBrowserEntryTypeAt(selectedIdx) == 2);

  // Matrix indicators only — encoder RGB is owned below (matrix color may differ from ring color)
  drawIndicator('L', 'P', 1, false, false);
  if (selectedIsFile) {
    drawIndicator('L', 'Y', 2, false, false);  // Encoder 1: trim/seekEnd
    drawIndicator('L', fnHeld ? 'R' : 'G', 3, false, false);  // FN: delete selected WAV
  }
  drawIndicator('L', 'W', 4, false, false);  // Encoder 3: combined browser

  const bool allowEncWrite = encoderI2cWritesAllowed();
  static bool seekHwResetPending = false;
  static uint8_t seekHwResetTries = 0;

  // Encoder 2 rotation is unused in SET_WAV. Range/counter: once per entry, not every frame
  // (writeMin/Max every loop on the slow encoder bus makes turning look dead).
  currentMode->pos[1] = 0;

  // Cache encoder RGB and only write when changed (showWave runs every frame).
  // Invalidate after a gap so re-entering SET_WAV refreshes rings after other modes.
  static uint32_t lastShowWaveRGB[4] = { 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF };
  static uint32_t lastShowWaveRgbMs = 0;
  static bool encRangeSynced = false;
  static int lastSyncedMaxList = -1;
  static int lastPeakScanKey = -1;
  uint32_t nowMs = millis();
  if (nowMs - lastShowWaveRgbMs > 50) {
    for (int i = 0; i < 4; i++) lastShowWaveRGB[i] = 0xFFFFFFFF;
    encRangeSynced = false;
    lastSyncedMaxList = -1;
    lastPeakScanKey = -1;
  }
  lastShowWaveRgbMs = nowMs;
  auto setShowWaveRGB = [&](uint8_t i, uint32_t rgb) {
    if (i < 4 && lastShowWaveRGB[i] != rgb) {
      lastShowWaveRGB[i] = rgb;
      if (allowEncWrite) Encoder[i].writeRGBCode(rgb);
    }
  };

  if (allowEncWrite && !encRangeSynced) {
    Encoder[2].writeMin((int32_t)0);
    Encoder[2].writeMax((int32_t)0);
    Encoder[2].writeCounter((int32_t)0);
    configureSampleTrimEncoders(false);
    encRangeSynced = true;
  }

  setShowWaveRGB(0, 0xFF00FF); // Magenta (seek start)
  if (selectedIsFile) {
    setShowWaveRGB(1, 0xFFFF00); // Yellow (seekEnd)
    setShowWaveRGB(2, fnHeld ? 0xFF0000 : 0x00FF00); // FN: red delete action
  } else {
    setShowWaveRGB(1, 0x000000);
    setShowWaveRGB(2, 0x000000);
  }
  setShowWaveRGB(3, 0xFFFFFF); // White (browser) — matches L[W]

  bool sampleChanged = selectedIsFile &&
                       ((encoderSampleValue != lastEncoder3Value_forShowWave) ||
                        (encoderSampleValue != SMP.wav[ch].fileID));

  // New wav: reset trim once. Do not rewrite 0/100 every frame — that fights the knobs.
  if (sampleChanged) {
    resetSeekRange();
    seekHwResetPending = true;
    seekHwResetTries = 0;
  } else if (seekHwResetPending) {
    if (++seekHwResetTries > 3) seekHwResetPending = false;
  } else if (currentMode->pos[2] > 100) {
    currentMode->pos[2] = 100;
    if (allowEncWrite) Encoder[1].writeCounter((int32_t)currentMode->pos[2]);
  }

  // ---- Encoder 0/1: Seek start/end (skip while we force 0/100 onto a new wav)
  if (!sampleChanged && !seekHwResetPending) {
    int newSeek = constrain((int)currentMode->pos[0], 0, (int)GLOB.seekEnd - 1);
    if (newSeek != (int)currentMode->pos[0]) {
      currentMode->pos[0] = (unsigned int)newSeek;
      if (allowEncWrite) Encoder[0].writeCounter((int32_t)newSeek);
    }
    if (newSeek != GLOB.seek) {
      GLOB.seek = newSeek;
      currentMode->pos[0] = newSeek;
      if (sampleIsLoaded && previewPlaysOnSelect() && !g_peakScan.active) {
        yield();
        previewSample(false, true);
      }
    }

    int newSeekEnd = constrain((int)currentMode->pos[2], (int)GLOB.seek + 1, 100);
    if (newSeekEnd != (int)currentMode->pos[2] && allowEncWrite) {
      Encoder[1].writeCounter((int32_t)newSeekEnd);
      currentMode->pos[2] = (unsigned int)newSeekEnd;
    }
    if (newSeekEnd != GLOB.seekEnd) {
      GLOB.seekEnd = newSeekEnd;
      currentMode->pos[2] = newSeekEnd;
      if (sampleIsLoaded && previewPlaysOnSelect() && !g_peakScan.active) {
        yield();
        previewSample(false, true);
      }
    }
  }

  // ---- Encoder 3: combined browser ([../], dirs, files) -------------------
  if (allowEncWrite && maxList != lastSyncedMaxList) {
    Encoder[3].writeMin((int32_t)1);
    Encoder[3].writeMax((int32_t)maxList);
    lastSyncedMaxList = maxList;
  }

  if ((int)lastEncoder3Value_forShowWave != encoderSampleValue) {
    lastEncoder3Value_forShowWave = encoderSampleValue;
    if (!selectedIsFile) {
      stopPeakScan();
      peakIndex = 0;
      stopSdPreviewAndWait();
      sampleIsLoaded = false;
      firstcheck = true;
      nofile = false;
    }
  }

  if (sampleChanged) {
    fileIdx = encoderSampleValue;
    SMP.wav[ch].oldID = 0;
    SMP.wav[ch].fileID = (unsigned int)fileIdx;

    yield();
    stopSdPreviewAndWait();
    sampleIsLoaded = false;
    firstcheck = true;
    nofile = false;

    previewCache.valid = false;
    // seek already reset at the top of this frame (before leftover encoder values apply)

    if (g_suppressNextWavPreviewAfterFolderNav) {
      g_suppressNextWavPreviewAfterFolderNav = false;
      // Still bind the landed-on file so loadWav works without another encoder turn.
      if (selectedIsFile) commitCurrentBrowsePathToChannel(ch);
    } else if (previewPlaysOnSelect()) {
      // Audition immediately — do not wait for the file peak scan (SD bus is exclusive).
      sampleIsLoaded = true;
      previewSampleNow();
    } else {
      // SYNC-while-playing / PRESS: no audition, but still bind the selected file path
      // so encoder-2 loadWav works on empty voices and doesn't reload a stale path.
      commitCurrentBrowsePathToChannel(ch);
      char peakPath[160];
      if (buildCurrentBrowseSamplePath(peakPath, sizeof(peakPath))) {
        startPeakScan(peakPath);
      }
      sampleIsLoaded = true;
      lastPeakScanKey = (ch << 16) | encoderSampleValue;
    }
  }

  // After ON preview (or on re-entry): build the matrix from the file if still empty.
  int peakScanKey = (ch << 16) | encoderSampleValue;
  if (selectedIsFile && peakIndex == 0 && !g_peakScan.active && !playSdWav1.isPlaying()
      && !previewIsPlaying && !g_queuedSdPreview && lastPeakScanKey != peakScanKey) {
    lastPeakScanKey = peakScanKey;
    char peakPath[160];
    if (buildCurrentBrowseSamplePath(peakPath, sizeof(peakPath))) {
      startPeakScan(peakPath);
      sampleIsLoaded = true;
    }
  }
  
  if (selectedIsFile && !playSdWav1.isPlaying() && !previewIsPlaying && !g_queuedSdPreview) {
    servicePeakScan(4096);
    yield();
  }

  // Safety clamp
  if (GLOB.seekEnd > 100) {
    GLOB.seekEnd = 100;
    currentMode->pos[2] = GLOB.seekEnd;
    if (allowEncWrite) Encoder[1].writeCounter((int32_t)GLOB.seekEnd);
  }
  
  // Display peaks after encoder processing, or folder depth when a directory row is selected
  if (selectedIsFile) {
    refreshPeaksDisplay();
  } else {
    drawSampleBrowserDepthVisual(ch);
  }

  // Overlay: show the current combined browse selection from the last encoder.
  static int scrollSelectionOffset = 0;
  static unsigned long nextSelectionStepMs = 0;
  static int lastOverlayPos3 = -1;
  static bool overlayInit = false;
  static int selectionDir = 1;  // 1 forward, -1 backward

  auto textPixelWidth = [](const char* text) {
    int w = 0;
    for (int i = 0; text[i] != '\0'; i++) {
      char c = text[i];
      if (c < 32 || c > 126) continue;
      w += alphabet[c - 32][0] + 1;
    }
    return max(0, w - 1);  // No trailing spacer is drawn after the last glyph.
  };

  auto renderLine = [&](const char* text, int y, CRGB color, int& offset, int& dir, unsigned long& nextStepMs, bool reserveLoadedMark = false) {
    int viewStart = 1;
    // Leave columns for a right-side ">" when the browse row is the loaded sample.
    int viewEnd = reserveLoadedMark ? max(1, (int)maxX - 4) : (int)maxX;
    int viewWidth = viewEnd - viewStart + 1;
    int width = textPixelWidth(text);
    const int initialStartX = viewStart;

    // Measure the actual pixels against this panel's available columns.
    // Short strings can overflow too; long strings can fit on a wide panel.
    if (width <= viewWidth) {
      drawText(text, initialStartX, y, color);
      offset = 0;
      dir = 1;
      nextStepMs = millis() + 300;
      return;
    }

    // Scroll ping-pong: animate until last char is at viewEnd, wait, animate back until first char is at initialStartX, wait, repeat
    // offset represents pixels scrolled: when offset=0, startX=initialStartX
    // To get last char to viewEnd: startX + width - 1 = viewEnd, so startX = viewEnd + 1 - width
    // Since startX = initialStartX - offset, we have: initialStartX - offset = viewEnd + 1 - width
    // So: offset = initialStartX + width - (viewEnd + 1)
    int offsetMax = max(0, initialStartX + width - (viewEnd + 1));
    unsigned long now = millis();
    
    if (now >= nextStepMs) {
      if (dir > 0) {
        // Scroll left until the last glyph reaches the text field edge
        offset++;
        if (offset >= offsetMax) {
          offset = offsetMax;
          dir = -1;
          nextStepMs = now + 500;  // pause at end
        } else {
          nextStepMs = now + 50;  // scroll speed (2x)
        }
      } else {
        // Scroll right until the first glyph returns to initialStartX
        offset--;
        if (offset <= 0) {
          offset = 0;
          dir = 1;
          nextStepMs = now + 500;  // pause at start
        } else {
          nextStepMs = now + 50;  // scroll speed (2x)
        }
      }
    }
    
    int startX = initialStartX - offset;
    drawText(text, startX, y, color);
  };

  {
    int currentBrowsePos = (int)currentMode->pos[3];
    static char lastBrowseSnap[128] = {0};
    static int lastOverlayCh = -1;
    if (ch != lastOverlayCh) {
      lastOverlayCh = ch;
      overlayInit = false;
    }

    if (!overlayInit) {
      overlayInit = true;
      lastOverlayPos3 = currentBrowsePos;
      strncpy(lastBrowseSnap, g_browseDir[ch], sizeof(lastBrowseSnap) - 1);
      lastBrowseSnap[sizeof(lastBrowseSnap) - 1] = 0;
    }

    bool browseDirChanged = (strcmp(lastBrowseSnap, g_browseDir[ch]) != 0);
    bool pos3Changed = (currentBrowsePos != lastOverlayPos3);
    if (browseDirChanged || pos3Changed) {
      scrollSelectionOffset = 0;
      selectionDir = 1;
      nextSelectionStepMs = millis() + 300;
      lastOverlayPos3 = currentBrowsePos;
      strncpy(lastBrowseSnap, g_browseDir[ch], sizeof(lastBrowseSnap) - 1);
      lastBrowseSnap[sizeof(lastBrowseSnap) - 1] = 0;
    }

    char selectionLabel[128];
    selectionLabel[0] = '\0';
    int ei = (int)currentMode->pos[3] - 1;
    if (ei >= 0 && ei < (int)g_wavPickCount) {
      snprintf(selectionLabel, sizeof(selectionLabel), "%s", g_wavPickName[ei]);
    } else {
      snprintf(selectionLabel, sizeof(selectionLabel), "-");
    }
    bool selectionIsFileEntry = (ei >= 0 && ei < (int)g_wavPickCount && sampleBrowserEntryTypeAt(ei) == 2);
    if (selectionIsFileEntry) {
      size_t labLen = strlen(selectionLabel);
      if (labLen > 4) {
        char *ext = selectionLabel + (labLen - 4);
        if (ext[0] == '.' && (ext[1] == 'w' || ext[1] == 'W') &&
            (ext[2] == 'a' || ext[2] == 'A') && (ext[3] == 'v' || ext[3] == 'V')) {
          *ext = '\0';
        }
      }
    }
    CRGB selectionColor = selectionIsFileEntry
        ? fileSizeToColor(g_wavPickSize[ei])
        : CRGB(255, 255, 0);
    // Loaded mark: browse row matches the path last written into the voice buffer
    // (not samplePathRel — that follows browse/preview).
    bool selectionIsLoaded = false;
    if (selectionIsFileEntry && voiceLoadedPathRel[ch][0] && ei >= 0 && ei < (int)g_wavPickCount) {
      char browseRel[128];
      if (g_browseDir[ch][0]) {
        snprintf(browseRel, sizeof(browseRel), "%s/%s", g_browseDir[ch], g_wavPickName[ei]);
      } else {
        snprintf(browseRel, sizeof(browseRel), "%s", g_wavPickName[ei]);
      }
      selectionIsLoaded = (strcasecmp(browseRel, voiceLoadedPathRel[ch]) == 0);
    }
    renderLine(selectionLabel, 12, selectionColor, scrollSelectionOffset, selectionDir, nextSelectionStepMs, selectionIsLoaded);
    if (selectionIsLoaded) {
      // 3px ">" flush-right on the filename row (x=maxX-2 .. maxX).
      drawText(">", max(1, (int)maxX - 2), 12, UI_WHITE);
    }
  }
  
  yield(); // Yield at end of function to maintain responsiveness
}

static uint16_t g_pendingSp0CopyMask = 0;
static bool g_pendingSampleLoadAutosave = false;

static bool sampleLoadProgressAllowed() {
  return !isNowPlaying;
}

static void requestDeferredSp0Copy(unsigned int channel) {
  if (channel < 1 || channel > 8) return;
  g_pendingSp0CopyMask |= (uint16_t)(1u << channel);
}

static void sampleLoadUiThrottled(uint8_t percent, bool enable, uint8_t &lastDrawn) {
  if (!enable || !sampleLoadProgressAllowed()) return;
  extern void drawSampleLoadOverlay(uint8_t progressPercent);
  extern void FastLEDshow();
  if (percent > 100) percent = 100;
  if (lastDrawn == 255 || percent >= 100 || percent >= lastDrawn + 2) {
    lastDrawn = (percent >= 100) ? 100 : percent;
    drawSampleLoadOverlay(percent);
    FastLEDshow();
    yield();
  }
}

void requestDeferredSampleLoadAutosave() {
  g_pendingSampleLoadAutosave = true;
}

FLASHMEM void servicePendingSamplePersist() {
  if (isNowPlaying) return;
  extern bool midiTransportStartPending();
  if (midiTransportStartPending()) return;
  extern bool sdIoAudioSettled();
  if (!sdIoAudioSettled()) return;
  if (g_pendingSp0CopyMask) {
    sdIoBeginAudioSafe();
    for (unsigned int ch = 1; ch <= 8; ch++) {
      if (g_pendingSp0CopyMask & (uint16_t)(1u << ch)) {
        g_pendingSp0CopyMask &= (uint16_t)~(1u << ch);
        copySampleToSamplepack0(ch, false);
        saveSp0StateToEEPROM();
      }
    }
    sdIoEndAudioSafe();
  }
  if (g_pendingSampleLoadAutosave) {
    g_pendingSampleLoadAutosave = false;
    extern void autoSave();
    autoSave();
  }
}

// Copy currently loaded sample to samplepack 0
FLASHMEM void copySampleToSamplepack0(unsigned int channel, bool showLoadProgress) {
  if (channel < 1 || channel >= maxFiles) return;
  if (isNowPlaying) {
    // SD write of a full voice WAV will underrun other voices. RAM is already live.
    requestDeferredSp0Copy(channel);
    SMP.sp0Active[channel] = true;
    return;
  }
  stopSdPreviewAndWait();
  
  // Ensure kits/0 directory exists
  if (!SD.exists("kits")) SD.mkdir("kits");
  if (!SD.exists("kits/0")) SD.mkdir("kits/0");
  
  char outputPath[50];
  snprintf(outputPath, sizeof(outputPath), "kits/0/%d.wav", channel);
  
  // Remove existing file if it exists
  if (SD.exists(outputPath)) {
    SD.remove(outputPath);
  }
  
  // Open new file for writing
  File outFile = SD.open(outputPath, FILE_WRITE);
  if (!outFile) {
    return;
  }
  
  // Get sample data size
  uint32_t sampleCount = loadedSampleLen[channel];  // number of int16_t samples
  uint32_t dataSize = sampleCount * sizeof(int16_t);  // size in bytes
  
  // Write complete WAV header with correct sizes
  uint32_t sampleRate = (uint32_t)AUDIO_SAMPLE_RATE_EXACT;  // Convert to integer
  uint32_t byteRate = sampleRate * 1 * 16 / 8;  // mono, 16-bit
  uint8_t blockAlign = 1 * 16 / 8;  // mono, 16-bit
  
  // WAV header (44 bytes) with correct file size
  uint8_t header[44] = {
    'R', 'I', 'F', 'F',
    (uint8_t)((dataSize + 36) & 0xff), (uint8_t)(((dataSize + 36) >> 8) & 0xff),
    (uint8_t)(((dataSize + 36) >> 16) & 0xff), (uint8_t)(((dataSize + 36) >> 24) & 0xff),  // file size - 8
    'W', 'A', 'V', 'E',
    'f', 'm', 't', ' ',
    16, 0, 0, 0,  // PCM chunk size
    1, 0,         // Audio format (1 = PCM)
    1, 0,         // num channels (mono)
    (uint8_t)(sampleRate & 0xff), (uint8_t)((sampleRate >> 8) & 0xff),
    (uint8_t)((sampleRate >> 16) & 0xff), (uint8_t)((sampleRate >> 24) & 0xff),
    (uint8_t)(byteRate & 0xff), (uint8_t)(((byteRate) >> 8) & 0xff),
    (uint8_t)((byteRate >> 16) & 0xff), (uint8_t)((byteRate >> 24) & 0xff),
    blockAlign, 0,
    16, 0,  // bits per sample
    'd', 'a', 't', 'a',
    (uint8_t)(dataSize & 0xff), (uint8_t)((dataSize >> 8) & 0xff),
    (uint8_t)((dataSize >> 16) & 0xff), (uint8_t)((dataSize >> 24) & 0xff)  // data chunk size
  };
  
  outFile.write(header, 44);
  
  // Write the sample data from RAM in audio-safe chunks
  uint8_t* dataPtr = reinterpret_cast<uint8_t*>(sampled[channel]);
  const size_t CHUNK_SIZE = sdIoChunkSize();

  uint8_t sp0ProgLast = 255;
  if (showLoadProgress && dataSize == 0) {
    sampleLoadUiThrottled(100, true, sp0ProgLast);
  }
  for (uint32_t offset = 0; offset < dataSize; offset += CHUNK_SIZE) {
    size_t chunkSize = min(CHUNK_SIZE, (size_t)(dataSize - offset));
    outFile.write(dataPtr + offset, chunkSize);
    sdIoYieldWithMidi();
    if (showLoadProgress && dataSize > 0) {
      uint32_t done = offset + (uint32_t)chunkSize;
      if (done > dataSize) done = dataSize;
      uint8_t pct = (uint8_t)(80u + (uint32_t)done * 20u / dataSize);
      if (pct > 100) pct = 100;
      sampleLoadUiThrottled(pct, true, sp0ProgLast);
    }
  }
  if (showLoadProgress) {
    sampleLoadUiThrottled(100, true, sp0ProgLast);
  }

  outFile.close();
  
  // Mark this channel as using samplepack 0
  SMP.sp0Active[channel] = true;
}

// Reverse the preview sample (channel 0) in RAM - used in showWave
void reversePreviewSample() {
  extern CachedSample previewCache;
  
  if (!previewCache.valid || previewCache.lengthBytes == 0) {
    return;
  }
  
  // Reverse the byte array in sampled[0]
  uint8_t* buffer = sampled[0];
  int numSamples = previewCache.lengthBytes / 2;  // Number of 16-bit samples
  
  // Reverse as int16_t samples (not individual bytes)
  int16_t* sampleBuffer = (int16_t*)buffer;
  for (int i = 0; i < numSamples / 2; i++) {
    int16_t temp = sampleBuffer[i];
    sampleBuffer[i] = sampleBuffer[numSamples - 1 - i];
    sampleBuffer[numSamples - 1 - i] = temp;
  }
  
  // Flip the peak visualization values array
  extern int peakIndex;
  extern float peakValues[];
  
  for (int i = 0; i < peakIndex / 2; i++) {
    float temp = peakValues[i];
    peakValues[i] = peakValues[peakIndex - 1 - i];
    peakValues[peakIndex - 1 - i] = temp;
  }
  
  // Swap seek and seekEnd positions (they're now reversed)
  int tempSeek = GLOB.seek;
  GLOB.seek = 100 - GLOB.seekEnd;
  GLOB.seekEnd = 100 - tempSeek;
  
  // Update encoder positions to match
  extern Mode* currentMode;
  currentMode->pos[0] = GLOB.seek;
  currentMode->pos[2] = GLOB.seekEnd;
  
  extern i2cEncoderLibV2 Encoder[];
  if (encoderI2cWritesAllowed()) {
    Encoder[0].writeCounter((int32_t)GLOB.seek);
    Encoder[1].writeCounter((int32_t)GLOB.seekEnd);
  }
  
  previewSample(false, previewPlaysOnSelect());
}

// Copy the preview sample (channel 0) to the target channel
FLASHMEM bool loadPreviewToChannel(unsigned int targetChannel, bool showLoadProgress) {
  if (targetChannel < 1 || targetChannel >= maxFiles) {
    return false;
  }

  stopSdPreviewAndWait();

  uint8_t loadProgLast = 255;
  const bool showProg = showLoadProgress && sampleLoadProgressAllowed();

  extern CachedSample previewCache;

  // If browse selection never ran previewSample (SYNC+playing / PRESS), samplePathRel
  // may be empty or still pointing at an older file — bind the current SET_WAV row first.
  commitCurrentBrowsePathToChannel((int)GLOB.currentChannel);

  bool pathMismatch =
      (SMP.samplePathRel[GLOB.currentChannel][0] == 0) ||
      (strcasecmp(previewCache.pathRel, SMP.samplePathRel[GLOB.currentChannel]) != 0);
  bool needToLoadPreview = (!previewCache.valid || previewCache.lengthBytes == 0 || pathMismatch);

  // If preview cache is not valid, ensure the sample is loaded first
  if (needToLoadPreview) {
    char OUTPUTf[160];
    OUTPUTf[0] = '\0';
    buildSamplePath(0, 0, OUTPUTf, sizeof(OUTPUTf));
    if (!OUTPUTf[0] && !buildCurrentBrowseSamplePath(OUTPUTf, sizeof(OUTPUTf))) {
      return false;
    }

    sdIoYield();
    File previewFile = SD.open(OUTPUTf);
    if (!previewFile) {
      return false;
    }
    beginChannelSampleReload(0);

    if (showProg) {
      drawSampleLoadOverlay(4);
      FastLEDshow();
    }

    int fileSize = previewFile.size();
    uint32_t dataStart = 44, dataSize = 0;
    if (!findWavDataChunk(previewFile, dataStart, dataSize)) {
      dataStart = 44;
      dataSize = (uint32_t)max(0, fileSize - 44);
    }

    // All samples are 44.1kHz Mono - no need to check sample rate
    // For 44.1kHz, the original code used rate = 3 (byte 0x44 at offset 24)
    int rate = 3;  // 44.1kHz Mono (original mapping: byte 68 = 0x44)

    // Load data chunk into preview RAM (channel 0) — not a live play voice during SET_WAV load
    previewFile.seek(dataStart);
    int plen = 0;
    const size_t LPREVIEW_CHUNK = sdIoChunkSize();
    int chunkCount = 0;
    int maxToRead = (int)min((uint32_t)sizeof(sampled[0]), dataSize);
    while (plen < maxToRead) {
      size_t toRead = min(LPREVIEW_CHUNK, (size_t)(maxToRead - plen));
      size_t bytesRead = previewFile.read(&sampled[0][plen], toRead);
      if (bytesRead == 0) break;
      plen += (int)bytesRead;
      sdIoYield();
      chunkCount++;
      if (showProg && maxToRead > 0 && (chunkCount % 2) == 0) {
        uint8_t pct = (uint8_t)(4u + (uint32_t)plen * 62u / (uint32_t)maxToRead);
        sampleLoadUiThrottled(pct, true, loadProgLast);
      }
    }
    if (showProg && maxToRead > 0) {
      sampleLoadUiThrottled(66, true, loadProgLast);
    }
    previewFile.close();
    endChannelSampleReload(0);
    
    // Update cache
    if (SMP.samplePathRel[GLOB.currentChannel][0]) {
      strncpy(previewCache.pathRel, SMP.samplePathRel[GLOB.currentChannel], sizeof(previewCache.pathRel) - 1);
      previewCache.pathRel[sizeof(previewCache.pathRel) - 1] = 0;
    }
    previewCache.lengthBytes = plen;
    previewCache.rate = rate;
    previewCache.valid = true;
    previewCache.plen = plen;
    if (plen < 2) {
      previewCache.valid = false;
      return false;
    }
  } else if (showProg) {
    drawSampleLoadOverlay(50);
    FastLEDshow();
  }

  if (previewCache.lengthBytes < 2) {
    return false;
  }

  // Calculate the trimmed portion based on seek/seekEnd
  int numSamples = previewCache.lengthBytes / 2;  // Total samples in preview
  const auto window = toern_sample::window(numSamples, GLOB.seek, GLOB.seekEnd);
  int startSample = (int)window.first;
  int endSample = (int)window.end;
  
  int trimmedSamples = endSample - startSample;
  
  // Mute target voice before rewriting its live buffer (no full-slot memset).
  beginChannelSampleReload(targetChannel);

  int16_t* previewBuffer = (int16_t*)sampled[0];
  int16_t* targetBuffer = (int16_t*)sampled[targetChannel];
  int bufferSamples = (int)(sizeof(sampled[targetChannel]) / 2);
  int samplesRead = trimmedSamples;
  if (samplesRead < 0) samplesRead = 0;
  if (samplesRead > bufferSamples) samplesRead = bufferSamples;

  const int copyBurst = (isNowPlaying || sdIoKeepAudioFed) ? 256 : 4096;
  int copied = 0;
  while (copied < samplesRead) {
    int n = samplesRead - copied;
    if (n > copyBurst) n = copyBurst;
    memcpy(targetBuffer + copied, previewBuffer + startSample + copied, (size_t)n * sizeof(int16_t));
    copied += n;
    sdIoYield();
  }
  
  loadedSampleRate[targetChannel] = previewCache.rate;
  // Add small zero-tail pad (see loadSample()) to reduce end-clicks through FX chain.
  const int END_PAD_SAMPLES = 1024;
  int pad = END_PAD_SAMPLES;
  if (pad > (bufferSamples - samplesRead)) pad = (bufferSamples - samplesRead);
  
  if (pad > 0 && (samplesRead + pad) <= bufferSamples) {
    memset(&sampled[targetChannel][samplesRead * 2], 0, pad * 2);
  }
  
  int playLen = samplesRead + pad;

  loadedSampleLen[targetChannel] = playLen;
  samplerAddSample(targetChannel, 36, targetBuffer, playLen, rateFactor);
  channelDirection[targetChannel] = 1;
  endChannelSampleReload(targetChannel);

  if (showProg) {
    sampleLoadUiThrottled(78, true, loadProgLast);
  }

  SMP.wav[targetChannel].oldID = SMP.wav[GLOB.currentChannel].oldID;
  SMP.wav[targetChannel].fileID = SMP.wav[GLOB.currentChannel].fileID;
  strncpy(SMP.samplePathRel[targetChannel], SMP.samplePathRel[GLOB.currentChannel], 127);
  SMP.samplePathRel[targetChannel][127] = 0;
  setVoiceLoadedPathRel((int)targetChannel, SMP.samplePathRel[targetChannel]);
  return true;
}

void soloRandomPreviewCurrentVoice() {
  int ch = constrain((int)GLOB.currentChannel, 1, 8);

  char stored[128];
  if (!soloRandomPickPath(stored, sizeof(stored))) return;

  char OUTPUTf[160];
  if (!soloRandomBuildPlayPath(stored, OUTPUTf, sizeof(OUTPUTf))) return;
  if (!OUTPUTf[0]) return;

  // Index already filtered empty files. Do not SD.open/exists here — that
  // races the audio ISR when the 3rd encoder is spun.
  soloRandomCommitPathToChannel(ch, OUTPUTf);

  stopPeakScan();
  GLOB.seek = 0;
  GLOB.seekEnd = 100;
  previewCache.valid = false;
  previewCache.lengthBytes = 0;
  previewCache.plen = 0;

  requestSdPreview(OUTPUTf);
}

// Step through the fixed random playlist (±1), then preview.
void soloRandomStepAndPreview(int delta) {
  if (!soloRandomStepPlaylist(delta)) return;
  soloRandomPreviewCurrentVoice();
}

void soloRandomLoadLastPreview() {
  int ch = constrain((int)GLOB.currentChannel, 1, 8);
  const char* stored = soloRandomGetLastPreviewPath();
  if (!stored || !stored[0]) return;

  char OUTPUTf[160];
  if (!soloRandomBuildPlayPath(stored, OUTPUTf, sizeof(OUTPUTf))) return;
  if (!OUTPUTf[0]) return;

  // Stop SD preview BEFORE any further SD.open (eDMA bus fault if they overlap).
  g_queuedSdPreview = false;
  stopSdPreviewAndWait();
  previewIsPlaying = false;

  soloRandomCommitPathToChannel(ch, OUTPUTf);

  GLOB.seek = 0;
  GLOB.seekEnd = 100;
  previewCache.valid = false;
  previewCache.lengthBytes = 0;
  previewCache.plen = 0;

  preventPaintUnpaint = true;
  sdIoBeginAudioSafe();
  bool loaded = loadPreviewToChannel((unsigned int)ch, !isNowPlaying);
  if (loaded) {
    copySampleToSamplepack0((unsigned int)ch, !isNowPlaying);
    if (!isNowPlaying) {
      saveSp0StateToEEPROM();
      flushSettingsBackupNow();
    }
  }
  sdIoEndAudioSafe();
  preventPaintUnpaint = false;
}
