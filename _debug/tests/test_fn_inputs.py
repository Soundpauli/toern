"""Verify FN is a separate input namespace, leaving normal encoders unchanged."""
from pathlib import Path
import subprocess
import tempfile
root=(Path(__file__).resolve().parents[2] / 'platformio')
source=(root/'toern_fn.ino').read_text()
main=(root/'toern.ino').read_text()
source=main[main.index('static int gridFnFastFilterEncoder('):main.index('static bool fnEncoder2Held();')]+source
harness=r'''
#define assert(x) do {if(!(x)) __builtin_trap();}while(false)
using uint8_t=unsigned char;using int8_t=signed char;using int32_t=int;
const int NUM_ENCODERS=4;
struct Mode {int pos[4];};
Mode backingTrackMode={},draw={{2,5,6,7}},menu={{12,13,14,15}},touchyMode={{24,100,0,0}},subpatternMode={},singleMode={},filterMode={},recordMode={},set_Wav={{10,0,80,3}};
Mode *currentMode=&draw;
struct EncoderTurnEvent {int encoder;int delta;bool fn;};
struct {int currentChannel=1;} GLOB;
struct i2cEncoderLibV2 {enum {RINC=8,RDEC=16,RMAX=32,RMIN=64};};
struct Enc {
 int lo=1,hi=16,step=1,counter=2,status=0,writes=0;
 int readStatus(){return status;}
 bool readStatus(int flag){return (status&flag)!=0;}
 void writeCounter(int v){counter=v;writes++;}
} Encoder[4];
const int SWITCH_5=39,touchThreshold=45;
int touched=0,activity=0,calls=0,lastDir=0;
bool fastRecordActive=false,isRecording=false,muteModeActive=false,fnHeld=false,subpatternSelector=false,subpatternsEnabled=true;
bool subpatternReady=false;
void subpatternCancelPreview(){}
namespace toern_grid { struct TurnBindings { int fastFilter; int page=2; }; }
toern_grid::TurnBindings turns{3};
const toern_grid::TurnBindings &gridTurnsForMode() { return turns; }
int filterDelta=0, subpatternPageCalls=0, fnPageTicks=0;
bool turnFastFilter(int delta) { filterDelta+=delta; return true; }
bool fnButtonHeld[NUM_ENCODERS]={};
unsigned int loadedSampleLen[16]={0,256,256};
unsigned long clockMs=100,sampleGateOverlayUntil=0;
int filterPage[16]={},lastChangedEncoder=0,slotCalls=0,releases=0;
bool agenActive=false;int viewToggles=0;
bool appPerformanceActive(){return agenActive;}
void appTogglePerformanceView(){viewToggles++;}
bool pollTouchFillChord(){return false;}
bool sampleGateEnabled(int){return false;}
void setSampleGate(int,bool){}void showFilterPages(int){}
bool subpatternTurn(int){slotCalls++;return true;}
bool subpatternPageTurn(int){subpatternPageCalls++;return true;}
bool subpatternFnRelease(){releases++;return false;}
int fastTouchRead(int){return touched;}
bool readDebouncedTouch(int){return touched>touchThreshold;}
void noteUserActivity(){activity++;}
unsigned long millis(){return clockMs;}
void applyChannelDirection(uint8_t ch,int8_t dir){assert(ch==GLOB.currentChannel);calls++;lastDir=dir;}
''' + 'bool toernAppIsExclusive(){return currentMode==&backingTrackMode;}\nbool toernAppOwnsTouchPads(){return currentMode==&touchyMode;}\n' +source+r'''
int main(){
 currentMode=&backingTrackMode;touched=100;updateFnState();assert(!fnHeld&&!fnReleaseLatch&&!fnReleaseWork);
 agenActive=true;currentMode=&draw;touched=100;updateFnState();assert(viewToggles==0);
 touched=0;updateFnState();assert(viewToggles==1);assert(!fnReleaseLatch&&!fnReleaseWork);finishFnSubpatternRelease(true);
 for(auto &e:Encoder)assert(e.writes==0);
 updateFnState();assert(viewToggles==1);
 touched=100;updateFnState();dispatchFnTurn({0,1,true});touched=0;updateFnState();assert(viewToggles==1);
 touched=100;updateFnState();fnButtonEvent(0,2);touched=0;updateFnState();assert(viewToggles==1);
 agenActive=false;fnReleaseLatch=false;fnReleaseWork=false;fnButtonHeld[0]=false;calls=0;

 // With FN released every raw counter and button event is untouched, in any mode.
 for(auto mode:{&draw,&menu,&subpatternMode}) {
  currentMode=mode; touched=0;updateFnState();
  for(int enc=0;enc<4;enc++) for(int raw=-10;raw<=100;raw++) {
   int value=raw;assert(!handleFnEncoder(enc,value,true));assert(value==raw&&Encoder[enc].writes==0);
  }
  for(int enc=0;enc<4;enc++) for(int physical:{0,1,2,9}) assert(fnButtonEvent(enc,physical)==physical);
 }
 currentMode=&draw;touched=100;updateFnState();
 int value=1;assert(handleFnEncoder(0,value,true));assert(value==2&&calls==0);
 Encoder[0].status=i2cEncoderLibV2::RDEC;value=1;assert(handleFnEncoder(0,value,true));assert(lastDir==-1&&value==2&&draw.pos[0]==2);
 Encoder[0].status=i2cEncoderLibV2::RINC;value=3;assert(handleFnEncoder(0,value,true));assert(lastDir==1&&value==2);
 // Even at the existing limit a rotation status can dispatch FN direction.
 Encoder[0].status=i2cEncoderLibV2::RDEC;value=2;assert(handleFnEncoder(0,value,true));assert(lastDir==-1);
 Encoder[1].status=i2cEncoderLibV2::RINC;value=6;assert(handleFnEncoder(1,value,true));assert(slotCalls==1&&value==5);
 subpatternsEnabled=false;Encoder[1].status=i2cEncoderLibV2::RINC;value=6;assert(handleFnEncoder(1,value,true));assert(slotCalls==1&&value==5);
 subpatternsEnabled=true;
 assert(Encoder[0].lo==1&&Encoder[0].hi==16&&Encoder[0].step==1);
 for(int enc=1;enc<4;enc++){value=42;assert(handleFnEncoder(enc,value,true));assert(value==draw.pos[enc]&&Encoder[enc].counter==draw.pos[enc]);}
 // All four buttons get FN-long=3; releasing FN during the hold never produces 2.
 for(int enc=0;enc<4;enc++) {
  fnHeld=true;assert(fnButtonEvent(enc,2)==3);
  fnHeld=false;assert(fnButtonEvent(enc,2)==3);assert(fnButtonEvent(enc,9)==8);
  assert(fnButtonEvent(enc,2)==2);
  fnHeld=true;assert(fnButtonEvent(enc,1)==4);
 }
 fnHeld=true;int before=calls;
 GLOB.currentChannel=11;value=1;assert(handleFnEncoder(0,value,true));assert(value==2&&calls==before);
 GLOB.currentChannel=3;value=1;assert(handleFnEncoder(0,value,true));assert(value==2&&calls==before);
 GLOB.currentChannel=1;fastRecordActive=true;value=1;assert(handleFnEncoder(0,value,true));assert(value==2&&calls==before);
 fastRecordActive=false;isRecording=true;value=1;assert(handleFnEncoder(0,value,true));assert(value==2&&calls==before);
 isRecording=false;value=1;assert(handleFnEncoder(0,value,false));assert(value==2);
 // Deferred counter writes cannot leak FN movement after the modifier is released.
 fnHeld=false;value=1;assert(handleFnEncoder(0,value,false));assert(value==2);
 value=1;assert(handleFnEncoder(0,value,true));assert(value==2&&Encoder[0].counter==2);
 value=3;assert(!handleFnEncoder(0,value,true));assert(value==3);
 fnHeld=true;
 for(auto mode:{&draw,&menu,&subpatternMode}) {
  currentMode=mode;
  for(int enc=0;enc<4;enc++) {
   Encoder[enc].status=0;value=100;
   assert(handleFnEncoder(enc,value,true));assert(value==mode->pos[enc]);
  }
 }
 currentMode=&draw;touched=100;updateFnState();assert(fnHeld);
 Encoder[1].counter=9;Encoder[1].status=0;draw.pos[1]=5;
 touched=0;updateFnState();
 int leaked=9;
 assert(!fnHeld&&handleFnEncoder(1,leaked,true));
 assert(leaked==5&&Encoder[1].counter==5);
 assert(!finishFnSubpatternRelease(true)&&Encoder[1].counter==5);
 leaked=8;assert(!handleFnEncoder(1,leaked,true)&&leaked==8);
 // FN + E4 moves the filter, leaving the cursor alone even at a limit.
 currentMode=&draw;touched=100;updateFnState();
 Encoder[3].status=0;value=9;filterDelta=0;
 assert(handleFnEncoder(3,value,true)&&value==7&&draw.pos[3]==7&&filterDelta==2);
 Encoder[3].status=i2cEncoderLibV2::RMAX;value=7;
 assert(handleFnEncoder(3,value,true)&&filterDelta==3);
 fnPageTicks=0;Encoder[2].status=i2cEncoderLibV2::RINC;
 for(int i=0;i<4;i++){value=7;assert(handleFnEncoder(2,value,false)&&fnPageTicks==0);}
 value=7;
 assert(handleFnEncoder(2,value,true)&&value==6&&subpatternPageCalls==0&&filterDelta==3);
 assert(fnPageTicks==1);
 Encoder[2].status=i2cEncoderLibV2::RMAX;value=6;
 assert(handleFnEncoder(2,value,true)&&fnPageTicks==2);
 subpatternSelector=true;value=7;
 assert(handleFnEncoder(2,value,true)&&subpatternPageCalls==1&&filterDelta==3&&fnPageTicks==2);
 Encoder[3].status=0;value=8;
 assert(handleFnEncoder(3,value,true)&&value==7&&filterDelta==4);
 subpatternSelector=false;
 touched=0;updateFnState();value=5;
 assert(handleFnEncoder(3,value,true)&&value==7&&filterDelta==4);
 finishFnSubpatternRelease(true);
 value=8;assert(!handleFnEncoder(3,value,true)&&value==8&&filterDelta==4);
 // SINGLE latches release as well, even with no subpattern work pending.
 currentMode=&singleMode;singleMode.pos[3]=6;touched=100;updateFnState();
 fnPageTicks=0;Encoder[2].status=0;value=2;
 assert(handleFnEncoder(2,value,true)&&fnPageTicks==2);
 turns.page=1;value=2;assert(handleFnEncoder(2,value,true)&&fnPageTicks==2);turns.page=2;
 value=5;
 assert(handleFnEncoder(3,value,true)&&value==6&&filterDelta==3);
 touched=0;updateFnState();value=5;
 assert(handleFnEncoder(3,value,true)&&value==6&&filterDelta==3&&!fnReleaseWork);
 finishFnSubpatternRelease(true);
 // Stock grid layout: the filter follows E1; E4 selects sample direction.
 turns.fastFilter=0;
 for(auto mode:{&draw,&singleMode}){
  currentMode=mode;fnHeld=true;
  const int oldFilter=filterDelta;
  assert(dispatchFnTurn({0,2,true}) && filterDelta==oldFilter-2);
  assert(dispatchFnTurn({0,-1,true}) && filterDelta==oldFilter-1);
  assert(dispatchFnTurn({3,-1,true}) && lastDir==-1 && fnDirectionUntil==clockMs+350);
  assert(dispatchFnTurn({3,1,true}) && lastDir==1);
  isRecording=true;assert(!dispatchFnTurn({3,-1,true}));isRecording=false;
 }
 filterDelta=3;
 // The solo overlay shares E4 with the plain random-sample turn.
 currentMode=&subpatternMode;muteModeActive=true;touched=100;updateFnState();
 value=-1;
 assert(handleFnEncoder(3,value,true)&&value==0&&filterDelta==2);
 touched=0;updateFnState();value=1;
 assert(handleFnEncoder(3,value,true)&&value==0&&filterDelta==2);
 finishFnSubpatternRelease(true);muteModeActive=false;
 // Holding FN in SMP must not swap Seek End with the unused physical counter.
 currentMode=&set_Wav;fnHeld=true;
 const int physicalValues[4]={10,80,0,3};
 for(int enc=0;enc<4;enc++) {
  Encoder[enc].counter=physicalValues[enc];Encoder[enc].status=0;
  const int writes=Encoder[enc].writes;value=physicalValues[enc];
  assert(handleFnEncoder(enc,value,true));
  assert(value==physicalValues[enc]&&Encoder[enc].counter==physicalValues[enc]&&Encoder[enc].writes==writes);
 }
 // A blocked seek-end turn restores the actual trim value, including deferred writes.
 value=81;assert(handleFnEncoder(1,value,false)&&value==80);
 fnHeld=false;value=81;assert(handleFnEncoder(1,value,true));
 assert(value==80&&Encoder[1].counter==80&&set_Wav.pos[2]==80&&set_Wav.pos[1]==0);
 value=81;assert(!handleFnEncoder(1,value,true)&&value==81);
 // Any outstanding DRAW release latch must also restore SMP's physical mapping.
 fnReleaseLatch=true;assert(!finishFnSubpatternRelease(true));
 assert(Encoder[1].counter==80&&Encoder[2].counter==0);
 currentMode=&touchyMode;updateFnState();value=25;
 assert(!fnHeld&&!handleFnEncoder(0,value,true)&&fnButtonEvent(0,2)==2);
}
'''
# Range-based initializer lists need this header on host compilers.
harness='#include <initializer_list>\n'+harness
with tempfile.TemporaryDirectory(prefix='toern-fn-') as tmp:
 p=Path(tmp)/'fn.cpp';exe=Path(tmp)/'fn';p.write_text(harness)
 cmd=['c++','-std=c++17'];sdk=Path('/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1')
 if sdk.exists():cmd+=['-isystem',str(sdk)]
 subprocess.run(cmd+[str(p),'-o',str(exe)],check=True)
 subprocess.run([str(exe)],check=True)
print('PASS: normal counters/buttons unchanged, FN 3000 namespace, direction/status dispatch, capture guards and TOUCHY exclusion.')
