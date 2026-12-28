"""Compile and exercise firmware clock math, UART transport, and actual handlers."""
from pathlib import Path
import subprocess
import sys
import tempfile
import re

root = (Path(__file__).resolve().parents[2] / 'platformio')
midi = (root / 'toern_midi.ino').read_text()
sketch = (root / 'toern.ino').read_text()
sample = (root / 'toern_sample.ino').read_text()

def function(source, name):
    match = re.search(r'^(?:(?:static|inline|FLASHMEM) )*(?:void|bool) ' + name + r'\([^\n]*\) \{', source, re.M)
    assert match, name
    start = match.start()
    end = source.index('{', start) + 1
    depth = 1
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[start:end]

flags = ['-isystem', '/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1'] if sys.platform == 'darwin' else []
def run(tmp, name, source):
    path = tmp / (name + '.cpp')
    path.write_text(source)
    subprocess.run(['c++', '-std=c++17', *flags, '-I', str(root), '-I', str(tmp), str(path), '-o', str(tmp / name)], check=True)
    subprocess.run([str(tmp / name)], check=True)

with tempfile.TemporaryDirectory(prefix='toern-midi-clock-') as tmp:
    tmp = Path(tmp)
    run(tmp, 'clock', r'''
#include "src/toern_midi_clock.h"
#include <cassert>
using toern_midi::ClockFollower;
int main() {
 for (double bpm : {40.0, 110.10, 127.65, 300.0}) {
  ClockFollower f;
  const double clock = 60000000.0 / (bpm * 24.0);
  const uint32_t start = 0xffff0000u; // micros wrap in acquisition window
  assert(!f.tick(start));
  for (unsigned i=1; i<=5; ++i) assert(!f.tick(start + uint32_t(std::round(i * clock))));
  assert(f.tick(start + uint32_t(std::round(6 * clock))));
  assert(f.ready() && std::fabs(f.bpm() - bpm) < 0.002);
  for (unsigned i=7; i<=240; ++i) f.tick(start + uint32_t(std::round(i * clock)));
  const uint32_t last = start + uint32_t(std::round(240 * clock));
  assert(f.stable(last) && std::fabs(f.bpm() - bpm) < 0.002);
  assert(!f.stable(last + 500000u));
  assert(!f.tick(last + 2100000u) && !f.ready());
 }
 ClockFollower f;
 double us=1000000, clock=60000000.0/(110.10*24);
 // Endpoint jitter is smoothed without throwing away decimal tempo.
 for (int i=0; i<500; ++i) {
  us += clock;
  f.tick(uint32_t(std::round(us)) + (i%2 ? 500 : 0));
 }
 assert(std::fabs(f.bpm()-110.10) < 0.03);
 // +/-1ms USB-MIDI frame jitter at 120 BPM must settle to a steady display readout.
 {
  ClockFollower usb;
  double t=1000000, p=60000000.0/(120.0*24.0);
  int minTenths=9999, maxTenths=0;
  for (int i=0; i<400; ++i) {
   t += p;
   const int32_t jitter = (i % 4 == 0) ? 1000 : ((i % 4 == 2) ? -1000 : 0);
   usb.tick(uint32_t(std::round(t)) + jitter);
   if (i >= 120) {
    assert(std::fabs(usb.bpm() - 120.0) < 0.05);
    int tenths = int(std::lround(usb.displayBpm() * 10.0f));
    if (tenths < minTenths) minTenths = tenths;
    if (tenths > maxTenths) maxTenths = tenths;
   }
  }
  assert(minTenths == 1200 && maxTenths == 1200);
 }
 // Display hysteresis prevents flickering right on a half-tenth boundary (120.05 BPM).
 {
  ClockFollower edge;
  double t=1000000, p=60000000.0/(120.05*24.0);
  for (int i=0; i<120; ++i) { t += p; edge.tick(uint32_t(std::round(t))); }
  const float lockedDisplay = edge.displayBpm();
  for (int i=0; i<120; ++i) {
   t += p;
   edge.tick(uint32_t(std::round(t)) + ((i % 2) ? 200 : -200));
   assert(edge.displayBpm() == lockedDisplay);
  }
 }
 // A deliberate tempo change is followed in under two quarter notes.
 clock=60000000.0/(135.25*24);
 for (int i=0; i<48; ++i) {us+=clock; f.tick(uint32_t(std::round(us)));}
 assert(std::fabs(f.bpm()-135.25) < 0.1);
 const double base=f.stepUs();
 const uint32_t boundary=10000000, step=boundary-10000;
 assert(f.correctedStepUs(boundary, step, 0)>base); // early: lengthen
 assert(f.correctedStepUs(boundary, boundary+10000, 0)<base); // late: shorten
 assert(std::fabs(f.correctedStepUs(boundary, boundary+17000, 17000)-base)<1);
 assert(std::fabs(f.correctedStepUs(0x100u, 0xfffff000u, 0)-base-1088)<1);
 assert(std::fabs(f.correctedStepUs(boundary, boundary-uint32_t(base*.45), 0)-base)<=base*.05001);
 // Repeated phase corrections converge rather than free-running at an offset.
 double phase=20000;
 for (int i=0;i<48;++i) phase+=f.correctedStepUs(boundary, boundary+uint32_t(phase),0)-base;
 assert(std::fabs(phase)<2);
 // A short stop must not turn a steady 130 BPM stream into a slow tempo.
 for(uint32_t gap : {100000u,750000u,1500000u,2100000u}) {
  ClockFollower resumed;
  const double pulse=60000000.0/(130*24);
  for(int i=0;i<=96;++i)resumed.tick(1000000+uint32_t(std::round(i*pulse)));
  const uint32_t restart=1000000+uint32_t(std::round(97*pulse))+gap;
  resumed.tick(restart);
  if(resumed.ready())assert(std::fabs(resumed.bpm()-130)<0.002);
  assert(!resumed.stable(restart));
  for(int i=1;i<=48;++i)resumed.tick(restart+uint32_t(std::round(i*pulse)));
  assert(resumed.stable(restart+uint32_t(std::round(48*pulse))));
  assert(std::fabs(resumed.bpm()-130)<0.002);
 }
 // Pressing Play often stretches the first post-Start interval. That must not
 // yank the displayed BPM for a beat while the follower is reacquiring.
 {
  ClockFollower play;
  double t=1000000, pulse=60000000.0/(120.0*24.0);
  for(int i=0;i<=200;++i){play.tick(uint32_t(std::round(t)));t+=pulse;}
  const float locked=play.displayBpm();
  t+=500000; play.tick(uint32_t(std::round(t)));
  for(int i=1;i<=96;++i){
   t+=(i==1?pulse*2.5:pulse);
   play.tick(uint32_t(std::round(t)));
   assert(play.displayBpm()==locked);
  }
  assert(std::fabs(play.bpm()-120.0)<0.05);
 }
 // Continuous idle clock + Play phase reset (e.g. 9ms gap across 0xFA plus
 // startup jitter on the next pulse) must not perturb used or shown BPM.
 for (double phaseGap : {4000.0, 9000.0, 15000.0, 30000.0}) {
  ClockFollower continuous;
  double t=1000000, pulse=60000000.0/(120.0*24.0);
  for(int i=0;i<=200;++i){continuous.tick(uint32_t(std::round(t)));t+=pulse;}
  const float lockedDisplay=continuous.displayBpm();
  const float lockedBpm=continuous.bpm();
  continuous.onTransportBoundary();
  t += phaseGap; // mid-cycle phase reset on 0xFA
  continuous.tick(uint32_t(std::round(t)));
  t += pulse * 1.3; // startup jitter on first post-Start interval
  continuous.tick(uint32_t(std::round(t)));
  for(int i=0;i<60;++i){
   t+=pulse;
   continuous.tick(uint32_t(std::round(t)));
   assert(continuous.displayBpm()==lockedDisplay);
   assert(std::fabs(continuous.bpm()-lockedBpm)<0.01);
  }
 }
 // Same-ISR FIFO batches (gap 0) must be ignored without wiping tempo.
 {
  ClockFollower batch;
  double t=1000000, pulse=60000000.0/(120.0*24.0);
  for(int i=0;i<=200;++i){batch.tick(uint32_t(std::round(t)));t+=pulse;}
  const float locked=batch.displayBpm();
  const uint32_t same=uint32_t(std::round(t));
  assert(!batch.tick(same)); assert(!batch.tick(same));
  for(int i=0;i<48;++i){t+=pulse;batch.tick(uint32_t(std::round(t)));assert(batch.displayBpm()==locked);}
 }
 // Lock hysteresis ignores an isolated 4ms receive timestamp disturbance.
 ClockFollower locked;
 const double pulse130=60000000.0/(130*24);
 for(int i=0;i<=96;++i)locked.tick(1000000+uint32_t(std::round(i*pulse130)));
 for(int i=97;i<170;++i){
  uint32_t t=1000000+uint32_t(std::round(i*pulse130))+(i==102?4000:0);
  locked.tick(t);assert(locked.stable(t));
 }
 // Discontinuity recovery must also permit real large tempo changes rather
 // than rejecting every subsequent pulse against the retained old period.
 for(double target : {40.0,300.0}){
  ClockFollower changed;double t=1000000;
  for(int i=0;i<97;++i){changed.tick(uint32_t(std::round(t)));t+=60000000.0/(130*24);}
  for(int i=0;i<96;++i){t+=60000000.0/(target*24);changed.tick(uint32_t(std::round(t)));}
  assert(std::fabs(changed.bpm()-target)<0.01);
  assert(changed.stable(uint32_t(std::round(t))));
 }
}
'''.replace('#include <cassert>', '#include <cassert>\n#include <initializer_list>'))

    (tmp / 'Arduino.h').write_text(r'''
#pragma once
#include <cstdint>
#include <cstddef>
#include <deque>
#define DMAMEM
#define IRQ_LPUART5 5
inline void (*_VectorsRam[32])() = {};
inline uint32_t now=0;
inline uint32_t micros(){return now;}
inline void attachInterruptVector(int irq,void(*fn)()){_VectorsRam[irq+16]=fn;}
inline int priority=0;
#define NVIC_SET_PRIORITY(irq,p) (priority=(p))
struct SerialMock {
 std::deque<int> rx;
 void begin(long);
 int available(){return rx.size();}
 int read(){int v=rx.front();rx.pop_front();return v;}
 size_t write(uint8_t){return 1;}
};
inline SerialMock Serial8;
inline int coreCalls=0;
inline void coreHandler(){++coreCalls;}
inline void SerialMock::begin(long baud){if(baud!=31250) __builtin_abort();_VectorsRam[21]=coreHandler;}
''')
    run(tmp, 'serial', r'''
#include "src/toern_midi_serial.h"
#include <cassert>
int main(){
 toern_midi::TimestampedSerial port;
 port.begin(31250); assert(priority==32);
 Serial8.rx={0x90,60,100,0xf8}; now=20000; _VectorsRam[21]();
 now=40000; Serial8.rx={0xf8}; _VectorsRam[21]();
 now=900000; // parser stalls do not alter captured receive times
 assert(coreCalls==2 && port.available()==5);
 for(int v:{0x90,60,100,0xf8}){assert(port.read()==v);assert(toern_midi::parsedByteUs==20000);}
 assert(port.read()==0xf8 && toern_midi::parsedByteUs==40000);
 assert(toern_midi::maxQueueAgeUs==880000);
 assert(port.read()==-1);
 // Queue wrap, full detection and recovery preserve unread bytes in order.
 for(int pass=0;pass<3;++pass){
   for(int i=0;i<3125;++i)Serial8.rx.push_back(i&127);
   _VectorsRam[21](); assert(port.available()==3125 && !toern_midi::rxOverruns);
   for(int i=0;i<3125;++i)assert(port.read()==(i&127));
 }
 for(int i=0;i<4100;++i)Serial8.rx.push_back(i&127);
 Serial8.rx.push_back(0xfc); _VectorsRam[21]();
 assert(port.available()==4095 && toern_midi::rxOverruns==6);
 bool stop=false;assert(toern_midi::recoverRx(stop)&&stop&&!port.available());
 assert(!toern_midi::recoverRx(stop));
 port.begin(31250); Serial8.rx={0xfa,0xf8}; _VectorsRam[21]();
 assert(toern_midi::startsReceived==1&&port.read()==0xfa);
 assert(port.read()==0xf8 && coreCalls==7);
}
''')

    handlers = '\n'.join(function(midi, n) for n in [
        'markExternalOne', 'serviceMidiTransportStart', 'myClock',
        'cancelMidiTransportStart', 'handleStop', 'armExternalTransport',
        'handleStart', 'handleContinue',
        'configureMidiClockSend', 'updateMidiClockOutput', 'midiTransportStartPending',
        'checkMidi', 'serviceMidiTransportUi'])
    ui = '\n'.join(function(sketch, n) for n in ['syncBpmEncoderPositions','updateBPM',
        'triggerExternalOneBlink','updateExternalOneBlink'])
    ui += '\n' + function(sample, 'sdIoYieldWithMidi')
    run(tmp, 'handlers', r'''
#include "src/toern_midi_clock.h"
#include <cassert>
#include <cmath>
#include <algorithm>
#include <cstdint>
#include <vector>
using std::isfinite;
#define FLASHMEM
#define BPM_MIN 40
#define BPM_MAX 300
namespace toern_audio {constexpr int kTimerPriority=224;}
namespace toern_midi {
 unsigned startsHandled=0,continuesHandled=0,parsedByteUs=0,lastStartRxUs=0,lastStartHandledUs=0;
 unsigned firstStartClockUs=0,firstStartStepUs=0,transportStarts=0;
 bool lost=false;
 bool recoverRx(bool &stop){stop=lost;lost=false;return stop;}
}
namespace midi {enum {Start=0xfa,Continue=0xfb,Clock=0xf8,Stop=0xfc,NoteOn=0x90,NoteOff=0x80,
 PitchBend=0xe0,SongPosition=0xf2,TimeCodeQuarterFrame=0xf1};}
template<class T> T constrain(T x,T lo,T hi){return std::max(lo,std::min(x,hi));}
unsigned encoderWrites=0;
struct Knob{void writeCounter(int32_t){} void writeRGBCode(uint32_t){++encoderWrites;}} Encoder[4];
struct Mode{unsigned pos[4]={};} bpmMode,draw,singleMode;
Mode *currentMode=&bpmMode;
struct {float bpm=100;} SMP;
struct {unsigned page=1,edit=1;} GLOB;
uint32_t now=1000000;
uint32_t micros(){return now;} uint32_t millis(){return now/1000;}
struct IntervalTimer{
 double interval=0; int starts=0,updates=0;
 bool active=false;
 void begin(void(*)(),double us){interval=us;++starts;active=true;}
 void end(){active=false;} void update(double us){interval=us;++updates;} void priority(int){}
} playTimer,fillTimer,midiClockTimer;
void checkMidi();void handleStart();void myClock(unsigned long);
struct{void write(uint8_t){}}Serial8;
constexpr int MIDI_CHANNEL_OMNI=0;
uint32_t analogClockLastUs=0;
struct MidiMock {
 int resets=0;void begin(int){++resets;} void turnThruOff(){}
 std::vector<int> messages;unsigned at=0;int type=0;
 uint32_t perReadUs=0;bool reenter=false;
 void sendRealTime(int){}
 bool read(){
  if(reenter){reenter=false;auto before=at;checkMidi();assert(at==before);}
  if(at==messages.size())return false;
  type=messages[at++];now+=perReadUs;toern_midi::parsedByteUs=now;
  if(type==midi::Start)handleStart();
  if(type==midi::Clock)myClock(now);
  return true;
 }
 int getType(){return type;}int getData1(){return 0;}int getData2(){return 0;}int getChannel(){return 1;}
} MIDI;
bool isNowPlaying=false,pendingStartOnBar=false,touchyEnabled=false;
bool toernAppPausesSequencer(){return touchyEnabled;}
bool pendingPauseAutoSave=true,pendingPauseAudioCleanup=true,pendingPauseUIUpdate=true;
bool MIDI_CLOCK_SEND=false,MIDI_TRANSPORT_RECEIVE=true,MIDI_TRANSPORT_SEND=false;
bool SMP_PATTERN_MODE=false,analogExtClock=false,pulseClockEnabled=false;
bool midiStartOnClock=false,midiFollowerLockNotified=false,midiFollowerExitPending=false,menuEnteredFromSingleMode=false;
bool pendingMidiStartAfterTick=false,pendingMasterStartOnNextClock=false;
bool fillHasTriggered=false,fillRunning=false;
int patternMode=0,pendingPage=0,currentMenuPage=0,clockMode=0;
unsigned beat=1,maxX=16,pulseCount=0,playStartTime=0;
unsigned fillSubTick=0,fillStartSubTick=0,fillTriggerStep=0,fillTriggerRow=0;
unsigned fillActiveChannel=0,fillActiveVelocity=0,fillActiveRow=0;
constexpr uint8_t NOTE_MIDI_PITCH_NONE=255;
uint8_t fillActiveMidiPitch=NOTE_MIDI_PITCH_NONE;
constexpr uint8_t clocksPerStep=6;
uint8_t midiClockTicks=0,externalStepWithinPage=0;
uint16_t midiClockTickCounter=0;
uint32_t lastMidiClockUs=0,transportStartDelayUntil=0,midiNextClockMicros=0;
const uint32_t NO_CLOCK_TIMEOUT_US=2000000;
float midiClockSendBPM=0;
double midiClockIntervalUs=0,playNoteInterval=0;
volatile uint32_t sequencerRecordStepStartedUs=0;
toern_midi::ClockFollower midiFollower;
unsigned recvDelay=17000,notes=0;
unsigned modeSwitches=0;
unsigned sdYields=0;
void sdIoYield(){++sdYields;}
bool armFillOnFirst=false,externalOneBlinkRequested=false,externalOneBlinkActive=false;
unsigned long externalOneBlinkUntil=0;
constexpr int EXTERNAL_ONE_ENCODER_INDEX=2;
unsigned long effectiveTransportRecvDelayMs(){return recvDelay/1000;}
void triggerExternalOneBlink(); void pulseOnParsedTransportStart(){} void pulseClockMidiTick(){} void pulseClockOnTransportStart(){}
void resetTouchFills(){} void deleteActiveCopy(){} void logMidiRxSimple(const char*){}
void analogClockCatchIfHigh(){} void midiClockTick(){}
void switchMode(Mode*m){++modeSwitches;currentMode=m;} void drawBPMScreen(){}
void playNote(){assert(!playTimer.active&&!fillTimer.active);++notes;sequencerRecordStepStartedUs=now;if(armFillOnFirst)fillRunning=true;}
void playFillNote(){}
void logMidiRxNoteOff(int,int,int){} void logMidiRxPitchBend(int,int){}
void logMidiRxSongPosition(int){} void handleNoteOff(int,int,int){}
void applyExternalFastFilter(int){} void handleSongPosition(int){}
void handleTimeCodeQuarterFrame(int){}
void cancelAnalogSync(){}
void applyStereoChannelRouting(){}
void cancelMidiTransportStart();
void updateMidiClockOutput();
void pause(bool){cancelMidiTransportStart();isNowPlaying=false;}
/* FIRMWARE_HANDLERS */
/* UI_FUNCTIONS */
int main(){
 // Start arms; first subsequent clock establishes the delayed first step.
 handleStart();assert(midiStartOnClock&&!isNowPlaying);
 assert(!pendingPauseAutoSave&&!pendingPauseAudioCleanup&&midiTransportStartPending());
 now+=9000;myClock(now);assert(!midiStartOnClock&&!isNowPlaying);
 serviceMidiTransportStart();assert(notes==0);
 now+=recvDelay;serviceMidiTransportStart();assert(notes==1&&isNowPlaying);
 assert(!midiTransportStartPending());
 assert(std::fabs(playTimer.interval-fillTimer.interval*4)<1);
 // Stop is honored immediately, including before a pending delayed start.
 handleStop();assert(!isNowPlaying);
 handleStart();now+=20000;myClock(now);handleStop();now+=recvDelay;
 serviceMidiTransportStart();assert(notes==1&&!midiStartOnClock&&!pendingStartOnBar);
 // Every clock can adjust playback while display BPM remains fractional.
 midiFollower.reset();midiClockTicks=0;
 const double period=60000000.0/(110.10*24.0);
 for(int i=0;i<49;++i){now=2000000+uint32_t(std::round(i*period));myClock(now);}
 assert(std::fabs(SMP.bpm-110.10)<0.002);
 assert(std::fabs(playNoteInterval-60000000.0/(110.10*4))<2);
 assert(std::fabs(playTimer.interval-fillTimer.interval*4)<1);
 // INT NOTE-only must ignore external clock despite CLOCK_SEND being false.
 clockMode=1;SMP.bpm=123.45f;now+=20000;myClock(now);assert(SMP.bpm==123.45f);
 // Knobs edit tenths; clock following and storage remain fractional.
 syncBpmEncoderPositions();assert(bpmMode.pos[3]==123&&bpmMode.pos[0]==5);
 currentMode=&bpmMode;bpmMode.pos[3]=110;bpmMode.pos[0]=1;MIDI_CLOCK_SEND=true;
 updateBPM();assert(std::fabs(SMP.bpm-110.10)<0.0001);
 assert(std::fabs(midiClockIntervalUs-60000000.0/(110.10*24))<0.01);
 assert(std::fabs(playTimer.interval-fillTimer.interval*4)<1);
 // Fine editing at the upper bound clamps both stored and logical values.
 bpmMode.pos[3]=300;bpmMode.pos[0]=9;updateBPM();
 assert(SMP.bpm==300&&bpmMode.pos[0]==0);
 // Respect GET=off for both currently playing and armed transport.
 MIDI_TRANSPORT_RECEIVE=false;isNowPlaying=true;handleStop();assert(isNowPlaying);
 // Idle UI and transport callbacks must not touch the I2C bus.
 MIDI_TRANSPORT_RECEIVE=true;MIDI_CLOCK_SEND=false;clockMode=0;
 isNowPlaying=false;encoderWrites=0;handleStart();
 assert(encoderWrites==0);updateExternalOneBlink();assert(encoderWrites==0);
 cancelMidiTransportStart();now+=1000;triggerExternalOneBlink();
 updateExternalOneBlink();assert(encoderWrites==1);
 now+=200000;updateExternalOneBlink();assert(encoderWrites==2);
 // A due start fires during the burst, before all Note Off callbacks drain.
 cancelMidiTransportStart();midiFollower.reset();midiFollowerLockNotified=false;
 midiFollowerExitPending=false;currentMode=&bpmMode;notes=0;recvDelay=0;
 armFillOnFirst=true;MIDI.messages={midi::Start,midi::Clock};
 for(int i=0;i<60;++i)MIDI.messages.push_back(midi::NoteOff);
 MIDI.at=0;MIDI.perReadUs=1000;MIDI.reenter=true;
 const uint32_t pumpAt=now;sdIoYieldWithMidi();assert(sdYields==1);
 assert(notes==1&&toern_midi::firstStartStepUs==pumpAt+2000);
 assert(fillRunning); // first-step fills survived transport initialization
 // Lock acquisition only requests UI work, even from an SD MIDI pump.
 modeSwitches=0;const uint32_t clocksAt=now;
 for(int i=1;i<=48;++i){now=clocksAt+uint32_t(std::round(i*60000000.0/(130*24)));myClock(now);}
 assert(midiFollowerExitPending&&modeSwitches==0&&currentMode==&bpmMode);
 midiStartOnClock=true;serviceMidiTransportUi();assert(modeSwitches==0);
 midiStartOnClock=false;serviceMidiTransportUi();assert(modeSwitches==1);
 // Switching to direct TOUCHY playback cancels every armed transport flag.
 touchyEnabled=true;midiStartOnClock=true;pendingStartOnBar=true;
 transportStartDelayUntil=now+1000;serviceMidiTransportStart();
 assert(!midiTransportStartPending());
 // Continue (0xFB) resumes playback on the next F8 without resetting beat to 1,
 // and is a no-op if already playing.
 touchyEnabled=false;MIDI_TRANSPORT_RECEIVE=true;clockMode=0;
 isNowPlaying=false;SMP_PATTERN_MODE=false;recvDelay=0;notes=0;
 beat=9;GLOB.page=1;
 handleContinue();assert(midiStartOnClock&&beat==9&&!isNowPlaying);
 now+=20000;myClock(now);serviceMidiTransportStart();
 assert(isNowPlaying&&notes==1&&beat==9);
 // Already playing: Continue must not stop or re-arm playback.
 handleContinue();assert(isNowPlaying&&!midiStartOnClock);
 MIDI.messages.assign(100,midi::NoteOn);MIDI.at=0;checkMidi();assert(MIDI.at==64);
 toern_midi::lost=true;checkMidi();assert(!isNowPlaying && MIDI.resets==1);
 analogClockLastUs=lastMidiClockUs=0xfffffff0u;now=32;checkMidi();assert(analogClockLastUs && lastMidiClockUs);
 now+=3000000;checkMidi();assert(!analogClockLastUs&&!lastMidiClockUs);
}
'''.replace('/* FIRMWARE_HANDLERS */', handlers).replace('/* UI_FUNCTIONS */', ui))
print('PASS: acquisition, fractional tempo, jitter, phase correction, rollover, UART queue, transport and timer integration.')
