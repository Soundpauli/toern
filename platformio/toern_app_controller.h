#pragma once
#include <stdint.h>

// Basic sequencer, voice and subpattern operations for external controller apps.
bool appControllerGetChildLock();
unsigned appControllerGetCurrentChannel();
void appControllerSelectVoice(unsigned ch);
unsigned appControllerGetChannelVolume(unsigned ch);
void appControllerSetChannelVolume(unsigned ch, int vol);
bool appControllerGetMuted(unsigned ch);
void appControllerSetMuted(unsigned ch, bool muted);
void appControllerApplySoloMute(unsigned ch, bool muted);
bool appControllerSliderOwnsChannel(unsigned ch);
void appControllerTogglePlayPause();
void appControllerToggleMuteAll();
bool appControllerIsPlaying();
bool appControllerMuteAllActive();
bool appControllerInDrawMode();
bool appControllerIsSingleMode();
void appControllerEnterDrawMode();
void appControllerToggleSingleMode();
void appControllerNudgeCursor(int dx, int dy);
void appControllerNudgeVoice(int dy);
unsigned appControllerPageStepCount();     // maxX
unsigned appControllerEditPage();
unsigned appControllerPageCount();         // reachable edit pages
void appControllerSetEditPage(unsigned page);
void appControllerFocusGridCell(unsigned step, unsigned row);  // cursor + encoders into view
unsigned appControllerCursorStep();        // GLOB.x
unsigned appControllerCursorRow();         // GLOB.y
unsigned appControllerPlayheadStep();      // beat while playing, else 0
unsigned appControllerPlayheadPage();      // page of beat while playing, else edit page
uint8_t appControllerNoteChannelAt(unsigned step, unsigned row);
void appControllerToggleNoteAt(unsigned step, unsigned row);
uint32_t appControllerGetVoiceColor(unsigned ch);  // active color scheme, 0xRRGGBB
uint8_t appControllerCurrentSubpatternSlot();
uint8_t appControllerCurrentFileLetterMask();           // letters present in current family
uint16_t appControllerSubpatternPageMask(uint8_t slot); // pages with content for letter
unsigned appControllerKeysPageCount();                  // reachable pages in current file
bool appControllerCuedKeysCell(uint8_t &slot, unsigned &page);
void appControllerSelectKeysCell(uint8_t slot, unsigned page);
bool appControllerCopyKeysCell(uint8_t slot, unsigned page); // copy active page, no activation

// Controller implementations publish events/overlays without core app dependencies.
struct ToernController {
  void (*begin)();
  void (*noteFlash)(unsigned);
  void (*stateChanged)();
  void (*pageCopied)(uint8_t,unsigned,uint8_t,unsigned);
  bool (*keysViewActive)();
  void (*drawOverlay)();
};
bool appRegisterController(const ToernController *controller);
void appControllerBegin();
void appControllerNoteFlash(unsigned channel);
void appControllerStateChanged();
void appControllerPageCopied(uint8_t sourceSlot,unsigned sourcePage,uint8_t targetSlot,unsigned targetPage);
bool appControllerKeysViewActive();
void appDrawControllerOverlay();

// M-VAVE mixer inputs are independent of the selected grid voice.
void appMixerSetVolume(unsigned ch, int volume);
void appMixerToggleMute(unsigned ch);
bool appMixerTurnEncoder(unsigned encoder, int delta);
bool appMixerMoveCursor(int dx, int dy);
void appMixerOpenVoiceFilter(unsigned ch);
unsigned appMixerFilterVoice();
void appMixerOpenMenu();
bool appMixerMenuOpen();
void appMixerBackToDraw();
void appMixerConfirmMenu();
void appMixerToggleSingleVoice(unsigned ch);
unsigned appMixerSingleVoice();
void appMixerSetRecordHeld(bool held);
bool appMixerRecHeld();
bool appMixerRecording();
void appMixerSetFnHeld(bool held);
