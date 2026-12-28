"""Compile real pulse output code with a four-channel PIT and GPIO edge recorder."""
from pathlib import Path
import subprocess
import sys
import tempfile

root=(Path(__file__).resolve().parents[2] / 'platformio')
source=(root/'toern_midi.ino').read_text()
shared=source[source.index('static inline uint8_t pulseIdleLevel()'):source.index('static uint8_t sidechainVoice =')]
# Substitute only the ARM status-register read for the host stub.
shared=shared.replace('__asm__ volatile("mrs %0, primask" : "=r"(primask_) :: "memory");', 'primask_ = __get_PRIMASK();')
a=source.index('void sidechainOnVoice(uint8_t ch) {')
trigger=source[a:source.index('static uint8_t analogClockInPpqn()',a)]
a=source.index('void setPulseClockPolarityPositive(bool positive) {')
polarity=source[a:source.index('void togglePulseClockPolarity()',a)]
control=source[source.index('void pulseClockMidiTick()'):source.index('bool getPulseClockEnabled()')]
control+=source[source.index('void setPulseClockRateSel('):source.index('void loadPulseClockFromEEPROM()')]
control+=source[source.index('void midiClockTick()'):source.index('static inline void configureMidiClockSend(')]
sketch=(root/'toern.ino').read_text()
a=sketch.index('void triggerSamplerVoice(int ch, int pitch, int vel, bool retrigger, bool sendSidechain) {')
sampler=sketch[a:sketch.index('// Restore amp gains',a)]
harness=r'''
#include <cstdint>
#include "toern_channel_routing.h"
#include <climits>
#include <cassert>
#include <vector>
#include <cmath>
#include <algorithm>
#define LOW 0
#define HIGH 1
#define OUTPUT 1
#define PULSE_CLOCK_PIN 37
#define SIDECHAIN_OUT_PIN 28
namespace toern_audio {constexpr uint8_t kTimerPriority=224; struct StateGuard {}; }
uint32_t nowUs=0,mask=0;
uint32_t micros(){return nowUs;}
uint32_t __get_PRIMASK(){return mask;}
void __disable_irq(){mask=1;}
void __enable_irq(){mask=0;}
struct Edge{int pin,level;uint32_t time;};
std::vector<Edge> edges;
int levels[40]={};
void digitalWriteFast(int pin,int level){if(levels[pin]!=level){levels[pin]=level;edges.push_back({pin,level,nowUs});}}
void pinMode(int,int){}
// Three PIT channels already belong to sequencer, fills and MIDI clock.
struct IntervalTimer {
 static inline int used=3;
 bool active=false;void(*callback)()=nullptr;uint32_t deadline=0;
 void priority(uint8_t n){assert(n==224);}
 bool begin(void(*fn)(),uint32_t us){
  if(!active){if(used>=4)return false;active=true;++used;}
  callback=fn;deadline=nowUs+us;return true;
 }
 void end(){if(active){active=false;--used;}}
};
IntervalTimer pulseEndTimer;
bool pulseClockPolarityPositive=true,isNowPlaying=true,pulseClockEnabled=true,pulseClockStopWithPlay=false;
uint16_t pulseClockPhase=0;uint8_t pulseClockPpqnIndex=6;
const uint8_t PULSE_PPQN_TABLE[]={1,2,4,8,12,16,24,32};
constexpr uint8_t PULSE_RATE_SEL_COUNT=9,PULSE_PPQN_COUNT=8;
int normalMode=0,backingTrackMode=1,*currentMode=&normalMode;
int clockMode=1;bool MIDI_CLOCK_SEND=true;
bool analogExtClock=false,MIDI_TRANSPORT_RECEIVE=true;
unsigned effectiveTransportRecvDelayMs(){return 0;}
struct {unsigned writes=0;void write(uint8_t b){assert(b==0xF8);++writes;}} Serial8;
bool toernAppIsExclusive(){return currentMode==&backingTrackMode;}
bool pendingMasterStartOnNextClock=false,pendingMidiStartAfterTick=false;
unsigned long transportStartDelayUntil=0;
unsigned effectiveTransportSendDelayMs(){return 0;}
namespace toern_midi {void setMasterClockGuard(bool){}void sendRealtimeByte(uint8_t b){Serial8.write(b);}}
void updateMidiClockOutput(){}
void setPulseClockEnabled(bool);
void noInterrupts(){__disable_irq();}void interrupts(){__enable_irq();}
uint8_t pulseClockWidthMs=12,sidechainVoice=1;
volatile bool pulseClockPinActive=false,sidechainPinActive=false;
volatile uint32_t pulseClockEndUs=0,sidechainEndUs=0;
void pulseClockSaveToEEPROM(){}
SHARED
TRIGGER
POLARITY
CONTROL
bool on1Published=false,on1QueueStarted=false;uint8_t armedFastVoice=2;
bool fastRecordActive=false,pendingPauseAudioCleanup=true;uint8_t fastRecordChannel=1;
bool sliderControlled=false;
int stereoChannel=0;uint32_t channelOutputRoutes=0xffffffffu;
uint8_t getSidechainVoice(){return sidechainVoice;}

bool sampleReloadBusy=false;
bool noteOnTriggered[17]{};
float sampleTriggerAmp[9]={};
float sampleChannelVolScale(int){return 1.f;}
bool isChannelSampleReloadBusy(unsigned){return sampleReloadBusy;}
float neoSliderVelScale[4]={1,1,1,1},neoSliderLastVelNorm[4]={},detune[9]={};
int noteOns=0,noteOffs=0;
int effectiveNoteVelocity(int n){return n;}
bool isNeoSliderControlledChannel(int ch){return sliderControlled&&ch>=1&&ch<=4;}
void samplerNoteEvent(int,uint8_t,uint8_t,bool on,bool){if(on)++noteOns;else ++noteOffs;}
struct Voice {float rate=1;void snapAmplitude(float){} void setPlaybackRate(float r){rate=r;}void playRaw(int16_t*,unsigned,unsigned){++noteOns;}};
Voice *voices[9]={};
using AudioPlayArrayResmp=Voice;
struct AudioEffectEnvelope {void retrigger(){}}envs[9];
Voice polyVoices[9];
AudioPlayArrayResmp *samplePolyVoices[9][1]{};
AudioEffectEnvelope *samplePolyEnvelopes[9][1]{};
int16_t data[128]{};int16_t *samplePolyData[9]{};
unsigned samplePolyFrames[9]{},samplePolyChannels[9]{};
uint32_t samplePolyNoteOnMs[9][1]{},samplePolyClaimMs[9][1]{};
constexpr unsigned SAMPLE_POLY_ROOT=36;
int allocSamplePolySlot(int){return 0;}
uint32_t millis(){return nowUs/1000;}
void appControllerNoteFlash(unsigned){}

#define constrain(x,lo,hi) std::clamp((x),(lo),(hi))
void triggerSamplerVoice(int ch,int pitch,int vel,bool retrigger,bool sendSidechain=false);
SC_HELPER
SAMPLER
void advance(uint32_t us){
 while(pulseEndTimer.active && (uint32_t)(pulseEndTimer.deadline-nowUs)<=us){
  uint32_t d=pulseEndTimer.deadline-nowUs;nowUs+=d;us-=d;pulseEndTimer.callback();
 }
 nowUs+=us;
}
int rises(int pin){int n=0;for(auto e:edges)if(e.pin==pin&&e.level==HIGH)++n;return n;}
void reset(){pulseEndTimer.end();IntervalTimer::used=3;nowUs=0;mask=0;
 pulseClockPinActive=sidechainPinActive=false;pulseClockPolarityPositive=true;sidechainVoice=1;
 pulseClockEnabled=true;pulseClockStopWithPlay=false;pulseClockPhase=0;
 for(auto &v:levels)v=0;edges.clear();pulseClockWidthMs=12;}
int main(){
 for(int ch=1;ch<=8;++ch){samplePolyVoices[ch][0]=&polyVoices[ch];samplePolyEnvelopes[ch][0]=&envs[ch];samplePolyData[ch]=data;samplePolyFrames[ch]=128;samplePolyChannels[ch]=1;}
 reset();isNowPlaying=true;
 auto route=toern_routing::assignOutput(0xffffffffu,1,toern_routing::SidechainOnly,1);
 assert(toern_routing::outputSide(route,1,1)==toern_routing::SidechainOnly);
 sidechainOnVoice(1);assert(rises(SIDECHAIN_OUT_PIN)==1);advance(12000);
 reset();

 sampleReloadBusy=true;triggerSamplerVoice(1,60,127,true,true);
 assert(noteOns==0&&edges.empty());sampleReloadBusy=false;
 // Painting/audition stays audible, but never pulses J27, even during playback.
 reset();isNowPlaying=false;triggerSamplerVoice(1,60,100,true);
 assert(noteOns==1&&edges.empty()&&!pendingPauseAudioCleanup);
 isNowPlaying=true;triggerSamplerVoice(1,60,100,true);
 assert(noteOns==2&&edges.empty());
 // Only an explicit sequencer/fill hit emits; a later Note Off adds no edge.
 triggerSamplerVoice(1,60,100,true,true);assert(rises(28)==1);
 advance(12000);const auto endEdges=edges.size();
 samplerNoteEvent(1,60,0,false,false);advance(100000);
 assert(rises(28)==1&&edges.size()==endEdges&&noteOffs==1);
 // A zero-volume fader or active recording rejects the hit before sidechain.
 reset();sliderControlled=true;neoSliderVelScale[0]=0;
 triggerSamplerVoice(1,60,100,true,true);assert(edges.empty());
 sliderControlled=false;fastRecordActive=true;
 triggerSamplerVoice(1,60,100,true,true);assert(edges.empty());
 on1Published=true;triggerSamplerVoice(1,60,100,true,true);assert(rises(28)==1);
 on1Published=false;fastRecordActive=false;
 reset();isNowPlaying=false;sidechainOnVoice(1);assert(edges.empty());
 isNowPlaying=true;sidechainOnVoice(2);assert(edges.empty());sidechainOnVoice(1);
 assert(levels[28]==HIGH&&rises(28)==1&&IntervalTimer::used==4);
 advance(11999);assert(levels[28]==HIGH);advance(1);
 assert(levels[28]==LOW&&rises(28)==1&&IntervalTimer::used==3);
 advance(1000000);assert(rises(28)==1); // Expiry is not a second trigger.
 reset();setPulseClockPolarityPositive(false);assert(levels[28]==LOW);
 sidechainOnVoice(1);advance(5000);setPulseClockPolarityPositive(true);advance(7000);
 assert(levels[28]==LOW&&rises(28)==1);
 reset();pulseClockEmit();advance(5000);sidechainOnVoice(1);
 assert(IntervalTimer::used==4);advance(7000);assert(levels[37]==LOW&&levels[28]==HIGH);
 advance(5000);assert(levels[28]==LOW&&IntervalTimer::used==3&&rises(28)==1);
 reset();pulseClockEmit();sidechainOnVoice(1);advance(1000);pulseClockForceIdle();
 assert(levels[37]==LOW&&levels[28]==HIGH&&IntervalTimer::used==4);
 advance(11000);assert(levels[28]==LOW&&rises(28)==1);
 reset();sidechainOnVoice(1);advance(5000);sidechainOnVoice(1);advance(7000);
 assert(levels[28]==HIGH&&rises(28)==1);advance(5000);assert(levels[28]==LOW);
 advance(100000);sidechainOnVoice(1);advance(12000);assert(rises(28)==2);
 reset();nowUs=0xFFFFFF00u;sidechainOnVoice(1);advance(12000);
 assert(levels[28]==LOW&&rises(28)==1);
 reset();IntervalTimer::used=4;sidechainOnVoice(1);
 assert(levels[28]==LOW&&!sidechainPinActive&&!pulseEndTimer.active);
 reset();mask=1;sidechainOnVoice(1);assert(mask==1);advance(12000);assert(mask==1);
 // PQ-O OFF ends an active pulse and never permits a fresh CLK-OUT edge,
 // regardless of transport start, MIDI clock callbacks or sidechain triggers.
 reset();isNowPlaying=true;pulseClockEmit();advance(1000);sidechainOnVoice(1);
 setPulseClockRateSel(0);assert(!pulseClockEnabled&&!pulseClockPinActive&&levels[37]==LOW&&levels[28]==HIGH);
 const int before=rises(37);
 for(int mode:{-1,1})for(bool send:{false,true}) {
  clockMode=mode;MIDI_CLOCK_SEND=send;
  for(unsigned i=0;i<100;++i){pulseClockMidiTick();midiClockTick();pulseClockOnTransportStart();pulseClockEmit();advance(1000);}
 }
 assert(rises(37)==before&&!pulseClockPinActive&&levels[37]==LOW&&levels[28]==LOW);
 // Repeated OFF and inverted polarity hold the idle level, not an active pulse.
 setPulseClockRateSel(0);setPulseClockPolarityPositive(false);
 const auto idleEdges=edges.size();
 for(int i=0;i<20;++i){pulseClockMidiTick();pulseClockOnTransportStart();pulseClockEmit();advance(10000);}
 assert(edges.size()==idleEdges&&levels[37]==HIGH&&!pulseClockPinActive);
 // Enabling restores the existing divider, width, and shared timer behavior.
 setPulseClockRateSel(7);assert(pulseClockEnabled);pulseClockOnTransportStart();
 assert(pulseClockPinActive&&levels[37]==LOW);advance(12000);assert(levels[37]==HIGH);
 // UART clocks drive the GPIO without foreground parsing, even across rollover.
 for(unsigned i=0;i<8;i++){
   reset();clockMode=0;isNowPlaying=false;pulseClockStopWithPlay=true;
   pulseClockPolarityPositive=true;pulseClockEnabled=true;pulseClockPpqnIndex=i;
   nowUs=0xfffff000u;lastDinTickUs=nowUs-20000;
   receiveDinPulse(0xfa,nowUs);
   for(int tick=0;tick<24;tick++){
     receiveDinPulse(0xf8,nowUs);
     if(!tick){isNowPlaying=true;pulseOnParsedTransportStart();}
     advance(20000);
   }
   assert(rises(37)==PULSE_PPQN_TABLE[i]);
   receiveDinPulse(0xfc,nowUs);receiveDinPulse(0xf8,nowUs);
   assert(!levels[37] && !dinEdgePending);
 }
 // Full-range MIDI/sample conversion may request a pitch outside the event byte.
 reset();Voice voice;voices[1]=&voice;samplePolyVoices[1][0]=&voice;
 for(int pitch: {-48,-24,130}){
  triggerSamplerVoice(1,pitch,100,true);
  float expected=powf(2.0f,(pitch-36.0f)/12.0f);
  assert(std::fabs(voice.rate-expected)<expected*0.0001f);
 }
 assert(edges.empty());
 // Each sample can be the silent TRIG voice; every other voice still starts.
 // The saved SC setting must not suppress audio in the three legacy modes.
 for(int mode=0;mode<4;++mode)for(int silent=1;silent<=8;++silent){
  reset();isNowPlaying=true;stereoChannel=mode;sidechainVoice=silent;
  channelOutputRoutes=toern_routing::assignOutput(0xffffffffu,silent,toern_routing::SidechainOnly,silent);
  for(int ch=1;ch<=8;++ch){
   const int beforeSC=noteOns;
   triggerSamplerVoice(ch,60,127,true,true);
   assert(noteOns==beforeSC+((mode==3&&ch==silent)?0:1));
  }
  assert(rises(SIDECHAIN_OUT_PIN)==1);advance(12000);assert(levels[SIDECHAIN_OUT_PIN]==LOW);
 }
}
'''.replace('SHARED',shared).replace('TRIGGER',trigger).replace('POLARITY',polarity).replace('CONTROL',control).replace('SAMPLER',sampler).replace('SC_HELPER',sketch[sketch.index('bool channelSidechainOnly(int ch) {'):sketch.index('FLASHMEM void selectChannelOutputRouting()')])
with tempfile.TemporaryDirectory(prefix='toern-sidechain-') as tmp:
    p=Path(tmp);(p/'pulses.cpp').write_text(harness)
    flags=['-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1'] if sys.platform=='darwin' else []
    subprocess.run(['c++','-std=c++17',*flags,'-I',str(root/'src'),str(p/'pulses.cpp'),'-o',str(p/'pulses')],check=True)
    subprocess.run([str(p/'pulses')],check=True)
print('PASS: previews and Note Off stay quiet; sequencer emits one positive sidechain pulse, independent clock polarity/deadlines, overlap, retrigger, timer capacity and micros wrap.')
