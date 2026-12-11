#include "toern_app_api.h"
#include "src/toern_audio_runtime.h"
// BACK: standalone SD transport. No sample lane or PSRAM sample slot is borrowed.
#if !defined(TOERN_APP_BACK) || TOERN_APP_BACK
#include "play_backing_track.h"
static AudioPlayBackingTrack backingTrackAudio;
Mode backingTrackMode = { "MP3-PLAY", {0, 0, 0, 0}, {0, 0, 0, 65535}, {0, 0, 0, 32768}, {0x404040, 0x404040, 0x007F20, 0x404040} };
static constexpr unsigned backingMaxEntries = 128;
static constexpr unsigned backingNameSize = 128;
DMAMEM static char backingTracks[backingMaxEntries][backingNameSize];
DMAMEM static char backingFolders[backingMaxEntries][backingNameSize];
static char backingFolder[256] = "/", backingBrowserPath[256] = "/";
static char backingPreferredTrack[128]={};
static bool backingRestoreScan=false,backingScanStartPlayback=true;
static unsigned backingTrackCount = 0, backingFolderCount = 0, backingTrackIndex = 0;
static unsigned backingFolderIndex = 0;
static bool backingBrowser = false, backingLoop = false, backingAutoNext = false;
static bool backingBrowserWasPlaying = false;
static bool backingRemaining = false, backingTouches[5] = {}, backingEntryHeld = true;
static bool backingScanTracks = false, backingScanning = false;
static File backingDirectory;
static const char *backingMessage = nullptr;
static unsigned backingBrowsePosition = 32768;

static FLASHMEM bool backingJoin(char *out, size_t size, const char *folder, const char *name) {
  const int n = snprintf(out, size, "%s%s%s", folder, strcmp(folder,"/") ? "/" : "", name);
  return n > 0 && unsigned(n) < size;
}

static FLASHMEM void backingStartScan(bool tracks) {
  toern_audio::StateGuard sdGuard;
  backingDirectory.close();
  backingScanTracks = tracks;
  backingScanStartPlayback=true;
  backingScanning = true;
  backingMessage = nullptr;
  if (tracks) {
    backingTrackAudio.stop();
    backingTrackCount = backingTrackIndex = 0;
  } else {
    backingFolderCount = backingFolderIndex = 0;
  }
  backingDirectory = SD.open(tracks ? backingFolder : backingBrowserPath);
  if (!backingDirectory || !backingDirectory.isDirectory()) {
    backingDirectory.close(); backingScanning = false; backingMessage = "SD?";
  }
}

static FLASHMEM void backingPlay(unsigned index) {
  if (!backingTrackCount) { backingMessage = "EMPTY"; return; }
  backingTrackIndex = index;
  strncpy(backingPreferredTrack,backingTracks[index],sizeof(backingPreferredTrack)-1);
  char path[384];
  if (!backingJoin(path,sizeof(path),backingFolder,backingTracks[index])) {
    backingMessage = "PATH!"; return;
  }
  if (!backingTrackAudio.open(path)) backingMessage = backingTrackAudio.error();
  else backingMessage = nullptr;
}

FLASHMEM void serviceBackingTrack() {
  backingTrackAudio.service();

  if (backingScanning) {
    toern_audio::StateGuard sdGuard;
    File entry = backingDirectory.openNextFile();
    if (!entry) {
      backingDirectory.close(); backingScanning = false;
      if (backingScanTracks) {
        if (backingTrackCount) {
          unsigned selected=0;
          if(!backingScanStartPlayback)for(unsigned i=0;i<backingTrackCount;++i)if(!strcmp(backingTracks[i],backingPreferredTrack)){selected=i;break;}
          backingTrackIndex=selected;
          if(backingScanStartPlayback)backingPlay(selected);
        }
        else backingMessage = "EMPTY";
      }
      return;
    }
    const char *name = entry.name();
    const char *base = strrchr(name,'/');
    if (base) name = base+1;
    const size_t n = strlen(name);
    const bool include = backingScanTracks ? (!entry.isDirectory() && n>4 && !strcasecmp(name+n-4,".wav")) : entry.isDirectory();
    if (include && name[0] != '.') {
      unsigned &count = backingScanTracks ? backingTrackCount : backingFolderCount;
      char (*list)[backingNameSize] = backingScanTracks ? backingTracks : backingFolders;
      if (count == backingMaxEntries || n >= backingNameSize) {
        backingMessage = count == backingMaxEntries ? "FULL!" : "NAME!";
        backingScanning = false; backingDirectory.close();
        // Never quietly play a partial playlist.
        count = 0;
      } else {
        unsigned at = count;
        while (at && strcasecmp(name,list[at-1]) < 0) {
          memcpy(list[at],list[at-1],backingNameSize); --at;
        }
        memcpy(list[at],name,n+1); ++count;
      }
    }
    entry.close();
    return;
  }
  if (!backingBrowser && backingTrackAudio.error()) backingMessage = backingTrackAudio.error();
  if (backingTrackAudio.ended() && !backingTrackAudio.paused()) {
    if (backingLoop) backingPlay(backingTrackIndex);
    else if (backingAutoNext && backingTrackIndex+1 < backingTrackCount) backingPlay(backingTrackIndex+1);
    else backingTrackAudio.pause(true);
  }
}

FLASHMEM void onBackingTrackEnter() {
  appPrepareStandaloneAudio();
  if (!appConnectStereoOutput(backingTrackAudio)) backingMessage="BUS!";
  backingBrowser=false;
  backingEntryHeld=true;
  backingBrowsePosition=appGetEncoder(3);
  for(int pad=0;pad<5;++pad)backingTouches[pad]=appReadTouch(pad);
  if(backingRestoreScan){backingRestoreScan=false;backingStartScan(true);backingScanStartPlayback=false;}
}

FLASHMEM void onBackingTrackExit() {
  backingTrackAudio.stop();
  appDisconnectStereoOutput(backingTrackAudio);
  backingDirectory.close();
  if (backingScanning && backingScanTracks) backingTrackCount = 0;
  backingScanning = false;
}

static FLASHMEM void backingUpFolder() {
  char *slash = strrchr(backingBrowserPath,'/');
  if (slash && slash != backingBrowserPath) *slash = 0;
  else strcpy(backingBrowserPath,"/");
  backingStartScan(false);
}

FLASHMEM void handleBackingTrackButtons(const uint8_t *states) {
  if (backingEntryHeld) {
    bool held = false;
    for (int i=0;i<4;i++) held |= appButtonHeld(i) || states[i] != 0;
    if (!held) backingEntryHeld = false;
    return;
  }
  for (int i=0;i<4;i++) {
    if (states[i] != 1 || appButtonWas(i,1)) continue;
    if (backingBrowser) {
      if (i==0) backingUpFolder();
      else if (i==2 && !backingScanning) {
        strcpy(backingFolder,backingBrowserPath);
        backingBrowser = false;
        backingStartScan(true);
      } else if (i==3 && !backingScanning && backingFolderCount) {
        char path[256];
        if (backingJoin(path,sizeof(path),backingBrowserPath,backingFolders[backingFolderIndex])) {
          strcpy(backingBrowserPath,path); backingStartScan(false);
        } else backingMessage = "PATH!";
      }
    } else if (i==1) backingRemaining = !backingRemaining;
    else if (!backingScanning && backingTrackCount) {
      if (i==0) backingPlay(backingTrackIndex ? backingTrackIndex-1 : 0);
      else if (i==3) backingPlay(min(backingTrackIndex+1,backingTrackCount-1));
      else if (i==2) {
        if (!backingTrackAudio.loaded() || backingTrackAudio.ended()) backingPlay(backingTrackIndex);
        else backingTrackAudio.pause(!backingTrackAudio.paused());
      }
    }
  }
}

FLASHMEM void checkBackingTrackTouches() {
  for (int i=0;i<5;i++) {
    const bool held = appReadTouch(i), tap = held && !backingTouches[i];
    backingTouches[i] = held;
    appSyncTouch(i,held);
    if (!tap) continue;
    appNoteActivity();
    if (i==0) {
      appExitToApps(); return;
    } else if (i==1) { /* Reserved: BACK is exclusive. */ }
    else if (i==2) {
      // Cancel an in-progress scan before opening/closing the folder picker.
      backingDirectory.close();
      if (backingScanning && backingScanTracks) backingTrackCount = 0;
      backingScanning = false;
      backingBrowser = !backingBrowser;
      if (backingBrowser) {
        backingBrowserWasPlaying = backingTrackAudio.loaded() && !backingTrackAudio.paused() && !backingTrackAudio.ended();
        backingTrackAudio.pause(true);
        strcpy(backingBrowserPath,backingFolder); backingStartScan(false);
      } else if (backingBrowserWasPlaying) backingTrackAudio.pause(false);
    } else if (i==3) backingAutoNext = !backingAutoNext;
    else if (i==4) backingLoop = !backingLoop;
  }
}

// SETWAV-style bounce: 50 ms/pixel, 300 ms initial hold, 500 ms at each end.
// Slots 0..2 scroll independently; 3 is the fixed, compact clock; 255 is static.
static FLASHMEM void backingText(const char *text, int left, int right, int y, CRGB color, uint8_t slot) {
  static struct Scroll {
    uint32_t key = 0, next = 0;
    int offset = 0, limit = 0, direction = 1;
    bool initialized = false;
  } scroll[3];
  const bool clock = slot == 3;
  int width = 0;
  uint32_t key = 2166136261u;
  for (const unsigned char *p=(const unsigned char *)text;*p;p++) {
    key = (key ^ *p) * 16777619u;
    width += *p>=32 && *p<=126 ? appGlyphWidth(*p) : 3;
    if (p[1] && !(clock && (*p==':' || p[1]==':'))) ++width;
  }
  int offset = 0;
  if (slot < 3) {
    auto &state = scroll[slot];
    const int limit = max(0,width-(right-left+1));
    const uint32_t now = millis();
    if (!state.initialized || key != state.key || limit != state.limit) {
      state.initialized = true; state.key = key; state.limit = limit;
      state.offset = 0; state.direction = 1; state.next = now+300;
    }
    if (limit && int32_t(now-state.next)>=0) {
      state.offset += state.direction;
      if (state.offset >= limit) {
        state.offset = limit; state.direction = -1; state.next = now+500;
      } else if (state.offset <= 0) {
        state.offset = 0; state.direction = 1; state.next = now+500;
      } else state.next = now+50;
    }
    offset = state.offset;
  }
  int x = clock ? right-width+1 : left-offset;
  for (const unsigned char *p=(const unsigned char *)text;*p;p++) {
    const unsigned char c = *p;
    const int w = c>=32 && c<=126 ? appGlyphWidth(c) : 3;
    if (c>=32 && c<=126) for (int col=0;col<w;col++) {
      if (x+col<left || x+col>right) continue;
      for (int row=0;row<5;row++) if (appGlyphColumn(c,col) & (1<<row)) appSetPixel(x+col,y+4-row,color);
    }
    x += w;
    if (p[1] && !(clock && (c==':' || p[1]==':'))) ++x;
  }
}

static FLASHMEM void backingIcon(int encoder, const uint8_t *rows, CRGB color, int width) {
  int x,x2,x3; appIndicatorPositions(encoder,x,x2,x3);
  x -= (width-5)/2;
  for(int row=0;row<5;row++) for(int col=0;col<width;col++)
    if(rows[row] & (1<<(width-1-col))) appSetPixel(x+col,5-row,color);
}

FLASHMEM void showBackingTrackMode() {
  const int browse = int(appGetEncoder(3))-int(backingBrowsePosition);
  backingBrowsePosition = appGetEncoder(3);
  if (backingBrowser && browse && backingFolderCount) {
    backingFolderIndex = constrain(int(backingFolderIndex)+browse,0,int(backingFolderCount)-1);
  }
  static elapsedMillis frame;
  if (frame<33) return;
  frame=0;
  appClearLeds();
  static const uint8_t prev[5]={17,51,119,51,17}, next[5]={68,102,119,102,68};
  static const uint8_t play[5]={8,12,14,12,8}, pause[5]={27,27,27,27,27};
  static const uint8_t up[5]={4,14,21,4,4};
  static const uint8_t folder[5]={24,31,17,17,31}, check[5]={0,1,2,20,8};
  if (backingBrowser) {
    backingText(backingBrowserPath,1,appMatrixWidth(),12,UI_YELLOW,1);
    const bool status = backingScanning || backingMessage;
    backingText(backingScanning ? "SCAN" : backingMessage ? backingMessage : backingFolderCount ? backingFolders[backingFolderIndex] : "",1,16,6,status ? (backingMessage ? UI_RED : UI_WHITE) : UI_YELLOW,2);
    if (appMatrixWidth()>16) backingText("USE",19,appMatrixWidth(),6,UI_GREEN,255);
    backingIcon(1,up,UI_WHITE,5); backingIcon(3,check,UI_GREEN,5); backingIcon(4,folder,UI_YELLOW,5);
  } else {
    const char *title = backingScanning ? "SCAN" : backingMessage ? backingMessage : backingTrackCount ? backingTracks[backingTrackIndex] : "T3:SD";
    backingText(title,1,16,12,backingMessage ? UI_RED : UI_GREEN,0);
    if (appMatrixWidth()>16) {
      const uint32_t ms = backingRemaining ? backingTrackAudio.lengthMillis()-backingTrackAudio.positionMillis() : backingTrackAudio.positionMillis();
      const unsigned seconds = (ms + (backingRemaining ? 999 : 0))/1000;
      // Remove only the colon's side bearings: MM:SS fits 15 columns, fixed.
      // For tracks beyond 99 minutes, switch to H:MM and show the H unit below.
      const bool hours = seconds >= 6000;
      char time[20]; snprintf(time,sizeof(time),"%u:%02u",hours ? seconds/3600 : seconds/60,hours ? (seconds/60)%60 : seconds%60);
      backingText(time,17,appMatrixWidth(),12,UI_WHITE,3);
      if (backingRemaining) backingText("-",17,19,6,UI_WHITE,255);
      if (hours) backingText("H",21,23,6,UI_WHITE,255);
    }
    // Distinct loop arrow and next arrow indicators in the middle band.
    if (backingLoop) { appSetPixel(2,9,UI_GREEN); appSetPixel(3,9,UI_GREEN); appSetPixel(4,9,UI_GREEN); appSetPixel(2,8,UI_GREEN); appSetPixel(4,8,UI_GREEN); appSetPixel(3,7,UI_GREEN); appSetPixel(4,7,UI_GREEN); }
    if (backingAutoNext) { appSetPixel(appMatrixWidth()-3,9,UI_WHITE); appSetPixel(appMatrixWidth()-2,8,UI_WHITE); appSetPixel(appMatrixWidth()-3,7,UI_WHITE); appSetPixel(appMatrixWidth()-1,9,UI_WHITE); appSetPixel(appMatrixWidth()-1,8,UI_WHITE); appSetPixel(appMatrixWidth()-1,7,UI_WHITE); }
    backingIcon(1,prev,UI_WHITE,7);
    backingIcon(3,backingTrackAudio.loaded() && !backingTrackAudio.paused() ? pause : play,UI_GREEN,5);
    backingIcon(4,next,UI_WHITE,7);
  }
  appShowLeds();
}

// --- Register BACK as a ToernApp ---
#ifdef TOERN_REGISTER_APP
ToernApp backingApp = {
  "BACK",
  "MP3-PLAY",
  UI_GREEN,
  &backingTrackMode,
  APP_FLAG_EXCLUSIVE_LOOP | APP_FLAG_OWN_TOUCH_PADS | APP_FLAG_MUTE_MAIN_BUS
      | APP_FLAG_SHOW_IN_APPS_MENU,
  nullptr,
  nullptr,
  onBackingTrackEnter,
  onBackingTrackExit,
  serviceBackingTrack,
  showBackingTrackMode,
  handleBackingTrackButtons,
  nullptr,
  checkBackingTrackTouches,
  nullptr,
  nullptr
};

static void saveBackingPreferences(uint8_t *b){
  strncpy((char*)b,backingFolder,255);
  const char *name=backingTrackCount?backingTracks[backingTrackIndex]:backingPreferredTrack;
  strncpy((char*)b+256,name,127);b[383]=0;
  b[384]=(backingLoop?1:0)|(backingAutoNext?2:0)|(backingRemaining?4:0);
}
static void loadBackingPreferences(const uint8_t *b){
  const bool valid=b&&b[0]=='/'&&memchr(b,0,256)&&memchr(b+256,0,128)&&b[384]<=7;
  memset(backingFolder,0,sizeof(backingFolder));strcpy(backingFolder,"/");
  memset(backingPreferredTrack,0,sizeof(backingPreferredTrack));
  if(valid){strcpy(backingFolder,(const char*)b);strcpy(backingPreferredTrack,(const char*)b+256);}
  strcpy(backingBrowserPath,backingFolder);backingTrackCount=backingTrackIndex=0;
  backingLoop=valid&&(b[384]&1);backingAutoNext=valid&&(b[384]&2);backingRemaining=valid&&(b[384]&4);
  backingRestoreScan=valid;
}
static bool backingPreferencesBusy(){return backingScanning||(backingTrackAudio.loaded()&&!backingTrackAudio.paused()&&!backingTrackAudio.ended());}
TOERN_APP_PREFERENCES(backingApp,1,385,saveBackingPreferences,loadBackingPreferences,nullptr,backingPreferencesBusy);

TOERN_REGISTER_APP(backingApp);
#endif
#endif // TOERN_APP_BACK
