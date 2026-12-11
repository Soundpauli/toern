"""Run the actual analog delay scheduler and direct PPQN sequencer with fake PITs."""
from pathlib import Path
import subprocess,tempfile,sys
root=Path(__file__).resolve().parents[2]/'platformio';source=(root/'toern_midi.ino').read_text()
def function(signature):
 a=source.index(signature);b=source.index('{',a)+1;depth=1
 while depth:
  depth+=(source[b]=='{')-(source[b]=='}');b+=1
 return source[a:b]
code=r'''
#include <cassert>
#include <cstdint>
#include <vector>
#include <algorithm>
#include "toern_analog_sync.h"
namespace toern_audio {constexpr int kTimerPriority=224;}
uint32_t now=1000000;uint32_t micros(){return now;}uint32_t millis(){return now/1000;}
struct IntervalTimer {
 bool active=false,fail=false;uint32_t due=0,period=0;void(*callback)()=nullptr;
 void end(){active=false;}void priority(unsigned p){assert(p==224);}
 bool begin(void(*f)(),uint32_t us){if(fail)return false;active=true;callback=f;period=us;due=now+us;return true;}
}analogSyncTimer,playTimer,fillTimer;
toern_clock::AnalogSyncQueue analogSyncQueue;
uint32_t analogPlaybackPeriodUs=0,analogClockPeriodUs=0;
bool analogInEnabled=true,analogExtClock=true,isNowPlaying=false,pendingStartOnBar=true,touchyEnabled=false,SMP_PATTERN_MODE=false;
bool toernAppPausesSequencer(){return touchyEnabled;}
int8_t transportSendDelayMs=0,transportRcveDelayMs=0;
int clockMode=0,mode=0,backingTrackMode=1,*currentMode=&mode,patternMode=0;
bool toernAppIsExclusive(){return currentMode==&backingTrackMode;}
struct {unsigned page=1,edit=1;}GLOB;
unsigned maxX=32,beat=1;unsigned long playStartTime=0;
bool fillHasTriggered=false,fillRunning=false;
unsigned fillSubTick=0,fillStartSubTick=0,fillTriggerStep=0,fillTriggerRow=0,fillActiveChannel=0,fillActiveVelocity=0,fillActiveRow=0,fillActiveMidiPitch=0;
constexpr unsigned NOTE_MIDI_PITCH_NONE=255,NO_CLOCK_TIMEOUT_US=2000000;
uint8_t analogStepPulse=0,analogFillSubs=0,analogSubstepsLeft=0,ppqn=4;
std::vector<uint32_t> notes;
void playNote(){notes.push_back(now);}void playFillNote(){}
void resetTouchFills(){}void applyStereoChannelRouting(){}void pulseClockOnTransportStart(){}
uint8_t analogClockInPpqn(){return ppqn;}
static void analogDirectPulse();static void analogSyncIsr();
FUNCTIONS
void reset(){analogSyncTimer.end();playTimer.end();fillTimer.end();analogSyncQueue.clear();notes.clear();isNowPlaying=false;pendingStartOnBar=true;analogSubstepsLeft=0;currentMode=&mode;analogInEnabled=true;analogExtClock=true;}
void advance(uint32_t to){
 unsigned guard=0;
 while(true){
  IntervalTimer *next=nullptr;
  for(auto t:{&analogSyncTimer,&playTimer})if(t->active&&int32_t(to-t->due)>=0&&(!next||int32_t(t->due-next->due)<0))next=t;
  if(!next)break;
  assert(++guard<10000);now=next->due;next->due+=next->period;next->callback();
 }
 now=to;
}
int main(){
 for(auto rate:{1,2,4,8,12,16,24,32})for(int delay:{0,1,17,127}){
  reset();now=1000000;ppqn=rate;analogClockPeriodUs=480000/rate;
  transportSendDelayMs=0;transportRcveDelayMs=delay;
  for(unsigned n=0;n<unsigned(rate*4);++n){
   uint32_t edge=1000000+n*analogClockPeriodUs;advance(edge);analogSchedulePulse(now);
   if(n==0&&delay)assert(notes.empty());
  }
  advance(1000000+1920000+uint32_t(delay)*1000-1);
  assert(notes.size()==16);
  for(unsigned n=0;n<16;++n)assert(notes[n]==1000000+uint32_t(delay)*1000+n*120000);
 }
 reset();now=1000000;ppqn=32;analogClockPeriodUs=1000;
 transportSendDelayMs=-127;transportRcveDelayMs=127;
 for(unsigned n=0;n<1000;++n){advance(1000000+n*1000);analogSchedulePulse(now);}
 advance(2254000);assert(analogSyncQueue.empty()); // 254ms offset at max input rate, no queue overflow.
 reset();now=0xffff0000u;ppqn=4;analogClockPeriodUs=120000;transportSendDelayMs=0;transportRcveDelayMs=127;
 analogSchedulePulse(now);advance(uint32_t(0xffff0000u+127000u));assert(notes.size()==1&&notes[0]==uint32_t(0xffff0000u+127000u));
 reset();now=1000000;transportRcveDelayMs=127;analogSchedulePulse(now);
 analogInEnabled=false;advance(now+127000);assert(notes.empty()&&analogSyncQueue.empty()&&!analogSyncTimer.active);
 reset();analogSyncTimer.fail=true;analogSchedulePulse(now);assert(notes.empty()&&analogSyncQueue.empty());analogSyncTimer.fail=false;
 reset();now=1000000;ppqn=4;analogClockPeriodUs=120000;transportRcveDelayMs=127;
 for(unsigned n=0;n<20;++n){advance(1000000+n*120000);if(n==5)transportRcveDelayMs=0;analogSchedulePulse(now);}
 advance(4000000);assert(notes.size()==20);
 for(unsigned n=1;n<notes.size();++n)assert(notes[n]-notes[n-1]>=90000);
 for(auto rate:{1,2,4,8,12,16,24,32}){
  reset();now=1000000;ppqn=rate;analogClockPeriodUs=480000/rate;transportRcveDelayMs=127;
  for(unsigned n=0;n<unsigned(rate*4);++n){advance(1000000+n*analogClockPeriodUs);if(n>=unsigned(rate))transportRcveDelayMs=0;analogSchedulePulse(now);}
  advance(1000000+1920000+200000);assert(notes.size()==16);
  for(unsigned n=1;n<notes.size();++n)assert(notes[n]-notes[n-1]>=60000);
 }
 // Live delay edits slew, no burst/reordering.
}
'''.replace('FUNCTIONS','\n'.join(function(s) for s in ['unsigned long effectiveTransportRecvDelayMs() {','static void analogArmSyncTimer() {','static void analogSyncIsr() {','static void analogSchedulePulse(uint32_t now) {','static void analogPlayWholeStep() {','static void analogSubstepIsr() {','static void analogDirectPulse() {']))
with tempfile.TemporaryDirectory(prefix='toern-analog-sync-') as tmp:
 p=Path(tmp);(p/'test.cpp').write_text(code)
 flags=['-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1'] if sys.platform=='darwin' else []
 subprocess.run(['c++','-std=c++17','-fsanitize=address,undefined',*flags,'-I',str(root/'src'),str(p/'test.cpp'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
print('PASS: analog SYNC delays at all PPQN rates, exact zero-delay timing, low-rate substeps, 254ms/1kHz queue load, rollover, cancellation, timer failure and smooth live edits.')
