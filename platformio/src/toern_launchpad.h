#pragma once
#include <stdint.h>

// Teensy USB-host Launchpad mixer/grid. Safe when TOERN_LAUNCHPAD_HOST=0 (stubs).
void launchpadHostBegin();
void launchpadHostService();
// ISR-safe: mark a channel's mute pad for a short brighter flash.
void launchpadNoteFlash(unsigned ch);

// Bridge helpers implemented in toern.ino (avoid pulling GlobalVars into this TU).
bool launchpadGetChildLock();
unsigned launchpadGetCurrentChannel();
void launchpadSelectVoice(unsigned ch);
unsigned launchpadGetChannelVolume(unsigned ch);
void launchpadSetChannelVolume(unsigned ch, int vol);
bool launchpadGetMuted(unsigned ch);
void launchpadSetMuted(unsigned ch, bool muted);
// Solo/mute-all: change mute only — never touch fader/Launchpad volume.
void launchpadApplySoloMute(unsigned ch, bool muted);
// True when the NeoSlider is away from the bottom stop (fader is master).
// False when parked/muted via fader — Launchpad may take over volume/mute.
bool launchpadSliderOwnsChannel(unsigned ch);
void launchpadTogglePlayPause();
void launchpadToggleMuteAll();
bool launchpadIsPlaying();
bool launchpadMuteAllActive();
bool launchpadInDrawMode();
bool launchpadIsSingleMode();
void launchpadEnterDrawMode();
void launchpadToggleSingleMode();
void launchpadNudgeCursor(int dx, int dy);
// Grid Session: Up/Down select voice (no wrap).
void launchpadNudgeVoice(int dy);
// Grid view: page-local window of the note matrix.
unsigned launchpadPageStepCount();     // maxX
unsigned launchpadEditPage();
unsigned launchpadPageCount();         // reachable edit pages
void launchpadSetEditPage(unsigned page);
void launchpadFocusGridCell(unsigned step, unsigned row);  // cursor + encoders into view
unsigned launchpadCursorStep();        // GLOB.x
unsigned launchpadCursorRow();         // GLOB.y
unsigned launchpadPlayheadStep();      // beat while playing, else 0
unsigned launchpadPlayheadPage();      // page of beat while playing, else edit page
uint8_t launchpadNoteChannelAt(unsigned step, unsigned row);
void launchpadToggleNoteAt(unsigned step, unsigned row);
uint32_t launchpadGetVoiceColor(unsigned ch);  // active color scheme, 0xRRGGBB

// KEYS browser (current file only): edit page (x) × subpattern letter (y).
uint8_t launchpadCurrentSubpatternSlot();
uint8_t launchpadCurrentFileLetterMask();           // letters present in current family
uint16_t launchpadSubpatternPageMask(uint8_t slot); // pages with content for letter
unsigned launchpadKeysPageCount();                  // reachable pages in current file
bool launchpadCuedKeysCell(uint8_t &slot, unsigned &page);
void launchpadSelectKeysCell(uint8_t slot, unsigned page);
bool launchpadCopyKeysCell(uint8_t slot, unsigned page); // copy active page, no activation
void launchpadNotifyPageCopied(uint8_t sourceSlot,unsigned sourcePage,uint8_t targetSlot,unsigned targetPage);
void launchpadNotifyStateChanged();
bool launchpadKeysViewActive();

// Session grid viewport (Launchpad) → blue border on device matrix.
bool launchpadGridViewActive();
// Local device coords (1-based): inclusive rectangle of the LP window.
bool launchpadGetGridBorder(unsigned &localX0, unsigned &y0, unsigned &localX1, unsigned &y1);
