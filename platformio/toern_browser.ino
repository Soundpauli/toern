// Dynamic sample browser, manifest, solo-random playlist, and SMP settings loader.

// ── Dynamic sample browser (SD): SET_WAV lists built on demand ──
// Mute-mode random (?>) uses samples/toern_wavs.txt from ETC→RSET→SD scan.
// Encoder ticks never walk directories (that races AudioPlaySdWav / eDMA).
#define SAMPLE_BROWSER_PATH_MAX 128
#define BROWSE_MAX_TMP 256
#define SAMPLE_BROWSER_MAX_ENTRIES 384
#define SAMPLE_BROWSER_ENTRY_PARENT 0
#define SAMPLE_BROWSER_ENTRY_DIR 1
#define SAMPLE_BROWSER_ENTRY_FILE 2

#define TOERN_WAV_INDEX_FILE "samples/toern_wavs.txt"
#define TOERN_WAV_INDEX_MAX 2048
#define TOERN_WAV_INDEX_PATH 96
#define TOERN_WAV_MIN_BYTES 44
#define TOERN_WAV_SCAN_DIR_STACK 64
#define SOLO_RANDOM_PLAYLIST_SIZE 32

EXTMEM char sbTmpDirs[BROWSE_MAX_TMP][SAMPLE_BROWSER_NAME_MAX];
EXTMEM char sbTmpWavs[BROWSE_MAX_TMP][SAMPLE_BROWSER_NAME_MAX];
EXTMEM uint32_t sbTmpWavSizes[BROWSE_MAX_TMP];

bool manifestLoaded = false;
uint16_t manifestFolderCount = 0;

EXTMEM char g_wavIndex[TOERN_WAV_INDEX_MAX][TOERN_WAV_INDEX_PATH];
uint16_t g_wavIndexCount = 0;
bool g_wavIndexLoaded = false;
EXTMEM char g_wavScanDirStack[TOERN_WAV_SCAN_DIR_STACK][TOERN_WAV_INDEX_PATH];

uint16_t g_soloRandomPlaylist[SOLO_RANDOM_PLAYLIST_SIZE];
uint16_t g_soloRandomPlaylistCount = 0;
int16_t g_soloRandomPlaylistIndex = 0;
static char g_soloRandomLastRel[TOERN_WAV_INDEX_PATH] = {0};
static bool g_soloRandomListDirty = true;

EXTMEM char g_browseDir[maxFiles][SAMPLE_BROWSER_PATH_MAX];
// Combined browser list on last encoder: [../] (when not at root), dirs first, then files.
EXTMEM char g_folderPickName[BROWSE_MAX_TMP][SAMPLE_BROWSER_NAME_MAX];
EXTMEM char g_wavPickName[BROWSE_MAX_TMP][SAMPLE_BROWSER_NAME_MAX];
EXTMEM uint8_t g_wavPickType[BROWSE_MAX_TMP];
EXTMEM uint32_t g_wavPickSize[BROWSE_MAX_TMP];
uint16_t g_folderPickCount = 0;
uint16_t g_wavPickCount = 0;
int g_wavFileCount = 0;  // number of file entries inside the combined list
bool g_browseListDirty = true;
// Set when folder navigation resets pos[3] so showWave() does not start a new preview (feels like "load").
bool g_suppressNextWavPreviewAfterFolderNav = false;
// After folder enter/up, ignore encoder-2 sample load briefly (I2C / mechanical coupling ghosts).
unsigned long g_setWavIgnoreLoadUntilMs = 0;

unsigned int sampleBrowserHashName(const char* s) {
  unsigned int h = 5381;
  if (!s) return h;
  while (*s) h = ((h << 5) + h) + (unsigned char)(*s++);
  return h;
}

static bool hasWavExt(const char* name) {
  int len = strlen(name);
  if (len < 5) return false;
  const char* ext = name + len - 4;
  return (ext[0] == '.' || ext[0] == '.') && (tolower(ext[1]) == 'w') && (tolower(ext[2]) == 'a') && (tolower(ext[3]) == 'v');
}

static void copyBaseName64(const char* rawName, char* out, size_t outSz) {
  const char* base = rawName ? rawName : "";
  const char* slash = strrchr(base, '/');
  if (slash) base = slash + 1;
  strncpy(out, base, outSz - 1);
  out[outSz - 1] = 0;
}

static bool soloRandomIsJunkName(const char* base) {
  if (!base || !base[0] || base[0] == '.') return true;
  if (strcasecmp(base, "System Volume Information") == 0) return true;
  if (strcasecmp(base, "TRASH") == 0) return true;
  if (strcasecmp(base, "$RECYCLE.BIN") == 0) return true;
  if (strcasecmp(base, "FOUND.000") == 0) return true;
  return false;
}

static void soloRandomJoinRel(char* out, size_t outSz, const char* dir, const char* name) {
  if (dir && dir[0]) snprintf(out, outSz, "%s/%s", dir, name);
  else snprintf(out, outSz, "%s", name ? name : "");
}

static void soloRandomSetLastFromIndex() {
  g_soloRandomLastRel[0] = 0;
  if (g_soloRandomPlaylistCount == 0) return;
  if (g_soloRandomPlaylistIndex < 0) g_soloRandomPlaylistIndex = 0;
  if (g_soloRandomPlaylistIndex >= (int16_t)g_soloRandomPlaylistCount) {
    g_soloRandomPlaylistIndex = (int16_t)g_soloRandomPlaylistCount - 1;
  }
  uint16_t wi = g_soloRandomPlaylist[g_soloRandomPlaylistIndex];
  if (wi >= g_wavIndexCount) return;
  strncpy(g_soloRandomLastRel, g_wavIndex[wi], sizeof(g_soloRandomLastRel) - 1);
  g_soloRandomLastRel[sizeof(g_soloRandomLastRel) - 1] = 0;
}

// Playlist entries are SD-root paths. samplePathRel stays samples/-relative when possible;
// paths outside samples/ are stored with a leading '*' so buildSamplePath can open them.
bool soloRandomBuildPlayPath(const char* stored, char* out, size_t outSz) {
  if (!out || outSz == 0) return false;
  out[0] = 0;
  if (!stored || !stored[0]) return false;
  if (stored[0] == '*') {
    strncpy(out, stored + 1, outSz - 1);
  } else {
    strncpy(out, stored, outSz - 1);
  }
  out[outSz - 1] = 0;
  return out[0] != 0;
}

void soloRandomCommitPathToChannel(int ch, const char* fullSdPath) {
  if (ch < 1 || ch >= maxFiles || !fullSdPath || !fullSdPath[0]) return;
  if (strncmp(fullSdPath, "samples/", 8) == 0) {
    strncpy(SMP.samplePathRel[ch], fullSdPath + 8, 127);
  } else {
    snprintf(SMP.samplePathRel[ch], 128, "*%s", fullSdPath);
  }
  SMP.samplePathRel[ch][127] = 0;
}

bool soloRandomIsPlayableWav(const char* fullPath) {
  if (!fullPath || !fullPath[0]) return false;
  if (!SD.exists(fullPath)) return false;
  File f = SD.open(fullPath);
  if (!f) return false;
  if (f.isDirectory()) {
    f.close();
    return false;
  }
  uint32_t sz = f.size();
  f.close();
  return sz >= TOERN_WAV_MIN_BYTES;
}

static bool wavIndexPushPath(const char* path) {
  if (!path || !path[0]) return false;
  if (g_wavIndexCount >= TOERN_WAV_INDEX_MAX) return false;
  size_t n = strlen(path);
  if (n == 0 || n >= TOERN_WAV_INDEX_PATH) return false;
  strncpy(g_wavIndex[g_wavIndexCount], path, TOERN_WAV_INDEX_PATH - 1);
  g_wavIndex[g_wavIndexCount][TOERN_WAV_INDEX_PATH - 1] = 0;
  g_wavIndexCount++;
  return true;
}

FLASHMEM bool loadSampleManifest() {
  extern void sdIoBeginAudioSafe();
  extern void sdIoEndAudioSafe();
  extern void sdIoYield();

  g_wavIndexCount = 0;
  g_wavIndexLoaded = false;
  manifestLoaded = false;

  if (!SD.exists(TOERN_WAV_INDEX_FILE)) return false;

  sdIoBeginAudioSafe();
  File f = SD.open(TOERN_WAV_INDEX_FILE, FILE_READ);
  if (!f) {
    sdIoEndAudioSafe();
    return false;
  }

  char line[TOERN_WAV_INDEX_PATH];
  size_t n = 0;
  uint16_t lines = 0;
  while (f.available() && g_wavIndexCount < TOERN_WAV_INDEX_MAX) {
    int c = f.read();
    if (c < 0) break;
    if (c == '\r') continue;
    if (c == '\n') {
      line[n] = 0;
      if (n > 4) {
        const char* base = strrchr(line, '/');
        base = base ? base + 1 : line;
        if (hasWavExt(base)) wavIndexPushPath(line);
      }
      n = 0;
      if ((++lines & 31u) == 0u) sdIoYield();
      continue;
    }
    if (n + 1 < sizeof(line)) line[n++] = (char)c;
    else n = sizeof(line) - 1;
  }
  if (n > 4) {
    line[n] = 0;
    const char* base = strrchr(line, '/');
    base = base ? base + 1 : line;
    if (hasWavExt(base)) wavIndexPushPath(line);
  }
  f.close();
  sdIoEndAudioSafe();

  g_wavIndexLoaded = (g_wavIndexCount > 0);
  manifestLoaded = g_wavIndexLoaded;
  return g_wavIndexLoaded;
}

// ETC → RSET → SD: walk whole card once, write samples/toern_wavs.txt, keep RAM index.
FLASHMEM bool scanAndWriteManifest() {
  extern void stopAllSetWavPreviewAudio();
  extern void sdIoBeginAudioSafe();
  extern void sdIoEndAudioSafe();
  extern void sdIoYield();

  stopAllSetWavPreviewAudio();
  sdIoBeginAudioSafe();

  g_wavIndexCount = 0;
  g_wavIndexLoaded = false;
  manifestLoaded = false;

  int stackTop = 1;
  g_wavScanDirStack[0][0] = 0;  // empty = SD root

  while (stackTop > 0 && g_wavIndexCount < TOERN_WAV_INDEX_MAX) {
    stackTop--;
    char rel[TOERN_WAV_INDEX_PATH];
    strncpy(rel, g_wavScanDirStack[stackTop], sizeof(rel) - 1);
    rel[sizeof(rel) - 1] = 0;

    char openPath[160];
    if (rel[0]) snprintf(openPath, sizeof(openPath), "%s", rel);
    else snprintf(openPath, sizeof(openPath), "/");

    File dir = SD.open(openPath);
    if (!dir || !dir.isDirectory()) {
      if (dir) dir.close();
      sdIoYield();
      continue;
    }

    File fe;
    uint16_t seen = 0;
    while ((fe = dir.openNextFile())) {
      char base[SAMPLE_BROWSER_NAME_MAX];
      copyBaseName64(fe.name(), base, sizeof(base));
      if (soloRandomIsJunkName(base)) {
        fe.close();
        continue;
      }

      if (strlen(rel) + 1 + strlen(base) >= TOERN_WAV_INDEX_PATH) {
        fe.close();
        continue;
      }

      char child[TOERN_WAV_INDEX_PATH];
      soloRandomJoinRel(child, sizeof(child), rel, base);

      if (fe.isDirectory()) {
        fe.close();
        if (stackTop < TOERN_WAV_SCAN_DIR_STACK) {
          strncpy(g_wavScanDirStack[stackTop], child, TOERN_WAV_INDEX_PATH - 1);
          g_wavScanDirStack[stackTop][TOERN_WAV_INDEX_PATH - 1] = 0;
          stackTop++;
        }
      } else if (hasWavExt(base)) {
        uint32_t sz = fe.size();
        fe.close();
        if (sz >= TOERN_WAV_MIN_BYTES) wavIndexPushPath(child);
      } else {
        fe.close();
      }

      if ((++seen & 7u) == 0u) sdIoYield();
    }
    dir.close();
    sdIoYield();
  }

  if (!SD.exists("samples")) SD.mkdir("samples");
  if (SD.exists(TOERN_WAV_INDEX_FILE)) SD.remove(TOERN_WAV_INDEX_FILE);

  File out = SD.open(TOERN_WAV_INDEX_FILE, FILE_WRITE);
  if (out) {
    for (uint16_t i = 0; i < g_wavIndexCount; i++) {
      out.println(g_wavIndex[i]);
      if ((i & 15u) == 0u) sdIoYield();
    }
    out.close();
  }

  sdIoEndAudioSafe();

  g_wavIndexLoaded = (g_wavIndexCount > 0);
  manifestLoaded = g_wavIndexLoaded;
  g_soloRandomListDirty = true;
  return g_wavIndexLoaded;
}

void soloRandomDropCurrentEntry() {
  if (g_soloRandomPlaylistCount == 0) return;
  int idx = (int)g_soloRandomPlaylistIndex;
  if (idx < 0) idx = 0;
  if (idx >= (int)g_soloRandomPlaylistCount) idx = (int)g_soloRandomPlaylistCount - 1;
  for (int i = idx; i < (int)g_soloRandomPlaylistCount - 1; i++) {
    g_soloRandomPlaylist[i] = g_soloRandomPlaylist[i + 1];
  }
  g_soloRandomPlaylistCount--;
  if (g_soloRandomPlaylistCount == 0) {
    g_soloRandomPlaylistIndex = 0;
    g_soloRandomLastRel[0] = 0;
    return;
  }
  if (g_soloRandomPlaylistIndex >= (int16_t)g_soloRandomPlaylistCount) {
    g_soloRandomPlaylistIndex = (int16_t)g_soloRandomPlaylistCount - 1;
  }
  soloRandomSetLastFromIndex();
}

static bool soloRandomAppendOneFromIndex() {
  if (g_soloRandomPlaylistCount >= SOLO_RANDOM_PLAYLIST_SIZE) return false;
  if (g_wavIndexCount == 0) return false;

  for (int attempt = 0; attempt < 12; attempt++) {
    uint16_t pick = (uint16_t)random((long)g_wavIndexCount);
    bool dup = false;
    for (uint16_t i = 0; i < g_soloRandomPlaylistCount; i++) {
      if (g_soloRandomPlaylist[i] == pick) {
        dup = true;
        break;
      }
    }
    if (dup && g_soloRandomPlaylistCount < g_wavIndexCount) continue;
    g_soloRandomPlaylist[g_soloRandomPlaylistCount++] = pick;
    return true;
  }
  return false;
}

FLASHMEM bool soloRandomRenewPlaylist() {
  g_soloRandomPlaylistCount = 0;
  g_soloRandomPlaylistIndex = 0;
  g_soloRandomLastRel[0] = 0;
  g_soloRandomListDirty = false;

  if (!g_wavIndexLoaded || g_wavIndexCount == 0) {
    if (!loadSampleManifest()) return false;
  }
  if (g_wavIndexCount == 0) return false;

  uint16_t want = SOLO_RANDOM_PLAYLIST_SIZE;
  if (want > g_wavIndexCount) want = g_wavIndexCount;
  for (uint16_t n = 0; n < want; n++) {
    if (!soloRandomAppendOneFromIndex()) break;
  }
  if (g_soloRandomPlaylistCount == 0) return false;
  g_soloRandomPlaylistIndex = 0;
  soloRandomSetLastFromIndex();
  return true;
}

bool soloRandomPickPath(char* outRel, size_t outRelSize) {
  if (g_soloRandomListDirty || g_soloRandomPlaylistCount == 0) {
    soloRandomRenewPlaylist();
  }
  if (g_soloRandomPlaylistCount == 0 || outRelSize == 0) {
    if (outRelSize > 0) outRel[0] = 0;
    return false;
  }
  soloRandomSetLastFromIndex();
  strncpy(outRel, g_soloRandomLastRel, outRelSize - 1);
  outRel[outRelSize - 1] = 0;
  return outRel[0] != 0;
}

bool soloRandomStepPlaylist(int delta) {
  if (g_soloRandomPlaylistCount == 0) {
    if (!soloRandomRenewPlaylist()) return false;
  }

  if (delta > 0) {
    int next = (int)g_soloRandomPlaylistIndex + 1;
    if (next < (int)g_soloRandomPlaylistCount) {
      g_soloRandomPlaylistIndex = (int16_t)next;
    } else if (g_soloRandomPlaylistCount < SOLO_RANDOM_PLAYLIST_SIZE &&
               g_soloRandomPlaylistCount < g_wavIndexCount) {
      if (soloRandomAppendOneFromIndex()) {
        g_soloRandomPlaylistIndex = (int16_t)(g_soloRandomPlaylistCount - 1);
      } else {
        g_soloRandomPlaylistIndex = 0;
      }
    } else {
      g_soloRandomPlaylistIndex = 0;
    }
  } else if (delta < 0) {
    int n = (int)g_soloRandomPlaylistCount;
    int idx = ((int)g_soloRandomPlaylistIndex - 1) % n;
    if (idx < 0) idx += n;
    g_soloRandomPlaylistIndex = (int16_t)idx;
  }

  soloRandomSetLastFromIndex();
  return g_soloRandomPlaylistCount > 0;
}

const char* soloRandomGetLastPreviewPath() {
  return g_soloRandomLastRel[0] ? g_soloRandomLastRel : nullptr;
}

static void sortNameBlock(char names[][SAMPLE_BROWSER_NAME_MAX], int n) {
  for (int i = 0; i < n - 1; i++) {
    for (int j = i + 1; j < n; j++) {
      if (strcasecmp(names[i], names[j]) > 0) {
        char tmp[SAMPLE_BROWSER_NAME_MAX];
        memcpy(tmp, names[i], sizeof(tmp));
        memcpy(names[i], names[j], sizeof(tmp));
        memcpy(names[j], tmp, sizeof(tmp));
      }
    }
  }
}

static void sortNameBlockWithSizes(char names[][SAMPLE_BROWSER_NAME_MAX], uint32_t sizes[], int n) {
  for (int i = 0; i < n - 1; i++) {
    for (int j = i + 1; j < n; j++) {
      if (strcasecmp(names[i], names[j]) > 0) {
        char tmp[SAMPLE_BROWSER_NAME_MAX];
        memcpy(tmp, names[i], sizeof(tmp));
        memcpy(names[i], names[j], sizeof(tmp));
        memcpy(names[j], tmp, sizeof(tmp));
        uint32_t stmp = sizes[i]; sizes[i] = sizes[j]; sizes[j] = stmp;
      }
    }
  }
}

static void browseDirGoParent(int ch) {
  char* p = g_browseDir[ch];
  char* slash = strrchr(p, '/');
  if (slash) *slash = 0;
  else p[0] = 0;
}

void sampleBrowserInvalidate() {
  g_browseListDirty = true;
  g_soloRandomListDirty = true;
}

// Highest valid index on the last encoder browse row (1-based on hardware, count on UI).
int sampleBrowserBrowseIndexMax(int channel) {
  if (channel < 1 || channel >= maxFiles) return 0;
  if (g_browseListDirty) sampleBrowserRefreshList(channel);
  return max(1, (int)g_wavPickCount);
}

// RAM-only clamp. checkEncoders() already owns Encoder[3] reads.
void sampleBrowserClampBrowseIndex(int channel) {
  if (channel < 1 || channel >= maxFiles) return;
  int vmax = sampleBrowserBrowseIndexMax(channel);
  int idx = constrain((int)currentMode->pos[3], 1, vmax);
  currentMode->pos[3] = (unsigned int)idx;
}

// Navigate / mode-entry: clamp, then snap hardware only if it is out of range.
void sampleBrowserClampBrowseIndexAndHardware(int channel) {
  sampleBrowserClampBrowseIndex(channel);
  if (!encoderI2cWritesAllowed()) return;
  int vmax = sampleBrowserBrowseIndexMax(channel);
  int idx = (int)currentMode->pos[3];
  Encoder[3].updateStatus();
  int raw = (int)Encoder[3].readCounterInt();
  if (raw != idx) {
    Encoder[3].writeMin((int32_t)1);
    Encoder[3].writeMax((int32_t)vmax);
    Encoder[3].writeCounter((int32_t)idx);
  }
}

static bool sampleBrowserAppendFolderSegment(int channel, const char* name) {
  char* d = g_browseDir[channel];
  size_t len = strlen(d);
  size_t nl = strlen(name);
  if (len + 1 + nl >= (size_t)SAMPLE_BROWSER_PATH_MAX) return false;
  if (len) {
    char tmp[SAMPLE_BROWSER_PATH_MAX];
    snprintf(tmp, sizeof(tmp), "%s/%s", d, name);
    strncpy(d, tmp, SAMPLE_BROWSER_PATH_MAX - 1);
    d[SAMPLE_BROWSER_PATH_MAX - 1] = 0;
  } else {
    snprintf(d, SAMPLE_BROWSER_PATH_MAX, "%s", name);
  }
  return true;
}

static void sampleBrowserGetLeafFolderName(int channel, char* out, size_t outSize) {
  if (!out || outSize == 0) return;
  out[0] = 0;
  if (channel < 1 || channel >= maxFiles) return;
  const char* path = g_browseDir[channel];
  if (!path || !path[0]) return;
  const char* slash = strrchr(path, '/');
  const char* leaf = slash ? slash + 1 : path;
  strncpy(out, leaf, outSize - 1);
  out[outSize - 1] = 0;
}

uint8_t sampleBrowserEntryTypeAt(int idx) {
  if (idx < 0 || idx >= (int)g_wavPickCount) return SAMPLE_BROWSER_ENTRY_FILE;
  return g_wavPickType[idx];
}

// After ".." or entering a subfolder: rebuild lists, reset browse picker.
// If coming from a child folder, keep that folder selected in the parent list.
static void sampleBrowserFinishFolderStep(int channel, unsigned int prevWavPos, const char* preferredFolderName) {
  sampleBrowserRefreshList(channel);
  int vmax = max(1, (int)g_wavPickCount);
  int browseIdx = 0;
  if (preferredFolderName && preferredFolderName[0]) {
    for (int i = 0; i < (int)g_wavPickCount; i++) {
      if (sampleBrowserEntryTypeAt(i) == SAMPLE_BROWSER_ENTRY_DIR &&
          strcasecmp(g_wavPickName[i], preferredFolderName) == 0) {
        browseIdx = i;
        break;
      }
    }
  } else if (g_wavPickCount >= 2 && sampleBrowserEntryTypeAt(0) != SAMPLE_BROWSER_ENTRY_FILE) {
    browseIdx = 1;
  }
  if (browseIdx < 0) browseIdx = 0;
  if (browseIdx >= vmax) browseIdx = vmax - 1;
  currentMode->pos[1] = 0;
  Encoder[2].writeMin((int32_t)0);
  Encoder[2].writeMax((int32_t)0);
  Encoder[2].writeCounter((int32_t)0);
  currentMode->pos[3] = (unsigned int)(browseIdx + 1);
  Encoder[3].writeMin((int32_t)1);
  Encoder[3].writeMax((int32_t)vmax);
  Encoder[3].writeCounter((int32_t)(browseIdx + 1));
  if (prevWavPos != (unsigned int)(browseIdx + 1)) g_suppressNextWavPreviewAfterFolderNav = true;
  g_setWavIgnoreLoadUntilMs = millis() + 220;
}

FLASHMEM void sampleBrowserRefreshList(int channel) {
  if (channel < 1 || channel >= maxFiles) return;
  extern void stopSdPreviewForSdAccess();
  stopSdPreviewForSdAccess();
  int nd = 0, nw = 0;
  char fullPath[160];
  if (g_browseDir[channel][0]) {
    snprintf(fullPath, sizeof(fullPath), "samples/%s", g_browseDir[channel]);
  } else {
    snprintf(fullPath, sizeof(fullPath), "samples");
  }
  File dir = SD.open(fullPath);
  if (!dir || !dir.isDirectory()) {
    if (dir) dir.close();
    g_browseDir[channel][0] = 0;
    snprintf(fullPath, sizeof(fullPath), "samples");
    dir = SD.open(fullPath);
    if (!dir || !dir.isDirectory()) {
      if (dir) dir.close();
      g_wavPickCount = 0;
      g_wavFileCount = 0;
      g_folderPickCount = 0;
      g_browseListDirty = false;
      return;
    }
  }
  File fe;
  while ((fe = dir.openNextFile())) {
    char base[SAMPLE_BROWSER_NAME_MAX];
    copyBaseName64(fe.name(), base, sizeof(base));
    if (!base[0] || base[0] == '.') {
      fe.close();
      continue;
    }
    if (fe.isDirectory()) {
      if (nd < BROWSE_MAX_TMP) {
        strncpy(sbTmpDirs[nd], base, SAMPLE_BROWSER_NAME_MAX - 1);
        sbTmpDirs[nd][SAMPLE_BROWSER_NAME_MAX - 1] = 0;
        nd++;
      }
    } else if (hasWavExt(base)) {
      if (nw < BROWSE_MAX_TMP) {
        strncpy(sbTmpWavs[nw], base, SAMPLE_BROWSER_NAME_MAX - 1);
        sbTmpWavs[nw][SAMPLE_BROWSER_NAME_MAX - 1] = 0;
        sbTmpWavSizes[nw] = (uint32_t)fe.size();
        nw++;
      }
    }
    fe.close();
  }
  dir.close();
  sortNameBlock(sbTmpDirs, nd);
  sortNameBlockWithSizes(sbTmpWavs, sbTmpWavSizes, nw);

  /* ---- Legacy folder row retained for compatibility with old overlay code. ---- */
  uint16_t fn = 0;
  if (g_browseDir[channel][0]) {
    strncpy(g_folderPickName[fn], "..", SAMPLE_BROWSER_NAME_MAX - 1);
    g_folderPickName[fn][SAMPLE_BROWSER_NAME_MAX - 1] = 0;
    fn++;
  }
  for (int i = 0; i < nd && fn < BROWSE_MAX_TMP; i++) {
    strncpy(g_folderPickName[fn], sbTmpDirs[i], SAMPLE_BROWSER_NAME_MAX - 1);
    g_folderPickName[fn][SAMPLE_BROWSER_NAME_MAX - 1] = 0;
    fn++;
  }
  g_folderPickCount = fn;

  /* ---- Last encoder row: [../] (if needed), then dirs, then files ---- */
  uint16_t wn = 0;
  if (g_browseDir[channel][0] && wn < BROWSE_MAX_TMP) {
    strncpy(g_wavPickName[wn], "[../]", SAMPLE_BROWSER_NAME_MAX - 1);
    g_wavPickName[wn][SAMPLE_BROWSER_NAME_MAX - 1] = 0;
    g_wavPickType[wn] = SAMPLE_BROWSER_ENTRY_PARENT;
    g_wavPickSize[wn] = 0;
    wn++;
  }
  for (int i = 0; i < nd && wn < BROWSE_MAX_TMP; i++) {
    strncpy(g_wavPickName[wn], sbTmpDirs[i], SAMPLE_BROWSER_NAME_MAX - 1);
    g_wavPickName[wn][SAMPLE_BROWSER_NAME_MAX - 1] = 0;
    g_wavPickType[wn] = SAMPLE_BROWSER_ENTRY_DIR;
    g_wavPickSize[wn] = 0;
    wn++;
  }
  g_wavFileCount = nw;
  for (int i = 0; i < nw && wn < BROWSE_MAX_TMP; i++) {
    strncpy(g_wavPickName[wn], sbTmpWavs[i], SAMPLE_BROWSER_NAME_MAX - 1);
    g_wavPickName[wn][SAMPLE_BROWSER_NAME_MAX - 1] = 0;
    g_wavPickType[wn] = SAMPLE_BROWSER_ENTRY_FILE;
    g_wavPickSize[wn] = sbTmpWavSizes[i];
    wn++;
  }
  g_wavPickCount = wn;
  g_browseListDirty = false;
}

FLASHMEM void sampleBrowserSyncBrowseFromStoredPath(int ch) {
  if (ch < 1 || ch >= maxFiles) return;
  const char* sp = SMP.samplePathRel[ch];
  g_browseDir[ch][0] = 0;
  if (!sp || !sp[0] || sp[0] == '*') {
    // Empty or SD-root absolute (outside samples/) — browse from samples root.
    sampleBrowserRefreshList(ch);
    currentMode->pos[1] = 0;
    Encoder[2].writeCounter((int32_t)0);
    Encoder[2].writeMax((int32_t)0);
    currentMode->pos[3] = (g_wavPickCount > 0) ? 1 : 0;
    Encoder[3].writeCounter((int32_t)max(1, (int)currentMode->pos[3]));
    Encoder[3].writeMax((int32_t)max(1, (int)g_wavPickCount));
    return;
  }
  char tmp[128];
  strncpy(tmp, sp, sizeof(tmp) - 1);
  tmp[127] = 0;
  char* slash = strrchr(tmp, '/');
  const char* leafName = tmp;
  if (slash) {
    *slash = 0;
    strncpy(g_browseDir[ch], tmp, SAMPLE_BROWSER_PATH_MAX - 1);
    g_browseDir[ch][SAMPLE_BROWSER_PATH_MAX - 1] = 0;
    leafName = slash + 1;
  } else {
    g_browseDir[ch][0] = 0;
    leafName = tmp;
  }
  sampleBrowserRefreshList(ch);
  for (uint16_t i = 0; i < g_wavPickCount; i++) {
    if (g_wavPickType[i] == SAMPLE_BROWSER_ENTRY_FILE && strcasecmp(g_wavPickName[i], leafName) == 0) {
      currentMode->pos[3] = (unsigned int)(i + 1);
      Encoder[3].writeCounter((int32_t)(i + 1));
      Encoder[3].writeMax((int32_t)max(1, (int)g_wavPickCount));
      currentMode->pos[1] = 0;
      Encoder[2].writeCounter((int32_t)0);
      Encoder[2].writeMax((int32_t)0);
      return;
    }
  }
  currentMode->pos[3] = (g_wavPickCount > 0) ? 1 : 0;
  Encoder[3].writeCounter((int32_t)max(1, (int)currentMode->pos[3]));
  Encoder[3].writeMax((int32_t)max(1, (int)g_wavPickCount));
  currentMode->pos[1] = 0;
  Encoder[2].writeCounter((int32_t)0);
  Encoder[2].writeMax((int32_t)0);
}

bool sampleBrowserIsLoadableSelection(int channel) {
  if (channel < 1 || channel >= maxFiles) return false;
  if (g_browseListDirty) sampleBrowserRefreshList(channel);
  int idx = (int)currentMode->pos[3] - 1;
  if (idx < 0 || idx >= (int)g_wavPickCount) return false;
  return g_wavPickType[idx] == SAMPLE_BROWSER_ENTRY_FILE;
}

FLASHMEM void sampleBrowserNavigatePress(int channel) {
  if (channel < 1 || channel >= maxFiles) return;
  sampleBrowserClampBrowseIndexAndHardware(channel);
  if (g_wavPickCount == 0) return;

  const unsigned int prevWavPos = currentMode->pos[3];
  char preferredFolderName[SAMPLE_BROWSER_NAME_MAX];
  preferredFolderName[0] = 0;
  const int idx = constrain((int)currentMode->pos[3] - 1, 0, max(0, (int)g_wavPickCount - 1));
  const char* name = g_wavPickName[idx];
  uint8_t type = g_wavPickType[idx];

  if (type == SAMPLE_BROWSER_ENTRY_PARENT) {
    sampleBrowserGetLeafFolderName(channel, preferredFolderName, sizeof(preferredFolderName));
    browseDirGoParent(channel);
  } else if (type == SAMPLE_BROWSER_ENTRY_DIR) {
    if (!sampleBrowserAppendFolderSegment(channel, name)) return;
  } else {
    return;
  }
  sampleBrowserFinishFolderStep(channel, prevWavPos, preferredFolderName);
}

// SET_WAV: last encoder press — directory row ([../] or folder): navigate (up or into folder).
// File row: go up one level when not at samples root; at root, press does nothing.
FLASHMEM void sampleBrowserLastEncoderPress(int channel) {
  if (channel < 1 || channel >= maxFiles) return;
  sampleBrowserClampBrowseIndexAndHardware(channel);
  if (g_wavPickCount == 0) return;

  const int idx = constrain((int)currentMode->pos[3] - 1, 0, max(0, (int)g_wavPickCount - 1));
  const uint8_t type = g_wavPickType[idx];
  const bool onDirectory = (type == SAMPLE_BROWSER_ENTRY_PARENT || type == SAMPLE_BROWSER_ENTRY_DIR);

  if (onDirectory) {
    sampleBrowserNavigatePress(channel);
    return;
  }

  sampleBrowserGoUpPress(channel);
}

// SET_WAV: always go up one directory level (no-op at samples root).
FLASHMEM void sampleBrowserGoUpPress(int channel) {
  if (channel < 1 || channel >= maxFiles) return;
  if (!g_browseDir[channel][0]) return;

  const unsigned int prevWavPos = currentMode->pos[3];
  char preferredFolderName[SAMPLE_BROWSER_NAME_MAX];
  preferredFolderName[0] = 0;
  sampleBrowserGetLeafFolderName(channel, preferredFolderName, sizeof(preferredFolderName));
  browseDirGoParent(channel);
  sampleBrowserFinishFolderStep(channel, prevWavPos, preferredFolderName);
}

FLASHMEM void sampleBrowserClearAll() {
  for (int i = 0; i < maxFiles; i++) {
    g_browseDir[i][0] = '\0';
    SMP.samplePathRel[i][0] = '\0';
  }
  g_folderPickCount = 0;
  g_wavPickCount = 0;
  g_wavFileCount = 0;
  g_browseListDirty = true;
  g_soloRandomListDirty = true;
  manifestLoaded = false;
  manifestFolderCount = 0;
}

// Generate next numeric filename: rec_01.wav ... rec_999.wav (always in samples/recs)
FLASHMEM void generateNextNumericName(int folderIdx, char* outName, size_t outSize) {
  (void)folderIdx;
  char path[160];
  for (int n = 1; n < 1000; ++n) {
    snprintf(outName, outSize, "rec_%02d.wav", n);
    snprintf(path, sizeof(path), "samples/recs/%s", outName);
    if (!SD.exists(path)) return;
  }
  snprintf(outName, outSize, "rec_99.wav");
}

// Playback / recording path from stored relative path (samples/...)
// Leading '*' means SD-root absolute (used by mute-mode random outside samples/).
FLASHMEM void buildSamplePath(int folderIdx, int fileIdx, char* out, size_t outSize) {
  (void)folderIdx;
  (void)fileIdx;
  if (outSize > 0) out[0] = '\0';
  int ch = GLOB.currentChannel;
  if (ch < 1 || ch >= maxFiles) return;
  if (!SMP.samplePathRel[ch][0]) return;
  if (SMP.samplePathRel[ch][0] == '*') {
    snprintf(out, outSize, "%s", SMP.samplePathRel[ch] + 1);
  } else {
    snprintf(out, outSize, "samples/%s", SMP.samplePathRel[ch]);
  }
}

// Wrapper: load all saved SMP settings (parameters, filters, synths)
// for every channel.
FLASHMEM void loadSMPSettings() {
  // CRITICAL FIX: Ensure channels 4-8 are always in sample mode (EFX=0)
  for (int ch = 4; ch <= 8; ch++) {
    SMP.filter_settings[ch][EFX] = 0;
  }
  
  // Define the valid channels: 1,2,3,4,5,6,7,8,11,13,14
  const int validChannels[] = {1, 2, 3, 4, 5, 6, 7, 8, 11, 13, 14};
  const int numValidChannels = sizeof(validChannels) / sizeof(validChannels[0]);
  

  for (int i = 0; i < numValidChannels; i++) {
    int ch = validChannels[i];
    applySampleVoiceGain(ch);
    
    // Load Filters - apply all filter settings for this channel
    for (int f = 0; f < NUM_FILTERS; f++) {
      setFilters((FilterType)f, ch, true);
    }
    
    // Load Parameters - apply saved envelope settings to the live audio objects.
    setParams(DELAY, ch);
    setParams(ATTACK, ch);
    setParams(HOLD, ch);
    setParams(DECAY, ch);
    setParams(SUSTAIN, ch);
    setParams(RELEASE, ch);

    // Load Synths - apply synth settings
    if (ch == 11) {
      extern void applySynthInstrumentPreset(int channel, int instrumentIdx);
      extern void applySynthInstrumentFormDefault(int channel, int instrumentIdx);
      // Migrate stale generic startup state (INST=0 with clobbered D=32/S=32/R=16 or CUT=16/RES=0/FLT=0)
      // to the new DXBS (12) default preset.
      if (SMP.synth_settings[11][INSTRUMENT] > 12 ||
          (SMP.synth_settings[11][INSTRUMENT] == 0 &&
           SMP.param_settings[11][DECAY] == 32 &&
           SMP.param_settings[11][SUSTAIN] == 32)) {
        applySynthInstrumentPreset(11, 12);
      } else {
        // FORM is an internal preset identity rather than an exposed user control.
        // Refresh it for older projects, but preserve their saved filter, pitch,
        // and ADSR controls.
        applySynthInstrumentFormDefault(
            11, (int)SMP.synth_settings[11][INSTRUMENT]);
      }
      updateSynthVoice(11);
    } else if (ch == 13 || ch == 14) {
      extern void applyMonoSynthCrf(int ch);
      applyMonoSynthCrf(ch);
    }
  }

  // Apply any pending filter mixer targets immediately after loading so synth channels
  // do not require an extra trigger/play cycle before their routing is correct.
  forceAllMixerGainsToTarget();
  
  // Legacy drum path removed; no initialization needed.
  
  
  // Optionally update other settings such as channel volumes
  // or call updateFiltersAndParameters() if needed.
  //updateFiltersAndParameters();
}
