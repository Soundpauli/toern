#pragma once
#include "toern_apps_config.h"
#if TOERN_APP_LOOPER
class AudioStream;
void looperPreparePattern();
void looperPatternVoices(const unsigned char voices[5], const bool active[5]);
bool looperConnect(AudioStream &stream, const unsigned char voices[5]);
void looperClockStep(unsigned position, float bpm);
void looperTransportStop();
unsigned looperGridSpan();
bool looperExtendGrid(unsigned steps);
bool looperGridHit(int voice);
bool looperClockLost();
void looperOpenDraw();
bool looperRecallSession(unsigned slot);
int looperSeedKit(unsigned slot, bool start);
int looperSavePattern(unsigned slot, bool start);
void looperPrintState();
void looperFootCommand(unsigned cc, unsigned value);
#endif
