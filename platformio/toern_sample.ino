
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
  unsigned column = 0;
  uint32_t columnEnd = 0;
  int windowPeak = 0;
};

static PeakScanState g_peakScan;
static bool g_previewPeakCapture = false;
static uint32_t g_previewPeakFrames = 0;
static uint32_t g_previewPeakSample = 0;
static unsigned g_previewPeakColumn = 0;
static uint32_t g_previewPeakColumnEnd = 0;
static int g_previewPeakWindow = 0;
extern Mode set_Wav;
extern Mode *currentMode;

extern "C" bool toernPreviewPeaksWanted() {
  return g_previewPeakCapture;
}

extern "C" void toernPreviewPeaksBegin(uint32_t frames) {
  g_previewPeakFrames = frames;
  g_previewPeakSample = 0;
  g_previewPeakColumn = 0;
  g_previewPeakWindow = 0;
  g_previewPeakColumnEnd = frames ? toern_sample::columnEnd(frames, 0, maxX) : 0;
  peakIndex = 0;
  memset(peakValues, 0, sizeof(peakValues));
}

extern "C" void toernPreviewPeakSample(int16_t sample) {
  if (!g_previewPeakCapture || !g_previewPeakFrames || g_previewPeakColumn >= maxX) return;
  const int value = sample;
  const int magnitude = value < 0 ? -value : value;
  if (magnitude > g_previewPeakWindow) g_previewPeakWindow = magnitude;
  ++g_previewPeakSample;
  while (g_previewPeakColumn < maxX && g_previewPeakSample >= g_previewPeakColumnEnd) {
    peakValues[g_previewPeakColumn++] = g_previewPeakWindow / 32768.0f;
    peakIndex = g_previewPeakColumn;
    g_previewPeakColumnEnd = toern_sample::columnEnd(g_previewPeakFrames, g_previewPeakColumn, maxX);
    if (g_previewPeakColumnEnd > g_previewPeakSample) g_previewPeakWindow = 0;
  }
  if (g_previewPeakSample >= g_previewPeakFrames) g_previewPeakCapture = false;
}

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
    // stop() detaches PCM and the file synchronously. The audio callback
    // renders the release without accessing either source.
    sdPreviewFade.fadeOut(3);
    playSdWav1.stop();
  }
  envelope0.noteOff();
}

static void stopWholeFilePreview();

static void stopSdPreviewNow() {
  g_previewPeakCapture = false;
  stopWholeFilePreview();
  stopPeakScan();
  stopSdPreviewIfPlaying();
  previewIsPlaying = false;
}

// Any main-loop SD walk (directory listing) must not run under the preview's ISR reads.
void stopSdPreviewForSdAccess() {
  g_queuedSdPreview = false;
  stopSdPreviewNow();
}

static bool g_previewPeakCaptureArm = false;

static void startSdPreviewNow(const char *path) {
  if (!path || !path[0]) return;
  g_queuedSdPreview = false;
  stopSdPreviewNow();
  updatePreviewVolume();
  previewIsPlaying = true;
  sampleIsLoaded = true;
  sdPreviewFade.fadeIn(2); // a file that opens off zero would click
  g_previewPeakCapture = g_previewPeakCaptureArm;
  g_previewPeakCaptureArm = false;
  if (!playSdWav1.play(path)) {
    g_previewPeakCapture = false;
    previewIsPlaying = false;
  }
}

// Whole-file browse plays from a RAM ring filled a little at a time. Playback
// starts after a short prime. The 32-column waveform is built from those same
// reads, and a file that fits in the preview slot stays in RAM for seek changes.
struct WholeFilePreview {
  File f;
  bool active = false;
  bool playAudio = false;
  bool keepPeaks = false;
  bool started = false;
  char path[160] = {0};
  char rel[128] = {0};
  uint32_t dataStart = 0;
  uint32_t framesTotal = 0;
  uint32_t framesRead = 0;
  uint32_t capacity = 0;
};
static WholeFilePreview g_wholePreview;
static volatile uint32_t g_wholeWritten = 0;
static volatile uint32_t g_wholePlayed = 0;
static volatile bool g_wholeEof = false;
static float g_wholePeakCache[32];
static char g_wholePeakPath[160];
static unsigned g_wholePeakCacheWidth = 0;
static bool g_wholePeakCacheValid = false;
static const uint32_t kWholePreviewPrimeBytes = 8192;
static const uint32_t kWholePreviewFrameBytes = 16384;

static void rememberWholePeaks(const char *path) {
  if (!path || peakIndex < (int)maxX) return;
  memcpy(g_wholePeakCache, peakValues, maxX * sizeof(float));
  strncpy(g_wholePeakPath, path, sizeof(g_wholePeakPath) - 1);
  g_wholePeakPath[sizeof(g_wholePeakPath) - 1] = 0;
  g_wholePeakCacheWidth = maxX;
  g_wholePeakCacheValid = true;
}

static bool restoreWholePeaks(const char *path) {
  if (!g_wholePeakCacheValid || g_wholePeakCacheWidth != maxX || !path ||
      strcasecmp(g_wholePeakPath, path)) return false;
  memcpy(peakValues, g_wholePeakCache, maxX * sizeof(float));
  peakIndex = (int)maxX;
  return true;
}

static void stopWholeFilePreview() {
  if (g_wholePreview.f) g_wholePreview.f.close();
  g_wholePreview.active = false;
  g_wholePreview.playAudio = false;
  g_wholePreview.started = false;
  g_wholeEof = true;
}

static void publishWholePreviewCache() {
  if (!g_wholePreview.rel[0] || g_wholePreview.framesTotal == 0) return;
  if (g_wholePreview.framesTotal > g_wholePreview.capacity) return;
  if (g_wholePreview.framesRead < g_wholePreview.framesTotal) return;
  previewCache.sourceFrames = g_wholePreview.framesTotal;
  previewCache.firstFrame = 0;
  previewCache.lengthBytes = previewCache.plen = g_wholePreview.framesTotal * 2;
  previewCache.rate = 3;
  previewCache.reversed = false;
  previewCache.peakFirst = 0;
  previewCache.peakEnd = g_wholePreview.framesTotal;
  previewCache.peakWidth = peakIndex >= (int)maxX ? maxX : 0;
  snprintf(previewCache.pathRel, sizeof(previewCache.pathRel), "%s", g_wholePreview.rel);
  previewCache.valid = true;
}

static bool readPreviewWavInfo(File &f, uint32_t &dataStart, uint32_t &frames, bool &nativeMono) {
  nativeMono = false;
  dataStart = 0;
  frames = 0;
  uint8_t hdr[12];
  if (!f.seek(0) || f.read(hdr, sizeof(hdr)) != (int)sizeof(hdr)) return false;
  if (!(hdr[0] == 'R' && hdr[1] == 'I' && hdr[2] == 'F' && hdr[3] == 'F' &&
        hdr[8] == 'W' && hdr[9] == 'A' && hdr[10] == 'V' && hdr[11] == 'E')) return false;
  const uint32_t fileSize = f.size();
  uint16_t format = 0, channels = 0, bits = 0;
  uint32_t rate = 0;
  bool gotFmt = false;
  if (!f.seek(12)) return false;
  for (uint32_t iterations = 0; f.available() && iterations < 100; ++iterations) {
    char id[4];
    uint8_t szb[4];
    if (f.read((uint8_t *)id, 4) != 4 || f.read(szb, 4) != 4) return false;
    const uint32_t sz = (uint32_t)szb[0] | ((uint32_t)szb[1] << 8) | ((uint32_t)szb[2] << 16) | ((uint32_t)szb[3] << 24);
    const uint32_t pos = f.position();
    if (sz > fileSize || pos + sz > fileSize) return false;
    if (id[0] == 'f' && id[1] == 'm' && id[2] == 't' && id[3] == ' ') {
      uint8_t fmt[16];
      if (sz < 16 || f.read(fmt, sizeof(fmt)) != (int)sizeof(fmt)) return false;
      format = (uint16_t)fmt[0] | ((uint16_t)fmt[1] << 8);
      channels = (uint16_t)fmt[2] | ((uint16_t)fmt[3] << 8);
      rate = (uint32_t)fmt[4] | ((uint32_t)fmt[5] << 8) | ((uint32_t)fmt[6] << 16) | ((uint32_t)fmt[7] << 24);
      bits = (uint16_t)fmt[14] | ((uint16_t)fmt[15] << 8);
      gotFmt = true;
    } else if (id[0] == 'd' && id[1] == 'a' && id[2] == 't' && id[3] == 'a') {
      dataStart = pos;
      frames = sz / 2;
      nativeMono = gotFmt && format == 1 && channels == 1 && bits == 16 && rate == 44100;
      return frames > 0;
    }
    const uint32_t next = pos + sz + (sz & 1);
    if (next > fileSize || !f.seek(next)) return false;
  }
  return false;
}

static void feedWholePreviewPeaks(const int16_t *samples, uint32_t count) {
  if (g_wholePreview.keepPeaks) return;
  g_previewPeakCapture = true;
  for (uint32_t i = 0; i < count; ++i) toernPreviewPeakSample(samples[i]);
  g_previewPeakCapture = false;
}

static void serviceWholeFilePreview(uint32_t maxBytes) {
  if (!g_wholePreview.active) return;
  static DMAMEM int16_t peakBuf[2048];
  auto *ring = reinterpret_cast<int16_t *>(sampled[0]);
  uint32_t budget = maxBytes;
  while (budget >= 2 &&
         g_wholePreview.framesRead < g_wholePreview.framesTotal) {
    uint32_t framesWanted = min(budget / 2, (uint32_t)(sizeof(peakBuf) / sizeof(peakBuf[0])));
    int16_t *dst = peakBuf;
    if (g_wholePreview.playAudio) {
      const uint32_t stored = g_wholePreview.framesRead - g_wholePlayed;
      if (stored >= g_wholePreview.capacity) break;
      framesWanted = min(framesWanted, g_wholePreview.capacity - stored);
      const uint32_t ringIndex = g_wholePreview.framesRead % g_wholePreview.capacity;
      framesWanted = min(framesWanted, g_wholePreview.capacity - ringIndex);
      dst = ring + ringIndex;
    }
    framesWanted = min(framesWanted, g_wholePreview.framesTotal - g_wholePreview.framesRead);
    if (!framesWanted) break;
    const int n = g_wholePreview.f ? g_wholePreview.f.read((uint8_t *)dst, (int)(framesWanted * 2)) : 0;
    if (n < 2 || (n & 1)) {
      // Truncated PCM or failed card. Never publish partial peaks or retry forever.
      if (g_wholePreview.playAudio) {
        if (g_wholePreview.started) playSdWav1.stop();
        previewIsPlaying = false;
        sampleIsLoaded = false;
      }
      stopWholeFilePreview();
      return;
    }
    const uint32_t got = (uint32_t)n / 2;
    feedWholePreviewPeaks(dst, got);
    g_wholePreview.framesRead += got;
    if (g_wholePreview.playAudio) g_wholeWritten = g_wholePreview.framesRead;
    budget -= got * 2;
    sdIoYield();
  }
  if (g_wholePreview.framesRead >= g_wholePreview.framesTotal) {
    g_wholeEof = true;
    if (!g_wholePreview.keepPeaks) rememberWholePeaks(g_wholePreview.path);
    publishWholePreviewCache();
    if (g_wholePreview.f) g_wholePreview.f.close();
    if (!g_wholePreview.playAudio) g_wholePreview.active = false;
  }
  if (g_wholePreview.playAudio && g_wholePreview.started && !playSdWav1.isPlaying()) {
    if (g_wholePreview.f) g_wholePreview.f.close();
    g_wholePreview.active = false;
    g_wholePreview.playAudio = false;
    g_wholePreview.started = false;
    g_wholeEof = true;
  }
}

static void startWholeFilePreview(const char *path, bool playAudio, bool keepPeaks) {
  stopWholeFilePreview();
  if (!path || !path[0]) return;
  if (keepPeaks && !playAudio) return;
  g_wholePreview.f = SD.open(path, FILE_READ);
  if (!g_wholePreview.f) {
    if (playAudio) {
      g_previewPeakCaptureArm = !keepPeaks;
      startSdPreviewNow(path);
    }
    return;
  }
  uint32_t dataStart = 0, frames = 0;
  bool nativeMono = false;
  if (!readPreviewWavInfo(g_wholePreview.f, dataStart, frames, nativeMono) || !nativeMono ||
      !g_wholePreview.f.seek(dataStart)) {
    g_wholePreview.f.close();
    if (playAudio) {
      g_previewPeakCaptureArm = !keepPeaks;
      startSdPreviewNow(path);
    } else if (!keepPeaks) {
      startPeakScan(path);
    }
    return;
  }

  strncpy(g_wholePreview.path, path, sizeof(g_wholePreview.path) - 1);
  g_wholePreview.path[sizeof(g_wholePreview.path) - 1] = 0;
  g_wholePreview.dataStart = dataStart;
  g_wholePreview.framesTotal = frames;
  g_wholePreview.framesRead = 0;
  g_wholePreview.capacity = sizeof(sampled[0]) / 2;
  g_wholePreview.playAudio = playAudio;
  g_wholePreview.keepPeaks = keepPeaks;
  g_wholePreview.active = true;
  g_wholeWritten = 0;
  g_wholePlayed = 0;
  g_wholeEof = false;
  {
    const char *rel = path;
    if (!strncmp(path, "samples/", 8)) rel = path + 8;
    strncpy(g_wholePreview.rel, rel, sizeof(g_wholePreview.rel) - 1);
    g_wholePreview.rel[sizeof(g_wholePreview.rel) - 1] = 0;
  }
  if (!keepPeaks) {
    g_previewPeakCapture = true;
    toernPreviewPeaksBegin(frames);
    g_previewPeakCapture = false;
  }

  // Start sound from a short prime. Later frames keep reading without freezing
  // the browser or the seek encoders.
  serviceWholeFilePreview(playAudio ? kWholePreviewPrimeBytes : kWholePreviewFrameBytes);
  if (playAudio && g_wholePreview.active) {
    updatePreviewVolume();
    previewIsPlaying = true;
    sampleIsLoaded = true;
    sdPreviewFade.fadeIn(2);
    playSdWav1.playPcmLive(reinterpret_cast<int16_t *>(sampled[0]), g_wholePreview.capacity,
                           &g_wholeWritten, &g_wholePlayed, &g_wholeEof);
    g_wholePreview.started = true;
  }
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

// Pin each take in its playing voice until the archive has been verified.
// SP0 uses a separate writer so a paused SP0 job cannot block live takes.
static DMAMEM uint8_t takeSector[2048] __attribute__((aligned(32)));
static DMAMEM uint8_t sp0Sector[2048] __attribute__((aligned(32)));
static toern_kit_io::Writer<File> takeWriter(takeSector), sp0Writer(sp0Sector);
static unsigned writingTake, writingSp0;
static bool takeInvalid, sp0Invalid;
static int sp0Direction;
static uint16_t g_pendingSp0CopyMask = 0;

FLASHMEM void invalidateVoiceSave(unsigned ch) {
  if (!ch || ch >= maxFiles) return;
  if (takeFrames[ch]) {
    takeFrames[ch] = 0;
    voiceSaveNotice(true);
  }
  if (writingTake == ch) { takeInvalid = true; takeWriter.cancel(); }
  if (writingSp0 == ch) { sp0Invalid = true; sp0Writer.cancel(); }
  g_pendingSp0CopyMask &= ~(1u << ch);
}

FLASHMEM void queueVoiceTake(unsigned ch, uint32_t samples, bool saveSlot) {
  takeFrames[ch] = samples;
  if (saveSlot) g_pendingSp0CopyMask |= 1u << ch;
  if (GLOB.currentChannel == ch) {
    GLOB.seek = 0;
    GLOB.seekEnd = 100;
  }
}

FLASHMEM static bool serviceVoiceSave(bool archive) {
  using namespace toern_kit_io;
  auto &writer = archive ? takeWriter : sp0Writer;
  auto &ch = archive ? writingTake : writingSp0;
  auto &invalid = archive ? takeInvalid : sp0Invalid;
  if (!writer.busy()) {
    unsigned candidate = 1;
    for (; candidate < maxFiles; ++candidate) {
      if (archive ? takeFrames[candidate] != 0 : (g_pendingSp0CopyMask & (1u << candidate)) != 0) break;
    }
    if (candidate == maxFiles) return false;
    ch = candidate;
    invalid = false;
    const uint32_t count = archive ? takeFrames[ch] : loadedSampleLen[ch];
    if (!archive) {
      g_pendingSp0CopyMask &= ~(1u << ch);
      sp0Direction = channelDirection[ch];
    }
    if (count > FASTREC_SLOT_SAMPLES || !writer.beginVoice(ch,
        {reinterpret_cast<const int16_t *>(sampled[ch]), count, nullptr}, FILE_WRITE_BEGIN, archive)) {
      if (archive) takeFrames[ch] = 0;
      ch = 0;
      voiceSaveNotice(true);
      return true;
    }
  }
  // Direction changes physically reverse the PCM, including REC's trailing pad.
  if (!invalid) writer.setReversed(channelDirection[ch] != (archive ? 1 : sp0Direction),
                                  archive ? loadedSampleLen[ch] - takeFrames[ch] : 0);
  const auto result = writer.tick(SD);
  if (writer.busy()) return true;
  if (!invalid) {
    if (archive) takeFrames[ch] = 0;
    if (result != Result::Saved) {
      voiceSaveNotice(true);
    } else if (archive) {
      snprintf(SMP.samplePathRel[ch], 128, "recs/rec_%02u.wav", writer.takeNumber());
      sampleBrowserInvalidate();
      if (GLOB.currentChannel == ch) {
        extern void invalidateShowWaveBrowserSync();
        invalidateShowWaveBrowserSync();
        previewCache.valid = false;
        sampleIsLoaded = false;
        firstcheck = true;
      }
    } else {
      SMP.sp0Active[ch] = true;
      g_pendingSp0Eeprom = true;
    }
  }
  ch = 0;
  return true;
}


void beginChannelSampleReload(unsigned int ch) {
  if (ch >= maxFiles) return;
  extern void cancelKitSaveForSampleChange(unsigned ch);
  extern void samplePolyStopAll(int ch);
  cancelKitSaveForSampleChange(ch);
  invalidateVoiceSave(ch);
  // A pending copy refers to the old PCM, never its replacement.
  g_pendingSp0CopyMask &= (uint16_t)~(1u << ch);
  {
    toern_audio::StateGuard guard;
    channelSampleReloadBusy[ch] = true;
    for (auto *voice : samplePolyVoices[ch])
      if (voice) voice->prepareRelease();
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
void startPeakScan(const char *path) {
  stopPeakScan();
  if (g_wholePreview.active || playSdWav1.isPlaying() || g_queuedSdPreview) return;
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
  
  g_peakScan.sampleIdx = 0;
  g_peakScan.column = 0;
  g_peakScan.columnEnd = toern_sample::columnEnd(g_peakScan.totalSamples, 0, maxX);
  g_peakScan.windowPeak = 0;
  peakIndex = 0;
  memset(peakValues, 0, sizeof(peakValues));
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

  static DMAMEM uint8_t buf[8192];
  uint32_t bytesLeft = maxBytesThisCall;
  uint32_t bytesProcessed = 0;
  const uint32_t YIELD_INTERVAL = sizeof(buf);
  
  while (bytesLeft > 0 && g_peakScan.active && g_peakScan.column < maxX) {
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
      const int v = (int16_t)(buf[2*i] | (uint16_t(buf[2*i+1]) << 8));
      const int magnitude = v < 0 ? -v : v;
      g_peakScan.windowPeak = max(g_peakScan.windowPeak, magnitude);
      ++g_peakScan.sampleIdx;
      // Use the entire WAV, including files longer than the old 512 * 640 limit.
      while (g_peakScan.column < maxX && g_peakScan.sampleIdx >= g_peakScan.columnEnd) {
        peakValues[g_peakScan.column++] = g_peakScan.windowPeak / 32768.0f;
        peakIndex = g_peakScan.column;
        g_peakScan.columnEnd = toern_sample::columnEnd(g_peakScan.totalSamples, g_peakScan.column, maxX);
        if (g_peakScan.columnEnd > g_peakScan.sampleIdx) g_peakScan.windowPeak = 0;
      }
      if (g_peakScan.sampleIdx == g_peakScan.totalSamples) {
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
  stopSdPreviewNow();
  envelope0.noteOff();
  samplerRemoveSamples(0);
  previewIsPlaying = false;
  sampleIsLoaded = false;
}

static void sampleLoadUiThrottled(uint8_t percent, bool enable, uint8_t &lastDrawn);

// Both audition and load take their offsets from the original WAV. Short WAVs
// stay resident. Long WAVs cache a slice with an explicit source-frame origin.
FLASHMEM static bool preparePreviewWindow(const char *path, const char *rel,
                                         toern_sample::Window &local, bool showProg,
                                         uint8_t &lastDrawn) {
  constexpr uint32_t capacity = sizeof(sampled[0]) / 2;
  const bool same = previewCache.valid && !strcasecmp(previewCache.pathRel, rel);
  const bool reversed = same && previewCache.reversed;
  auto selected = [&](uint32_t frames) {
    return toern_sample::selection(frames, GLOB.seek, GLOB.seekEnd, reversed, capacity);
  };
  auto wanted = selected(same ? previewCache.sourceFrames : 0);
  if (!same || wanted.first < previewCache.firstFrame ||
      wanted.end > previewCache.firstFrame + previewCache.lengthBytes / 2) {
    sdIoYield();
    File previewFile = SD.open(path);
    if (!previewFile) return false;
    uint32_t dataStart = 44, dataSize = 0;
    if (!findWavDataChunk(previewFile, dataStart, dataSize)) {
      dataStart = 44;
      dataSize = previewFile.size() > 44 ? previewFile.size() - 44 : 0;
    }
    const uint32_t frames = dataSize / 2;
    wanted = selected(frames);
    // Keep a full slot around the cut so the next seek step can stay in RAM.
    toern_sample::Window cached = wanted;
    if (frames <= capacity) cached = {0, frames};
    else if (wanted.first + capacity <= frames) cached.end = wanted.first + capacity;
    else cached = {frames - capacity, frames};
    const uint32_t fileFirst = reversed ? frames - cached.end : cached.first;
    if (!frames || !previewFile.seek(dataStart + 2 * fileFirst)) {
      previewFile.close();
      return false;
    }
    const size_t bytes = (cached.end - cached.first) * 2;
    const size_t chunk = sdIoChunkSize();
    size_t plen = 0;
    beginChannelSampleReload(0);
    previewCache.valid = false;
    while (plen < bytes) {
      const size_t n = previewFile.read(&sampled[0][plen], min(chunk, bytes - plen));
      if (!n || n > bytes - plen) break;
      plen += n;
      sdIoYield();
      if (showProg) sampleLoadUiThrottled(4 + plen * 62 / bytes, true, lastDrawn);
    }
    previewFile.close();
    if (reversed && plen == bytes) {
      auto *pcm = reinterpret_cast<int16_t *>(sampled[0]);
      std::reverse(pcm, pcm + plen / 2);
    }
    endChannelSampleReload(0);
    if (plen != bytes) return false;
    snprintf(previewCache.pathRel, sizeof(previewCache.pathRel), "%s", rel);
    previewCache.sourceFrames = frames;
    previewCache.firstFrame = cached.first;
    previewCache.lengthBytes = previewCache.plen = plen;
    previewCache.rate = 3;
    previewCache.reversed = reversed;
    previewCache.peakWidth = 0;
    previewCache.valid = true;
  }
  local = {wanted.first - previewCache.firstFrame, wanted.end - previewCache.firstFrame};
  return local.end > local.first;
}

static bool previewSelectionInCache() {
  if (!previewCache.valid || !previewCache.sourceFrames) return false;
  const int ch = constrain((int)GLOB.currentChannel, 1, 8);
  const char *rel = SMP.samplePathRel[ch];
  if (!rel[0] || strcasecmp(previewCache.pathRel, rel)) return false;
  const auto wanted = toern_sample::selection(previewCache.sourceFrames, GLOB.seek, GLOB.seekEnd,
                                              previewCache.reversed, sizeof(sampled[0]) / 2);
  const uint32_t cacheEnd = previewCache.firstFrame + previewCache.lengthBytes / 2;
  return wanted.first >= previewCache.firstFrame && wanted.end <= cacheEnd;
}

FLASHMEM void previewSample(bool setMaxSampleLength, bool playAudio) {
  g_previewPlayImmediate = false;

  stopSdPreviewNow();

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

  if (setMaxSampleLength || !GLOB.seekEnd) {
    GLOB.seekEnd = currentMode->pos[2] = 100;
    if (encoderI2cWritesAllowed()) Encoder[1].writeCounter((int32_t)100);
  }

  // Whole-file browsing starts playback immediately. The 32-column waveform is
  // scanned in large reads, and the finished overview is restored after a trim.
  const bool reversed = previewCache.valid && previewCache.reversed &&
                        !strcasecmp(previewCache.pathRel, rel);
  const bool whole = !reversed && !GLOB.seek && GLOB.seekEnd == 100;
  if (whole) {
    previewCache.valid = false;
    sampleIsLoaded = true;
    // Keep the finished whole-file waveform. A trim rebinned the columns, and
    // returning to 0/100 must show that same overview again without rebuilding it.
    const bool keepPeaks = restoreWholePeaks(OUTPUTf);
    if (!keepPeaks) {
      peakIndex = 0;
      memset(peakValues, 0, sizeof(peakValues));
    }
    startWholeFilePreview(OUTPUTf, playAudio, keepPeaks);
    return;
  }
  toern_sample::Window local = {};
  uint8_t progress = 255;
  if (!preparePreviewWindow(OUTPUTf, rel, local, false, progress)) {
    peakIndex = 0;
    return;
  }
  PrevSampleRate = previewCache.rate;
  GLOB.smplen = previewCache.sourceFrames / 3;  // Legacy display units only.
  int16_t *samplePtr = reinterpret_cast<int16_t *>(sampled[0]) + local.first;
  const size_t frameCount = local.end - local.first;
  if (previewCache.peakWidth != maxX || previewCache.peakFirst != local.first ||
      previewCache.peakEnd != local.end || peakIndex != (int)maxX) {
    toern_sample::columnPeaks(samplePtr, frameCount, peakValues, maxX);
    peakIndex = previewCache.peakWidth = maxX;
    previewCache.peakFirst = local.first;
    previewCache.peakEnd = local.end;
  }
  sampleIsLoaded = true;
  if (!playAudio) return;

  updatePreviewVolume();
  sdPreviewFade.fadeIn(2);
  playSdWav1.playPcm(samplePtr, frameCount);
  previewIsPlaying = true;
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
  if (!drawNoSD()) return;
  stopSdPreviewIfPlaying();

  char OUTPUTf[64];
  
  // Probe only the requested kit. Avoid a separate SP0 directory lookup
  // and a second existence check for every voice in a regular kit.
  snprintf(OUTPUTf, sizeof(OUTPUTf), "kits/%d/%d.wav", packID, sampleID);
  if (!SD.exists(OUTPUTf)) snprintf(OUTPUTf, sizeof(OUTPUTf), "%d/%d.wav", packID, sampleID);
  if (packID != 0) SMP.sp0Active[sampleID] = false;
  File loadSample = SD.open(OUTPUTf);
  if (!loadSample && !SD.exists(OUTPUTf)) {
    loadEmptySampleToChannel(sampleID);
    return;
  }
  // IMPORTANT: do not auto-unmute on successful load.
  // Loading a sample/samplepack should preserve the user's mute states.

  

  if (!loadSample) {
    if(storageTransferIs(true,false))storageTransferFailure();
    loadEmptySampleToChannel(sampleID);
    sdIoYield();
    return;
  }
  if (packID == 0) SMP.sp0Active[sampleID] = true;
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
    } else if (packID == 0) {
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
  static bool seekPreviewPending = false;
  static elapsedMillis seekPreviewQuietMs;

  // Encoder 2 rotation is unused in SET_WAV. Range/counter: once per entry, not every frame
  // (writeMin/Max every loop on the slow encoder bus makes turning look dead).
  currentMode->pos[1] = 0;

  // Cache encoder RGB and only write when changed (showWave runs every frame).
  // Invalidate after a gap so re-entering SET_WAV refreshes rings after other modes.
  static uint32_t lastShowWaveRGB[4] = { 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF };
  static uint32_t lastShowWaveRgbMs = 0;
  static bool encRangeSynced = false;
  static int lastSyncedMaxList = -1;
  static int peakScanSelection = -1;
  uint32_t nowMs = millis();
  if (nowMs - lastShowWaveRgbMs > 50) {
    for (int i = 0; i < 4; i++) lastShowWaveRGB[i] = 0xFFFFFFFF;
    encRangeSynced = false;
    lastSyncedMaxList = -1;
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
    const int start = constrain((int)currentMode->pos[0], 0, (int)GLOB.seekEnd - 1);
    const int end = constrain((int)currentMode->pos[2], start + 1, 100);
    if (allowEncWrite && start != (int)currentMode->pos[0]) Encoder[0].writeCounter((int32_t)start);
    if (allowEncWrite && end != (int)currentMode->pos[2]) Encoder[1].writeCounter((int32_t)end);
    currentMode->pos[0] = start;
    currentMode->pos[2] = end;
    if (start != (int)GLOB.seek || end != (int)GLOB.seekEnd) {
      GLOB.seek = start;
      GLOB.seekEnd = end;
      seekPreviewQuietMs = 0;
      seekPreviewPending = sampleIsLoaded;
      // A cut already in RAM can restart immediately. An SD reload waits until
      // the knob pauses so seek turns stay responsive.
      if (sampleIsLoaded && previewSelectionInCache()) {
        seekPreviewPending = false;
        previewSample(false, previewPlaysOnSelect());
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
      peakScanSelection = -1;
      stopSdPreviewNow();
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
    stopSdPreviewNow();
    sampleIsLoaded = false;
    firstcheck = true;
    nofile = false;

    previewCache.valid = false;
    peakIndex = 0;
    peakScanSelection = -1;
    g_wholePeakCacheValid = false;
    seekPreviewPending = false;
    // seek already reset at the top of this frame (before leftover encoder values apply)

    const bool audition = !g_suppressNextWavPreviewAfterFolderNav && previewPlaysOnSelect();
    g_suppressNextWavPreviewAfterFolderNav = false;
    previewSample(false, audition);
  } else if (selectedIsFile && !sampleIsLoaded && !previewIsPlaying && !g_queuedSdPreview) {
    previewSample(false, false);
  }

  if (seekPreviewPending && seekPreviewQuietMs >= 40 && sampleIsLoaded) {
    seekPreviewPending = false;
    previewSample(false, previewPlaysOnSelect());
  }

  // One small SD slice per frame keeps playback fed and grows the waveform
  // without holding up encoder turns.
  if (g_wholePreview.active) serviceWholeFilePreview(kWholePreviewFrameBytes);
  else if (peakIndex >= (int)maxX && selectedIsFile && !GLOB.seek && GLOB.seekEnd == 100) {
    char peakPath[160];
    if (buildCurrentBrowseSamplePath(peakPath, sizeof(peakPath))) rememberWholePeaks(peakPath);
  }

  // Finish an accurate waveform only while the SD preview is idle. Encoder
  // steps must not wait for this scan, and a failed open must not retry every frame.
  if (selectedIsFile && !GLOB.seek && GLOB.seekEnd == 100 && !previewCache.valid &&
      !g_wholePreview.active && !playSdWav1.isPlaying() && !previewIsPlaying && !g_queuedSdPreview) {
    if (g_peakScan.active) servicePeakScan(65536);
    else if (peakIndex < (int)maxX && peakScanSelection != encoderSampleValue) {
      peakScanSelection = encoderSampleValue;
      char peakPath[160];
      if (buildCurrentBrowseSamplePath(peakPath, sizeof(peakPath))) startPeakScan(peakPath);
    }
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
  extern bool midiTransportStartPending();
  if (fastRecordActive || isRecording || on1QueueStarted || pendingStartFastRecord ||
      midiTransportStartPending() || playSdWav1.isPlaying() || kitSavePending()) return;
  if (serviceVoiceSave(true)) return;
  if (isNowPlaying || !sdIoAudioSettled()) return;
  if (serviceVoiceSave(false)) return;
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
  stopSdPreviewNow();
  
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
  
  stopSdPreviewNow();
  if (!previewCache.valid) {
    char path[160];
    uint8_t progress = 255;
    toern_sample::Window local;
    if (!buildCurrentBrowseSamplePath(path, sizeof(path)) ||
        !preparePreviewWindow(path, path + sizeof("samples/") - 1, local, false, progress)) return;
  }
  beginChannelSampleReload(0);
  const uint32_t frames = previewCache.lengthBytes / 2;
  auto *pcm = reinterpret_cast<int16_t *>(sampled[0]);
  std::reverse(pcm, pcm + frames);
  previewCache.firstFrame = previewCache.sourceFrames - previewCache.firstFrame - frames;
  previewCache.reversed = !previewCache.reversed;
  previewCache.peakWidth = 0;
  endChannelSampleReload(0);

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

  stopSdPreviewNow();

  uint8_t loadProgLast = 255;
  const bool showProg = showLoadProgress && sampleLoadProgressAllowed();

  extern CachedSample previewCache;

  // If browse selection never ran previewSample (SYNC+playing / PRESS), samplePathRel
  // may be empty or still pointing at an older file — bind the current SET_WAV row first.
  commitCurrentBrowsePathToChannel((int)GLOB.currentChannel);

  char path[160] = {};
  buildSamplePath(0, 0, path, sizeof(path));
  if (!path[0] && !buildCurrentBrowseSamplePath(path, sizeof(path))) return false;
  toern_sample::Window local;
  if (!preparePreviewWindow(path, SMP.samplePathRel[GLOB.currentChannel], local,
                            showProg, loadProgLast)) return false;
  const int startSample = local.first;
  const int trimmedSamples = local.end - local.first;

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
  if (targetChannel != GLOB.currentChannel)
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
  stopSdPreviewNow();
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
