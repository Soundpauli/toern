#pragma once
#include <stdint.h>

// Optional RAM performance layer over the framework's persistent note grid.
// The provider owns its buffers, musical policy, UI and background work. The
// sequencer/editor only ask for grids, timing, voice state and overlay drawing.
// Callbacks used by the playback timer must be bounded and must not allocate.
#include "toern_app_types.h"
#include "src/toern_note_store.h"
using ToernNoteGrid = Note (*)[17];

struct ToernPerformance {
  bool (*active)();
  bool (*viewingOutput)();
  void (*toggleView)();
  ToernNoteGrid (*outputGrid)();
  ToernNoteGrid (*editableGrid)();
  unsigned (*outputPage)();
  unsigned (*recordStep)(unsigned);
  void (*focusEditPage)();
  void (*clearSource)(unsigned);
  unsigned (*volume)(int);
  void (*manualVolume)(int, unsigned);
  bool (*muted)(int);
  void (*setMute)(int, bool);
  void (*prepareStep)();
  void (*advanceStep)();
  void (*stop)();
  bool (*statusVisible)();
  void (*drawStatus)();
  void (*drawPages)();
  void (*printState)();
  uint8_t (*generationRole)(uint8_t);
};

// Register once at startup. No provider means ordinary sequencer behavior.
bool appRegisterPerformance(const ToernPerformance *provider);
bool appPerformanceActive();
bool appViewingPerformance();
void appTogglePerformanceView();
NoteGridView appPerformanceGrid();
NoteGridView appEditableGrid();
unsigned appPerformancePage();
unsigned appRecordStep(unsigned step);
void appFocusEditPage();
void appClearPerformanceSource(unsigned channel);
unsigned appPerformanceVolume(int channel);
void appPerformanceManualVolume(int channel, unsigned volume);
bool appPerformanceMuted(int channel);
void appPerformanceSetMute(int channel, bool muted);
void appPerformancePrepareStep();
void appPerformanceAdvanceStep();
void appStopPerformance();
bool appPerformanceStatusVisible();
void appDrawPerformanceStatus();
bool appDrawPerformancePages();
void appPrintPerformanceState();
uint8_t appPerformanceGenerationRole(uint8_t channel);

// Basic storage/voice primitives available to performance providers.
bool appPatternStorageReady();
bool appQueueFill(int channel);
void appCancelFills();
