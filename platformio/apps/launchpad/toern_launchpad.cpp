// Novation Launchpad Mini MK3 mixer over Teensy 4.1 USB host.
#include "toern_apps_config.h"
#include "toern_launchpad.h"
#include "src/toern_subpattern_visual.h"

#ifndef TOERN_LAUNCHPAD_HOST
#define TOERN_LAUNCHPAD_HOST 1
#endif

#if TOERN_LAUNCHPAD_HOST

#include <Arduino.h>
#include <USBHost_t36.h>
#include <new>
#include <string.h>

static constexpr uint16_t NOVATION_VID = 0x1235;
static constexpr uint16_t LP_MINI_MK3_PID = 0x0113;
// One USB MIDIStreaming interface, two embedded jack pairs (virtual cables).
// Cable 0 = DAW; cable 1 = MIDI / programmer pads and LEDs.
static constexpr uint8_t LP_MIDI_CABLE = 1;
// Rows 2–6: quiet→full. Mute is row 1 — do not put 0 here (that muted audio).
static constexpr uint8_t LP_VOL_LEVELS[5] = {4, 8, 11, 14, 16};
// Wait until the instrument is fully up before touching EHCI.
static constexpr uint32_t LP_HOST_DELAY_MS = 8000;
static constexpr uint32_t LP_TASK_IDLE_MS = 5;
// Mute-row hit flash is long/punchy; volume meter no longer full-bar flashes.
static constexpr uint32_t LP_MUTE_FLASH_MS = 220;

static constexpr uint8_t LP_COL_OFF = 0;
static constexpr uint8_t LP_COL_DIM = 1;
static constexpr uint8_t LP_COL_WHITE = 3;
static constexpr uint8_t LP_COL_RED = 5;
static constexpr uint8_t LP_COL_RED_DIM = 7;
static constexpr uint8_t LP_COL_ORANGE = 9;
static constexpr uint8_t LP_COL_AMBER = 11;
static constexpr uint8_t LP_COL_YELLOW = 13;
static constexpr uint8_t LP_COL_YELLOW_DIM = 15;
static constexpr uint8_t LP_COL_LIME = 17;
static constexpr uint8_t LP_COL_GREEN = 21;
static constexpr uint8_t LP_COL_GREEN_DIM = 23;
static constexpr uint8_t LP_COL_CYAN = 37;
static constexpr uint8_t LP_COL_BLUE = 45;
static constexpr uint8_t LP_COL_PURPLE = 49;
static constexpr uint8_t LP_COL_MAGENTA = 53;
static constexpr uint32_t LP_KEYS_BLINK_MS = 250;

// Volume meter rows 2–6: green → yellow → orange → red (tip brighter).
static uint8_t lpVolumePadColor(uint8_t row, bool bright) {
  static const uint8_t kBright[5] = {
    LP_COL_GREEN, LP_COL_GREEN, LP_COL_YELLOW, LP_COL_ORANGE, LP_COL_RED
  };
  static const uint8_t kDim[5] = {
    LP_COL_GREEN_DIM, LP_COL_GREEN_DIM, LP_COL_YELLOW_DIM, LP_COL_AMBER, LP_COL_RED_DIM
  };
  if (row < 2 || row > 6) return LP_COL_OFF;
  return bright ? kBright[row - 2] : kDim[row - 2];
}
// Programmer-mode CC buttons (Mini MK3): top row 91–98, right column 89…19.
static constexpr uint8_t LP_CC_STOP_SOLO_MUTE = 19;  // bottom scene / Stop Solo Mute
static constexpr uint8_t LP_CC_UP = 91;
static constexpr uint8_t LP_CC_DOWN = 92;
static constexpr uint8_t LP_CC_LEFT = 93;
static constexpr uint8_t LP_CC_RIGHT = 94;
static constexpr uint8_t LP_CC_SESSION = 95;         // toggle mixer ↔ pattern selector
static constexpr uint8_t LP_CC_DRUMS = 96;           // note grid + toggle DRAW ↔ SINGLE
static constexpr uint8_t LP_CC_KEYS = 97;            // toggle playhead-follow (FLOW-like)
static constexpr uint8_t LP_CC_USER = 98;            // top-row User
// Right-column scene CCs 19…89 (row*10+9) → voices 1…8 in Session grid.
// Distinct per-letter colours (A–H) for SESSION pattern/subpattern view.
// Pages 1..x with notes in the same letter share that letter's colour.
static constexpr uint8_t LP_KEYS_SLOT_COL[8] = {
  LP_COL_GREEN, LP_COL_YELLOW, LP_COL_ORANGE, LP_COL_RED,
  LP_COL_MAGENTA, LP_COL_PURPLE, LP_COL_CYAN, LP_COL_LIME
};

// The hub contributes the Device_t pool, including for direct attachment.
// Keep these zero-initialized stores in RAM1 (.bss), just like normal static
// USBHost_t36 objects. The drivers contribute embedded Pipe_t / Transfer_t
// descriptors to EHCI; this library does not maintain the RAM2 data cache for
// them. Cached, non-zeroed DMAMEM in RAM2 can therefore stall enumeration.
alignas(USBHost) static uint8_t lpUsbStore[sizeof(USBHost)];
alignas(USBHub) static uint8_t lpHubStore[sizeof(USBHub)];
alignas(MIDIDevice_BigBuffer) static uint8_t lpMidiStoreA[sizeof(MIDIDevice_BigBuffer)];

static USBHost *lpUsb = nullptr;
static USBHub *lpHub = nullptr;
static MIDIDevice_BigBuffer *lpMidiA = nullptr;
static MIDIDeviceBase *lpMidi = nullptr;
static uint8_t lpInitStep = 0;  // 0=construct, 1=begin, 2=enum wait, 3=ready
static uint16_t lpEnumTicks = 0;  // must be >8-bit — enum wait runs to 1000
static uint8_t lpConnectStep = 0;
static elapsedMillis lpTaskTimer;
static elapsedMillis lpConnectTimer;

static bool lpArmed = false;
static bool lpReady = false;
static bool lpWasConnected = false;
static bool lpSoloActive = false;
static bool lpSoloSaved[16];
static uint8_t lpSoloChannel = 0;
static bool lpSessionOn = false;  // DRUMS note-grid view (paint + blue border)
static bool lpKeysOn = false;     // SESSION pattern selector: page (x) / letter (y)
static bool lpCopyHeld=false,lpCopyUsed=false;
static toern_subpattern_visual::CopyFlash lpCopyFeedback;
static bool lpFollowPlayhead = false;  // KEYS: FLOW-like page/bank follow on LP
// Grid viewport within the current edit page (page-wise arrow navigation).
static unsigned lpViewXOff = 0;  // 0-based step offset within page (multiple of 8)
static unsigned lpViewY0 = 2;    // matrix Y start (DRAW: 2; SINGLE: 1 or 9)
static unsigned lpKeysPageBase = 1;  // leftmost edit-page column in KEYS view
static bool lpPaintDirty = true;
static elapsedMillis lpPaintTimer;
static elapsedMillis lpDiagTimer;
static uint8_t lpLastVoice = 255;
static uint8_t lpLastVol[9];
static bool lpLastMute[9];
static uint32_t lpLastColor[9];
static bool lpLastSolo = false;
static bool lpFlashOn[9];
static elapsedMillis lpFlashAge[9];
// Grid view caches for change detection.
static uint8_t lpLastGridCh[8][8];
static uint8_t lpLastGridCursorCol = 255;
static uint8_t lpLastGridCursorRow = 255;
static uint8_t lpLastGridPlayCol = 255;
static bool lpLastSessionOn = false;
static bool lpLastSingle = false;
static unsigned lpLastViewXOff = 0;
static unsigned lpLastViewY0 = 0;
static unsigned lpLastEditPage = 0;

static bool lpNoteToCell(uint8_t note, uint8_t &row, uint8_t &col) {
  if (note < 11 || note > 88) return false;
  row = note / 10;
  col = note % 10;
  return row >= 1 && row <= 8 && col >= 1 && col <= 8;
}

static uint8_t lpCellToNote(uint8_t row, uint8_t col) {
  return (uint8_t)(row * 10 + col);
}

static int lpVolumeForRow(uint8_t row) {
  if (row < 2 || row > 6) return -1;
  return LP_VOL_LEVELS[row - 2];
}

static uint8_t lpVolumeRowFor(int vol) {
  if (vol <= 0) return 0;
  if (vol > 16) vol = 16;
  uint8_t best = 2;
  int bestDist = 999;
  for (uint8_t i = 0; i < 5; i++) {
    int d = abs((int)LP_VOL_LEVELS[i] - vol);
    if (d < bestDist) {
      bestDist = d;
      best = (uint8_t)(i + 2);
    }
  }
  return best;
}

static bool lpMidiLooksLikeLaunchpad(MIDIDeviceBase *m) {
  return m && (*m) && m->idVendor() == NOVATION_VID
      && m->idProduct() == LP_MINI_MK3_PID;
}

static MIDIDeviceBase *lpPickPort() {
  if (lpMidiLooksLikeLaunchpad(lpMidiA)) return lpMidiA;
  return nullptr;
}

static uint8_t lpModelFor(MIDIDeviceBase *m) {
  if (!m) return 0x0d;
  uint16_t pid = m->idProduct();
  if (pid == 0x0103) return 0x0c;  // Launchpad X
  if (pid == 0x0123) return 0x0e;  // Pro MK3
  return 0x0d;                    // Mini MK3 (0x0113) and default
}

static void lpSendSysEx(MIDIDeviceBase *m, const uint8_t *data, uint32_t len) {
  if (!m) return;
  m->sendSysEx(len, data, true, LP_MIDI_CABLE);
}

// Mini MK3 programmers reference:
//  - Standalone/DAW: F0 00 20 29 02 0D 10 <0|1> F7
//  - Prog/Live mode:  F0 00 20 29 02 0D 0E <0|1> F7
//  - Layout:          F0 00 20 29 02 0D 00 <layout> F7  (7F = Programmer)
//  - LED SysEx:       F0 00 20 29 02 0D 03 <type> <led> <palette> F7
static void lpSendStandalone(MIDIDeviceBase *m) {
  if (!m) return;
  const uint8_t model = lpModelFor(m);
  const uint8_t msg[] = {0xf0, 0x00, 0x20, 0x29, 0x02, model, 0x10, 0x00, 0xf7};
  lpSendSysEx(m, msg, sizeof(msg));
}

static void lpSendProgrammer(MIDIDeviceBase *m) {
  if (!m) return;
  const uint8_t model = lpModelFor(m);
  const uint8_t msg[] = {0xf0, 0x00, 0x20, 0x29, 0x02, model, 0x0e, 0x01, 0xf7};
  lpSendSysEx(m, msg, sizeof(msg));
}

static void lpSendProgLayout(MIDIDeviceBase *m) {
  if (!m) return;
  const uint8_t model = lpModelFor(m);
  const uint8_t msg[] = {0xf0, 0x00, 0x20, 0x29, 0x02, model, 0x00, 0x7f, 0xf7};
  lpSendSysEx(m, msg, sizeof(msg));
}

static void lpLight(uint8_t note, uint8_t color) {
  if (!lpMidi) return;
  // Programmer path: LED lighting SysEx command 0x03.
  const uint8_t model = lpModelFor(lpMidi);
  const uint8_t sysexLed[] = {
    0xf0, 0x00, 0x20, 0x29, 0x02, model, 0x03, 0x00, note, color, 0xf7
  };
  lpSendSysEx(lpMidi, sysexLed, sizeof(sysexLed));
}

static void lpLightSubpattern(uint8_t note,uint8_t slot,bool notes,bool current,bool cued,uint32_t now,unsigned page=0) {
  if(!lpMidi)return;
  const uint32_t rgb=lpCopyFeedback.matches(slot,page,now)?(lpCopyFeedback.yellow(slot,page,now)?0x7f7f00:0x010100):toern_subpattern_visual::cellRgb7(slot,notes,current,cued,now);
  const uint8_t msg[]={0xf0,0x00,0x20,0x29,0x02,lpModelFor(lpMidi),0x03,0x03,note,
    (uint8_t)((rgb>>16)&127),(uint8_t)((rgb>>8)&127),(uint8_t)(rgb&127),0xf7};
  lpSendSysEx(lpMidi,msg,sizeof(msg));
}

static void lpLightVoice(uint8_t note, uint32_t rgb, uint8_t brightness) {
  if (!lpMidi) return;
  // LED command 0x03, lighting type 3 = RGB (each component is 0..127).
  const uint8_t msg[] = {
    0xf0, 0x00, 0x20, 0x29, 0x02, lpModelFor(lpMidi), 0x03, 0x03, note,
    (uint8_t)(((rgb >> 16) & 255) * brightness / 255),
    (uint8_t)(((rgb >> 8) & 255) * brightness / 255),
    (uint8_t)((rgb & 255) * brightness / 255), 0xf7
  };
  lpSendSysEx(lpMidi, msg, sizeof(msg));
}

static void lpSelectVoice(uint8_t ch) {
  appControllerSelectVoice(ch);
  lpPaintDirty = true;
}

static void lpToggleMute(uint8_t ch) {
  if (appControllerGetChildLock() || lpSoloActive) return;
  if (ch < 1 || ch > 8) return;
  // Fader bottom-stop owns mute; pad presses must not fight it.
  // Backend keeps fader priority outside PMOD; PMOD mutes are page-local.
  appControllerSetMuted(ch, !appControllerGetMuted(ch));
  lpPaintDirty = true;
}

static void lpSetVolume(uint8_t ch, int vol) {
  if (ch < 1 || ch > 8) return;
  if (appControllerSliderOwnsChannel(ch)) return;
  appControllerSetChannelVolume(ch, vol);
  if (appControllerGetMuted(ch)) appControllerSetMuted(ch, false);
  lpPaintDirty = true;
}

static void lpSoloToggle(uint8_t ch) {
  if (appControllerGetChildLock()) return;
  if (ch < 1 || ch > 8) return;
  if (lpSoloActive && lpSoloChannel == ch) {
    // Restore mute only — never rewrite volumes that solo temporarily muted.
    for (unsigned i = 1; i < 16; i++) appControllerApplySoloMute(i, lpSoloSaved[i]);
    lpSoloActive = false;
    lpSoloChannel = 0;
  } else {
    if (!lpSoloActive) {
      memset(lpSoloSaved, 0, sizeof(lpSoloSaved));
      for (unsigned i = 1; i < 16; i++) lpSoloSaved[i] = appControllerGetMuted(i);
    } else {
      // Retargeting solo: restore previous snapshot before applying a new one.
      for (unsigned i = 1; i < 16; i++) appControllerApplySoloMute(i, lpSoloSaved[i]);
      memset(lpSoloSaved, 0, sizeof(lpSoloSaved));
      for (unsigned i = 1; i < 16; i++) lpSoloSaved[i] = appControllerGetMuted(i);
    }
    for (unsigned i = 1; i < 16; i++) {
      appControllerApplySoloMute(i, i != ch);
    }
    lpSoloActive = true;
    lpSoloChannel = ch;
    lpSelectVoice(ch);
  }
  lpPaintDirty = true;
}

static void lpClampViewport() {
  const unsigned pageSteps = appControllerPageStepCount();
  if (pageSteps < 1) {
    lpViewXOff = 0;
  } else {
    const unsigned maxOff = (pageSteps > 8) ? ((pageSteps - 1) / 8) * 8 : 0;
    if (lpViewXOff > maxOff) lpViewXOff = maxOff;
    lpViewXOff = (lpViewXOff / 8) * 8;
  }
  if (appControllerIsSingleMode()) {
    if (lpViewY0 < 1) lpViewY0 = 1;
    if (lpViewY0 > 8) lpViewY0 = 9;  // upper pitch bank
    if (lpViewY0 + 7 > 15) lpViewY0 = 8;
  } else {
    lpViewY0 = 2;  // voices 1–8 on matrix y 2–9
  }
}

static void lpClearPads() {
  if (!lpMidi) return;
  for (uint8_t row = 1; row <= 8; row++) {
    for (uint8_t col = 1; col <= 8; col++) {
      lpLight(lpCellToNote(row, col), LP_COL_OFF);
    }
  }
  memset(lpLastGridCh, 0, sizeof(lpLastGridCh));
}

static void lpFocusViewportOrigin() {
  const unsigned pageSteps = appControllerPageStepCount();
  const unsigned page = appControllerEditPage();
  const unsigned pageStart = (page > 0 ? page - 1 : 0) * pageSteps + 1;
  const unsigned step = pageStart + lpViewXOff;
  const unsigned row = lpViewY0;
  appControllerFocusGridCell(step, row);
}

// Fresh grid window at page start — avoid reopening the previous 8-step/pitch bank.
static void lpResetGridViewport() {
  lpViewXOff = 0;
  lpViewY0 = appControllerIsSingleMode() ? 1u : 2u;
  lpClampViewport();
  lpFocusViewportOrigin();
}

static void lpInitViewportFromCursor() {
  const unsigned pageSteps = appControllerPageStepCount();
  const unsigned page = appControllerEditPage();
  const unsigned pageStart = (page > 0 ? page - 1 : 0) * pageSteps + 1;
  const unsigned cursor = appControllerCursorStep();
  unsigned local = 0;
  if (cursor >= pageStart) local = cursor - pageStart;
  if (pageSteps > 0 && local >= pageSteps) local = pageSteps - 1;
  lpViewXOff = (pageSteps <= 8) ? 0u : (local / 8u) * 8u;
  if (appControllerIsSingleMode()) {
    unsigned cy = appControllerCursorRow();
    lpViewY0 = (cy <= 8) ? 1u : 9u;
  } else {
    lpViewY0 = 2;
  }
  lpClampViewport();
}

// Map Launchpad pad → absolute note step + matrix row for the grid view.
static bool lpGridMap(uint8_t lpRow, uint8_t lpCol, unsigned &step, unsigned &matrixY) {
  const unsigned pageSteps = appControllerPageStepCount();
  if (pageSteps < 1 || lpCol < 1 || lpCol > 8 || lpRow < 1 || lpRow > 8) return false;
  lpClampViewport();
  const unsigned page = appControllerEditPage();
  const unsigned pageStart = (page > 0 ? page - 1 : 0) * pageSteps + 1;
  step = pageStart + lpViewXOff + (unsigned)(lpCol - 1);
  if (step < pageStart || step >= pageStart + pageSteps) return false;
  matrixY = lpViewY0 + (unsigned)(lpRow - 1);
  if (appControllerIsSingleMode()) {
    if (matrixY < 1 || matrixY > 15) return false;
  } else {
    if (matrixY < 2 || matrixY > 9) return false;
  }
  return true;
}

// Horizontal < >: page/bank steps (±1). Stop at first/last — no round-robin.
static void lpNudgeGridPageX(int dx) {
  if (dx == 0) return;
  const unsigned pageSteps = appControllerPageStepCount();
  const unsigned pageCount = appControllerPageCount();
  if (pageSteps < 1 || pageCount < 1) return;

  int page = (int)appControllerEditPage();
  int banks = (int)((pageSteps + 7) / 8);
  if (banks < 1) banks = 1;
  int bank = (int)(lpViewXOff / 8) + dx;
  if (bank < 0) {
    if (page <= 1) return;
    page--;
    bank = banks - 1;
  } else if (bank >= banks) {
    if (page >= (int)pageCount) return;
    page++;
    bank = 0;
  }
  lpViewXOff = (unsigned)bank * 8u;
  if ((unsigned)page != appControllerEditPage()) appControllerSetEditPage((unsigned)page);
  lpClampViewport();
  lpFocusViewportOrigin();
}

// Right-column scene button CC → voice 1..8 (row 1 = CC19 = voice 1).
static bool lpSceneCcToVoice(uint8_t cc, uint8_t &voice) {
  if (cc < 19 || cc > 89 || (cc % 10) != 9) return false;
  voice = (uint8_t)(cc / 10);
  return voice >= 1 && voice <= 8;
}

static void lpKeysEnsurePageBase() {
  unsigned cur = appControllerEditPage();
  if (lpFollowPlayhead && appControllerIsPlaying()) {
    const unsigned playPage = appControllerPlayheadPage();
    if (playPage >= 1) cur = playPage;
  }
  unsigned pages = appControllerKeysPageCount();
  if (pages < 1) pages = 1;
  if (cur < 1) cur = 1;
  if (cur > pages) cur = pages;
  if (lpKeysPageBase < 1) lpKeysPageBase = 1;
  if (lpKeysPageBase > pages) lpKeysPageBase = pages;
  if (cur < lpKeysPageBase) lpKeysPageBase = cur;
  if (cur >= lpKeysPageBase + 8) {
    lpKeysPageBase = cur - 7;
    if (lpKeysPageBase < 1) lpKeysPageBase = 1;
  }
}

// FLOW-like: keep Launchpad windows on the playing page / step bank.
static void lpSyncFollowPlayhead() {
  if (!lpFollowPlayhead || !appControllerIsPlaying()) return;
  if (lpKeysOn) {
    lpKeysEnsurePageBase();
    return;
  }
  if (!lpSessionOn) return;
  const unsigned pageSteps = appControllerPageStepCount();
  if (pageSteps < 1) return;
  const unsigned playStep = appControllerPlayheadStep();
  if (playStep < 1) return;
  const unsigned page = appControllerPlayheadPage();
  const unsigned pageStart = (page > 0 ? page - 1 : 0) * pageSteps + 1;
  unsigned local = 0;
  if (playStep >= pageStart) local = playStep - pageStart;
  if (local >= pageSteps) local = pageSteps - 1;
  const unsigned win = (pageSteps <= 8) ? 0u : (local / 8u) * 8u;
  if (win != lpViewXOff) {
    lpViewXOff = win;
    lpClampViewport();
  }
}

static void lpNudgeKeys(int dx, int dy) {
  lpKeysEnsurePageBase();
  uint8_t cuedSlot = 255;
  unsigned cuedPage = 0;
  const bool hasCued = appControllerCuedKeysCell(cuedSlot, cuedPage);
  unsigned page = hasCued ? cuedPage : appControllerEditPage();
  uint8_t slot = hasCued ? cuedSlot : appControllerCurrentSubpatternSlot();
  const unsigned pages = appControllerKeysPageCount();
  if (dx != 0) {
    int next = (int)page + dx;
    if (next < 1 || next > (int)pages) return;  // no wrap
    page = (unsigned)next;
    if (page < lpKeysPageBase) lpKeysPageBase = page;
    if (page >= lpKeysPageBase + 8) lpKeysPageBase = page - 7;
  }
  if (dy != 0) {
    int next = (int)slot + dy;
    if (next < 0 || next > 7) return;  // no wrap
    slot = (uint8_t)next;
  }
  appControllerSelectKeysCell(slot, page);
}

static bool lpHandleCopyModifier(uint8_t cc,uint8_t value) {
  if(cc!=LP_CC_STOP_SOLO_MUTE)return false;
  if(!lpKeysOn){lpCopyHeld=lpCopyUsed=false;return false;}
  if(value){if(!lpCopyHeld)lpCopyUsed=false;lpCopyHeld=true;}
  else {
    const bool toggleMute=lpCopyHeld&&!lpCopyUsed;
    lpCopyHeld=lpCopyUsed=false;
    if(toggleMute)appControllerToggleMuteAll();
  }
  lpPaintDirty=true;
  return true;
}

static void lpHandleControl(uint8_t cc, uint8_t value) {
  if(lpHandleCopyModifier(cc,value))return;
  if (value == 0) return;
  if (cc == LP_CC_USER) {
    appControllerTogglePlayPause();
    lpPaintDirty = true;
    return;
  }
  // KEYS toggles Launchpad playhead-follow (FLOW-like).
  if (cc == LP_CC_KEYS) {
    lpFollowPlayhead = !lpFollowPlayhead;
    if (lpFollowPlayhead) lpSyncFollowPlayhead();
    lpPaintDirty = true;
    return;
  }

  // Note grid: right-column ">" = per-voice mute. Else Stop/Solo/Mute = mute-all.
  if (lpSessionOn && !lpKeysOn) {
    uint8_t voice = 0;
    if (lpSceneCcToVoice(cc, voice)) {
      lpToggleMute(voice);
      return;
    }
  } else if (cc == LP_CC_STOP_SOLO_MUTE) {
    appControllerToggleMuteAll();
    lpPaintDirty = true;
    return;
  }
  // SESSION toggles mixer ↔ pattern selector (leaves note grid).
  if (cc == LP_CC_SESSION) {
    const bool wasGrid = lpSessionOn;
    const bool wasKeys = lpKeysOn;
    lpSessionOn = false;
    lpKeysOn = !lpKeysOn;
    if(!lpKeysOn)lpCopyHeld=lpCopyUsed=false;
    if (wasGrid || wasKeys != lpKeysOn) lpClearPads();
    if (lpKeysOn) {
      lpKeysPageBase = 1;
      lpKeysEnsurePageBase();
    }
    lpPaintDirty = true;
    return;
  }
  // DRUMS: open note grid; once open, toggle DRAW ↔ SINGLE.
  if (cc == LP_CC_DRUMS) {
    const bool entering = !lpSessionOn || lpKeysOn;
    lpKeysOn = false;
    if (!lpSessionOn) {
      lpSessionOn = true;
      if (!appControllerInDrawMode()) appControllerEnterDrawMode();
    } else {
      appControllerToggleSingleMode();
    }
    if (entering) {
      lpClearPads();
      lpResetGridViewport();  // always start at top-left of the page
    } else {
      lpInitViewportFromCursor();
    }
    lpLastSingle = !appControllerIsSingleMode();
    lpLastSessionOn = false;  // force full grid paint
    lpPaintDirty = true;
    return;
  }
  if (lpKeysOn) {
    if (cc == LP_CC_UP) { lpNudgeKeys(0, -1); lpPaintDirty = true; return; }
    if (cc == LP_CC_DOWN) { lpNudgeKeys(0, +1); lpPaintDirty = true; return; }
    if (cc == LP_CC_LEFT) { lpNudgeKeys(-1, 0); lpPaintDirty = true; return; }
    if (cc == LP_CC_RIGHT) { lpNudgeKeys(+1, 0); lpPaintDirty = true; return; }
    return;
  }
  // Note grid: < > page/bank (no wrap); Up/Down = voice (no wrap).
  if (lpSessionOn) {
    if (cc == LP_CC_UP) { appControllerNudgeVoice(+1); lpPaintDirty = true; return; }
    if (cc == LP_CC_DOWN) { appControllerNudgeVoice(-1); lpPaintDirty = true; return; }
    if (cc == LP_CC_LEFT) { lpNudgeGridPageX(-1); lpPaintDirty = true; return; }
    if (cc == LP_CC_RIGHT) { lpNudgeGridPageX(+1); lpPaintDirty = true; return; }
    return;
  }
  // Mixer: arrows nudge the device cursor.
  if (cc == LP_CC_UP) {
    appControllerNudgeCursor(0, +1);
    lpPaintDirty = true;
    return;
  }
  if (cc == LP_CC_DOWN) {
    appControllerNudgeCursor(0, -1);
    lpPaintDirty = true;
    return;
  }
  if (cc == LP_CC_LEFT) {
    appControllerNudgeCursor(-1, 0);
    lpPaintDirty = true;
    return;
  }
  if (cc == LP_CC_RIGHT) {
    appControllerNudgeCursor(+1, 0);
    lpPaintDirty = true;
  }
}

static void lpHandlePad(uint8_t row, uint8_t col) {
  if (lpKeysOn) {
    lpKeysEnsurePageBase();
    const unsigned page = lpKeysPageBase + (unsigned)(col - 1);
    // LP row 8 (top) = main letter A (slot 0); row 1 = slot 7.
    const uint8_t slot = (uint8_t)(8 - row);
    const unsigned pages = appControllerKeysPageCount();
    if (page >= 1 && page <= pages && slot < 8) {
      if(lpCopyHeld){lpCopyUsed=true;appControllerCopyKeysCell(slot,page);}
      else appControllerSelectKeysCell(slot, page);
      lpPaintDirty = true;
    }
    return;
  }
  if (lpSessionOn) {
    unsigned step = 0, matrixY = 0;
    if (!lpGridMap(row, col, step, matrixY)) return;
    appControllerToggleNoteAt(step, matrixY);
    lpPaintDirty = true;
    return;
  }
  if (row == 1) {
    lpToggleMute(col);
    return;
  }
  if (row >= 2 && row <= 6) {
    int vol = lpVolumeForRow(row);
    if (vol >= 0) lpSetVolume(col, vol);
    return;
  }
  if (row == 7) {
    lpSoloToggle(col);
    return;
  }
  if (row == 8) lpSelectVoice(col);
}

static bool lpMuteFlashing(uint8_t ch) {
  if (ch < 1 || ch > 8 || !lpFlashOn[ch]) return false;
  if (lpFlashAge[ch] >= LP_MUTE_FLASH_MS) {
    lpFlashOn[ch] = false;
    return false;
  }
  return true;
}

static void lpPaintSideControls() {
  const bool single = appControllerIsSingleMode();
  const unsigned selected = appControllerGetCurrentChannel();
  lpLight(LP_CC_USER, appControllerIsPlaying() ? LP_COL_GREEN : LP_COL_DIM);
  if (lpSessionOn && !lpKeysOn) {
    for (uint8_t v = 1; v <= 8; v++) {
      const uint8_t cc = (uint8_t)(v * 10 + 9);
      lpLight(cc, appControllerGetMuted(v) ? LP_COL_RED : LP_COL_DIM);
    }
  } else {
    lpLight(LP_CC_STOP_SOLO_MUTE, lpKeysOn&&lpCopyHeld ? LP_COL_YELLOW : (appControllerMuteAllActive() ? LP_COL_RED : LP_COL_DIM));
  }
  // SESSION = pattern selector; DRUMS lit in grid; KEYS = playhead-follow.
  lpLight(LP_CC_SESSION, lpKeysOn ? LP_COL_GREEN : LP_COL_DIM);
  lpLight(LP_CC_DRUMS, lpSessionOn ? (single ? LP_COL_YELLOW : LP_COL_GREEN) : LP_COL_DIM);
  lpLight(LP_CC_KEYS, lpFollowPlayhead ? LP_COL_WHITE : LP_COL_DIM);
  lpLastSingle = single;
  if (lpKeysOn || lpSessionOn) {
    lpLight(LP_CC_UP, LP_COL_GREEN_DIM);
    lpLight(LP_CC_DOWN, LP_COL_GREEN_DIM);
    lpLight(LP_CC_LEFT, LP_COL_GREEN_DIM);
    lpLight(LP_CC_RIGHT, LP_COL_GREEN_DIM);
  } else {
    lpLight(LP_CC_UP, LP_COL_DIM);
    lpLight(LP_CC_DOWN, LP_COL_DIM);
    lpLight(LP_CC_LEFT, LP_COL_DIM);
    lpLight(LP_CC_RIGHT, LP_COL_DIM);
  }
  (void)selected;
}

static void lpPaintMixer() {
  const uint8_t selected = (uint8_t)constrain((int)appControllerGetCurrentChannel(), 1, 8);
  bool anyFlash = false;
  for (uint8_t col = 1; col <= 8; col++) {
    const bool muted = appControllerGetMuted(col);
    const int vol = (int)appControllerGetChannelVolume(col);
    const uint32_t voiceColor = appControllerGetVoiceColor(col);
    const bool muteFlash = lpMuteFlashing(col);
    if (muteFlash) anyFlash = true;
    lpLightVoice(lpCellToNote(1, col), voiceColor, muteFlash ? 255 : (muted ? 6 : 70));
    const uint8_t litRow = muted ? 0 : lpVolumeRowFor(vol);
    for (uint8_t row = 2; row <= 6; row++) {
      uint8_t color = LP_COL_OFF;
      if (litRow && row <= litRow) color = lpVolumePadColor(row, row == litRow);
      lpLight(lpCellToNote(row, col), color);
    }
    const bool thisSolo = lpSoloActive && lpSoloChannel == col;
    lpLight(lpCellToNote(7, col), thisSolo ? LP_COL_YELLOW : LP_COL_DIM);
    lpLightVoice(lpCellToNote(8, col), voiceColor, selected == col ? 127 : 10);
    lpLastColor[col] = voiceColor;
  }
  lpLastVoice = selected;
  lpLastSolo = lpSoloActive;
  for (uint8_t ch = 1; ch <= 8; ch++) {
    lpLastVol[ch] = (uint8_t)appControllerGetChannelVolume(ch);
    lpLastMute[ch] = appControllerGetMuted(ch);
  }
  lpPaintDirty = anyFlash;
}

static void lpPaintGrid() {
  const unsigned cursorStep = appControllerCursorStep();
  const unsigned cursorRow = appControllerCursorRow();
  const unsigned playStep = appControllerIsPlaying() ? appControllerPlayheadStep() : 0;
  const bool single = appControllerIsSingleMode();
  const unsigned brush = appControllerGetCurrentChannel();
  uint8_t playCol = 255, cursorCol = 255, cursorLpRow = 255;

  // Locate cursor / playhead columns before lighting pads.
  for (uint8_t row = 1; row <= 8; row++) {
    for (uint8_t col = 1; col <= 8; col++) {
      unsigned step = 0, matrixY = 0;
      if (!lpGridMap(row, col, step, matrixY)) continue;
      if (step == cursorStep && matrixY == cursorRow) {
        cursorCol = col;
        cursorLpRow = row;
      }
      if (playStep != 0 && step == playStep) playCol = col;
    }
  }

  for (uint8_t row = 1; row <= 8; row++) {
    for (uint8_t col = 1; col <= 8; col++) {
      unsigned step = 0, matrixY = 0;
      if (!lpGridMap(row, col, step, matrixY)) {
        lpLight(lpCellToNote(row, col), LP_COL_OFF);
        lpLastGridCh[row - 1][col - 1] = 0;
        continue;
      }
      const uint8_t ch = appControllerNoteChannelAt(step, matrixY);
      lpLastGridCh[row - 1][col - 1] = ch;
      const bool isCursor = (col == cursorCol && row == cursorLpRow);
      const bool isPlay = (playCol == col);
      // Row's resting voice colour (DRAW home voice, or brush in SINGLE).
      unsigned baseCh = single ? brush : (matrixY > 1 ? matrixY - 1 : 1);
      if (baseCh < 1) baseCh = 1;
      if (baseCh > 8) baseCh = 8;
      const uint32_t baseRgb = appControllerGetVoiceColor(baseCh);
      const bool painted = (ch != 0) && (!single || ch == brush);

      // Steady grid: near-black base vs full-bright painted.
      // Notes under the playhead light white.
      if (painted && isPlay) {
        lpLight(lpCellToNote(row, col), LP_COL_WHITE);
      } else if (painted) {
        lpLightVoice(lpCellToNote(row, col), appControllerGetVoiceColor(ch), 255);
      } else if (isPlay) {
        lpLight(lpCellToNote(row, col), LP_COL_RED_DIM);
      } else {
        lpLightVoice(lpCellToNote(row, col), baseRgb, isCursor ? 8 : 3);
      }
    }
  }
  lpLastGridCursorCol = cursorCol;
  lpLastGridCursorRow = cursorLpRow;
  lpLastGridPlayCol = playCol;
  lpLastSingle = single;
  lpLastViewXOff = lpViewXOff;
  lpLastViewY0 = lpViewY0;
  lpLastEditPage = appControllerEditPage();
  lpLastVoice = (uint8_t)constrain((int)brush, 1, 14);
  for (uint8_t ch = 1; ch <= 8; ch++) lpLastMute[ch] = appControllerGetMuted(ch);
  // Playhead column moves while playing; no per-hit flash refresh.
  lpPaintDirty = appControllerIsPlaying();
}

static bool lpKeysBlinkOn() {
  return ((millis() / LP_KEYS_BLINK_MS) & 1u) == 0;
}

static void lpPaintKeys() {
  lpKeysEnsurePageBase();
  const bool playing = appControllerIsPlaying();
  const unsigned curPage = playing ? appControllerPlayheadPage() : appControllerEditPage();
  const uint8_t curSlot = appControllerCurrentSubpatternSlot();
  uint8_t cuedSlot = 255;
  unsigned cuedPage = 0;
  const bool hasCued = appControllerCuedKeysCell(cuedSlot, cuedPage);
  const unsigned pages = appControllerKeysPageCount();
  for (uint8_t row = 1; row <= 8; row++) {
    const uint8_t slot = (uint8_t)(8 - row);  // top row = main (A)
    const uint16_t pageMask = appControllerSubpatternPageMask(slot);
    for (uint8_t col = 1; col <= 8; col++) {
      const unsigned page = lpKeysPageBase + (unsigned)(col - 1);
      uint8_t color = LP_COL_OFF;
      if (page >= 1 && page <= pages) {
        const bool isCurrent = (page == curPage && slot == curSlot);
        const bool isCued = hasCued && (page == cuedPage && slot == cuedSlot);
        const bool pageHas = (pageMask & (uint16_t)(1u << (page - 1))) != 0;
        lpLightSubpattern(lpCellToNote(row,col),slot,pageHas,isCurrent,isCued,millis(),page);
        continue;
      }
      lpLight(lpCellToNote(row, col), color);
    }
  }
  lpPaintDirty = false;
}

static void lpPaint() {
  if (!lpMidi) return;
  lpSyncFollowPlayhead();
  if (lpKeysOn) lpPaintKeys();
  else if (lpSessionOn) lpPaintGrid();
  else lpPaintMixer();
  lpPaintSideControls();
  lpLastSessionOn = lpSessionOn;
  lpPaintTimer = 0;
}

static bool lpStateChanged() {
  static bool lastKeys = false;
  static unsigned lastKeysPage = 0;
  static uint8_t lastKeysSlot = 255;
  static unsigned lastKeysBase = 0;
  if (lpKeysOn != lastKeys) {
    lastKeys = lpKeysOn;
    return true;
  }
  if (lpKeysOn) {
    static bool lastCopyFlash = false;
    const bool copyFlash = lpCopyFeedback.active(millis());
    if(copyFlash!=lastCopyFlash){lastCopyFlash=copyFlash;return true;}
    static bool lastKeysMuteAll = false;
    static bool lastFollow = false;
    static bool lastKeysPlaying = false;
    static bool lastKeysBlink = false;
    static bool lastHasCued = false;
    static uint8_t lastCuedSlot = 255;
    static unsigned lastCuedPage = 0;
    static uint8_t lastLetterMask = 0;
    static uint16_t lastPageMasks[8] = {};
    const bool muteAll = appControllerMuteAllActive();
    const bool single = appControllerIsSingleMode();
    const bool playing = appControllerIsPlaying();
    const bool blinkOn = lpKeysBlinkOn();
    const unsigned curPage = playing ? appControllerPlayheadPage() : appControllerEditPage();
    const uint8_t curSlot = appControllerCurrentSubpatternSlot();
    uint8_t cuedSlot = 255;
    unsigned cuedPage = 0;
    const bool hasCued = appControllerCuedKeysCell(cuedSlot, cuedPage);
    const uint8_t letterMask = appControllerCurrentFileLetterMask();
    bool pageMasksChanged = false;
    uint16_t curPageMasks[8];
    for (uint8_t s = 0; s < 8; ++s) {
      curPageMasks[s] = appControllerSubpatternPageMask(s);
      if (curPageMasks[s] != lastPageMasks[s]) pageMasksChanged = true;
    }
    if (curPage != lastKeysPage
        || curSlot != lastKeysSlot
        || lpKeysPageBase != lastKeysBase
        || muteAll != lastKeysMuteAll
        || single != lpLastSingle
        || playing != lastKeysPlaying
        || lpFollowPlayhead != lastFollow
        || blinkOn != lastKeysBlink
        || hasCued != lastHasCued
        || cuedSlot != lastCuedSlot
        || cuedPage != lastCuedPage
        || letterMask != lastLetterMask
        || pageMasksChanged) {
      lastKeysPage = curPage;
      lastKeysSlot = curSlot;
      lastKeysBase = lpKeysPageBase;
      lastKeysMuteAll = muteAll;
      lastKeysPlaying = playing;
      lastFollow = lpFollowPlayhead;
      lastKeysBlink = blinkOn;
      lastHasCued = hasCued;
      lastCuedSlot = cuedSlot;
      lastCuedPage = cuedPage;
      lastLetterMask = letterMask;
      memcpy(lastPageMasks, curPageMasks, sizeof(lastPageMasks));
      return true;
    }
    return false;
  }
  if (lpSessionOn != lpLastSessionOn) return true;
  if (lpSessionOn) {
    if (appControllerIsSingleMode() != lpLastSingle) return true;
    if (lpViewXOff != lpLastViewXOff || lpViewY0 != lpLastViewY0) return true;
    if (appControllerEditPage() != lpLastEditPage) return true;
    if (appControllerGetCurrentChannel() != lpLastVoice) return true;
    for (uint8_t ch = 1; ch <= 8; ch++) {
      if (lpLastMute[ch] != appControllerGetMuted(ch)) return true;
    }
    const unsigned cursorStep = appControllerCursorStep();
    const unsigned cursorRow = appControllerCursorRow();
    const unsigned playStep = appControllerIsPlaying() ? appControllerPlayheadStep() : 0;
    uint8_t playCol = 255, cursorCol = 255, cursorLpRow = 255;
    for (uint8_t row = 1; row <= 8; row++) {
      for (uint8_t col = 1; col <= 8; col++) {
        unsigned step = 0, matrixY = 0;
        if (!lpGridMap(row, col, step, matrixY)) continue;
        if (step == cursorStep && matrixY == cursorRow) {
          cursorCol = col;
          cursorLpRow = row;
        }
        if (playStep != 0 && step == playStep) playCol = col;
        const uint8_t ch = appControllerNoteChannelAt(step, matrixY);
        if (lpLastGridCh[row - 1][col - 1] != ch) return true;
      }
    }
    if (cursorCol != lpLastGridCursorCol || cursorLpRow != lpLastGridCursorRow) return true;
    if (playCol != lpLastGridPlayCol) return true;
    return false;
  }

  uint8_t selected = (uint8_t)constrain((int)appControllerGetCurrentChannel(), 1, 8);
  if (selected != lpLastVoice || lpSoloActive != lpLastSolo) return true;
  if (appControllerIsSingleMode() != lpLastSingle) return true;
  static bool lastPlaying = false;
  static bool lastMuteAll = false;
  const bool playing = appControllerIsPlaying();
  const bool muteAll = appControllerMuteAllActive();
  if (playing != lastPlaying || muteAll != lastMuteAll) {
    lastPlaying = playing;
    lastMuteAll = muteAll;
    return true;
  }
  for (uint8_t ch = 1; ch <= 8; ch++) {
    if (lpLastMute[ch] != appControllerGetMuted(ch)) return true;
    if (lpLastColor[ch] != appControllerGetVoiceColor(ch)) return true;
    if (lpLastVol[ch] != (uint8_t)appControllerGetChannelVolume(ch)) return true;
  }
  return false;
}

static void lpPrintPort(const char *tag, MIDIDeviceBase *m) {
  if (!m) {
    Serial.printf("LP %s: null\n", tag);
    return;
  }
  if (!(*m)) {
    Serial.printf("LP %s: not claimed\n", tag);
    return;
  }
  Serial.printf("LP %s: vid=%04X pid=%04X\n", tag, m->idVendor(), m->idProduct());
}

static void lpPrintPortsc() {
  // IMXRT USBHS PORTSC1: CCS=bit0, PE=bit2, PP=bit12, LSP/HSP speed bits
  const uint32_t portsc = USBHS_PORTSC1;
  const bool ccs = (portsc & USBHS_PORTSC_CCS) != 0;
  const bool pe = (portsc & USBHS_PORTSC_PE) != 0;
  const bool pp = (portsc & USBHS_PORTSC_PP) != 0;
  Serial.printf("LP PORTSC=%08lX CCS=%u PE=%u PP=%u\n",
                (unsigned long)portsc, ccs ? 1u : 0u, pe ? 1u : 0u, pp ? 1u : 0u);
}

static bool lpEnsureHost() {
  if (lpReady) return true;
  if (!lpArmed) return false;
  if (millis() < LP_HOST_DELAY_MS) return false;

  if (lpInitStep == 0) {
    Serial.println(F("LP construct"));
    Serial.flush();
    lpUsb = new (lpUsbStore) USBHost();
    lpHub = new (lpHubStore) USBHub(*lpUsb);
    lpMidiA = new (lpMidiStoreA) MIDIDevice_BigBuffer(*lpUsb);
    Serial.printf("LP storage hub=%p MIDI=%p (RAM1), programmer cable=%u\n",
                  (void *)lpHub, (void *)lpMidiA, LP_MIDI_CABLE);
    lpInitStep = 1;
    return false;
  }

  if (lpInitStep == 1) {
    Serial.println(F("LP begin"));
    Serial.flush();
    lpUsb->begin();
    // Let USBHost_t36 own port reset and connect/disconnect handling. Direct
    // PORTSC read-modify-writes also acknowledge write-one-to-clear change
    // bits and can hide events from the host ISR.
    lpEnumTicks = 0;
    lpInitStep = 2;
    lpTaskTimer = 0;
    return false;
  }

  if (lpInitStep == 2) {
    // Enumeration/control completion runs in the host ISR. Task services
    // active drivers; calling it more often cannot repair stalled descriptors.
    lpUsb->Task();
    lpEnumTicks++;
    if (lpEnumTicks == 1 || (lpEnumTicks % 200) == 0) {
      Serial.printf("LP enum tick %u\n", lpEnumTicks);
      lpPrintPortsc();
      Serial.flush();
    }
    // Wait up to ~5s of loop ticks or until a MIDI interface claims.
    if (lpEnumTicks < 1000 && !(lpMidiA && (*lpMidiA))) {
      return false;
    }
    lpReady = true;
    lpInitStep = 3;
    lpDiagTimer = 0;
    lpTaskTimer = 0;
    Serial.println(F("Launchpad USB host running (claims below)"));
    Serial.flush();
    lpPrintPortsc();
    lpPrintPort("MIDI interface", lpMidiA);
    return true;
  }

  return lpReady;
}

bool launchpadGridViewActive() { return lpSessionOn && !lpKeysOn; }
bool launchpadKeysViewActive() { return lpKeysOn; }
void launchpadNotifyStateChanged() { lpPaintDirty = true; }

bool launchpadGetGridBorder(unsigned &localX0, unsigned &y0, unsigned &localX1, unsigned &y1) {
  if (!launchpadGridViewActive()) return false;
  lpClampViewport();
  const unsigned pageSteps = appControllerPageStepCount();
  if (pageSteps < 1) return false;
  localX0 = lpViewXOff + 1;
  unsigned w = 8;
  if (lpViewXOff + w > pageSteps) w = pageSteps - lpViewXOff;
  if (w < 1) return false;
  localX1 = lpViewXOff + w;
  y0 = lpViewY0;
  y1 = lpViewY0 + 7;
  if (!appControllerIsSingleMode()) {
    if (y1 > 9) y1 = 9;
  } else {
    if (y1 > 15) y1 = 15;
  }
  return localX0 >= 1 && localX1 >= localX0 && y0 >= 1 && y1 >= y0;
}

void launchpadNoteFlash(unsigned ch) {
  if (ch < 1 || ch > 8) return;
  // Mixer mute-row flash only — grid/draw stays steady.
  if (lpSessionOn) return;
  lpFlashOn[ch] = true;
  lpFlashAge[ch] = 0;
  lpPaintDirty = true;
}

void launchpadNotifyPageCopied(uint8_t sourceSlot,unsigned sourcePage,uint8_t targetSlot,unsigned targetPage) {
  lpCopyFeedback.begin(sourceSlot,sourcePage,targetSlot,targetPage,millis());
  lpPaintDirty=true;
}

void launchpadHostBegin() {
  for (uint8_t i = 0; i < 9; i++) {
    lpLastVol[i] = 16;
    lpLastMute[i] = false;
    lpFlashOn[i] = false;
  }
  lpArmed = true;
  lpReady = false;
  lpCopyHeld=lpCopyUsed=false;
  lpInitStep = 0;
  lpEnumTicks = 0;
  lpConnectStep = 0;
  lpUsb = nullptr;
  lpHub = nullptr;
  lpMidiA = nullptr;
  lpMidi = nullptr;
  Serial.println(F("BOOT launchpad USB host armed"));
  Serial.flush();
}

void launchpadHostService() {
  if (!lpEnsureHost()) return;

  // Keep Task hot while a device is present but unclaimed (enum in progress).
  const bool anyClaimed = lpMidiA && (*lpMidiA);
  if (!anyClaimed || lpTaskTimer >= LP_TASK_IDLE_MS) {
    lpTaskTimer = 0;
    lpUsb->Task();
  }

  MIDIDeviceBase *port = lpPickPort();
  const bool connected = port != nullptr;

  if (connected && !lpWasConnected) {
    lpMidi = port;
    lpConnectStep = 1;
    lpConnectTimer = 0;
    Serial.printf("Launchpad seen on MIDI cable 1 vid=%04X pid=%04X — staging programmer\n",
                  lpMidi->idVendor(), lpMidi->idProduct());
    lpPrintPort("MIDI interface", lpMidiA);
  } else if (!connected && lpWasConnected) {
    if (lpSoloActive) {
      for (unsigned i = 1; i < 16; i++) appControllerApplySoloMute(i, lpSoloSaved[i]);
      lpSoloActive = false;
      lpSoloChannel = 0;
    }
    lpMidi = nullptr;
    lpConnectStep = 0;
    lpCopyHeld=lpCopyUsed=false;
    Serial.println(F("Launchpad disconnected"));
  }
  lpWasConnected = connected;

  if (!connected) {
    if (lpDiagTimer >= 2000) {
      lpDiagTimer = 0;
      lpPrintPortsc();
      lpPrintPort("MIDI interface", lpMidiA);
    }
    return;
  }

  // Staged mode switch — one SysEx every 80ms, no blocking delay storms.
  if (lpConnectStep > 0 && lpConnectStep < 10 && lpConnectTimer >= 80) {
    lpConnectTimer = 0;
    MIDIDeviceBase *target = lpMidi;
    if (lpConnectStep == 1) {
      lpSendStandalone(target);
      lpConnectStep = 2;
    } else if (lpConnectStep == 2) {
      lpSendProgrammer(target);
      lpConnectStep = 3;
    } else if (lpConnectStep == 3) {
      lpSendProgLayout(target);
      lpConnectStep = 4;
    } else if (lpConnectStep == 4) {
      // Clear a few pads gently (not full 64-pad blast).
      for (uint8_t n = 11; n <= 18; n++) lpLight(n, LP_COL_OFF);
      lpConnectStep = 5;
    } else {
      lpPaintDirty = true;
      lpConnectStep = 10;
      Serial.println(F("Launchpad programmer staged"));
    }
  }

  auto drain = [](MIDIDeviceBase *m) {
    if (!m || !(*m)) return;
    while (m->read()) {
      if (m != lpMidi || m->getCable() != LP_MIDI_CABLE) continue;
      uint8_t type = m->getType();
      uint8_t data1 = m->getData1();
      uint8_t data2 = m->getData2();
      if (type == MIDIDeviceBase::NoteOn && data2 > 0) {
        uint8_t row, col;
        if (lpNoteToCell(data1, row, col)) lpHandlePad(row, col);
      } else if (type == MIDIDeviceBase::ControlChange) {
        lpHandleControl(data1, data2);
      }
    }
  };
  drain(lpMidiA);

  if (lpConnectStep >= 10 && lpPaintTimer >= 35 && (lpPaintDirty || lpStateChanged())) {
    lpPaint();
  }
}

#else

void launchpadNotifyPageCopied(uint8_t,unsigned,uint8_t,unsigned) {}
void launchpadHostBegin() {}
void launchpadHostService() {}
void launchpadNoteFlash(unsigned) {}
void launchpadNotifyStateChanged() {}
bool launchpadKeysViewActive() { return false; }
bool launchpadGridViewActive() { return false; }
bool launchpadGetGridBorder(unsigned &, unsigned &, unsigned &, unsigned &) { return false; }

#endif

