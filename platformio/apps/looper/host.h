#pragma once
#include "toern_apps_config.h"
#include <stdint.h>
// Arduino emits a prototype for the optional sketch hook even in builds without Looper.
using LooperTakeReader = void (*)(int, unsigned, int16_t*, unsigned);
#if TOERN_APP_LOOPER
class AudioStream;
void looperPreparePattern();
void looperPatternVoices(const unsigned char voices[4], const bool active[4]);
bool looperConnect(AudioStream &stream, const unsigned char voices[4]);
void looperClockStep(unsigned position, float bpm);
bool looperTransportStop();  // True while Looper owns a RAM session, suppressing the pause autosave.
unsigned looperGridSpan();
bool looperExtendGrid(unsigned steps);
bool looperGridHit(int voice);
bool looperClockLost();
void looperInstallTake(unsigned voice, int take, unsigned frames, LooperTakeReader read);
void looperOpenDraw();
bool looperRecallSession(unsigned slot, bool reloadPattern = false);
int looperSeedKit(unsigned slot, bool start);
int looperSavePattern(unsigned slot, bool start);
void storageTransferBegin(bool kit, bool saving);
void storageTransferShowKitSave();
bool storageTransferIs(bool kit, bool saving);
void storageTransferProgress(unsigned percent);
void storageTransferFinish(bool success, bool white);
bool storageResultVisible();
bool kitSavePending();
void looperPrintState();
void looperFootCommand(unsigned cc, unsigned value);
#endif
