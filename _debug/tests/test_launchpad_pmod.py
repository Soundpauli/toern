"""Run actual Launchpad page/mute bridges with live external-fader levels."""
from pathlib import Path
import subprocess,sys,tempfile
root=Path(__file__).resolve().parents[2]/'platformio'
src=(root/'toern.ino').read_text()+(root/'toern_app_controller.ino').read_text()
def function(signature):
    start=src.index(signature);end=src.index('{',start)+1;depth=1
    while depth:
        depth+=(src[end]=='{')-(src[end]=='}');end+=1
    return src[start:end]
parts='\n'.join(function(s) for s in ['static const toern_grid::TurnBindings &gridTurnsForMode()', 'static bool ctrlPageActive() {', 'static bool gridGainOwnsPage(', 'int ctrlPageEncoder() {','void syncCtrlPageEncoder(unsigned page) {','static inline bool pageMixActive() {','bool getMuteState(int channel) {','FLASHMEM bool getMuteStateForUI(int channel) {','FLASHMEM void setMuteState(int channel, bool muted) {','void appControllerSetMuted(unsigned ch, bool muted) {','void appControllerSetEditPage(unsigned page) {','void appControllerToggleMuteAll() {'])
code=r'''
#include <cassert>
#include <algorithm>
#include <cstdint>
#include "src/toern_grid_defaults.h"
#define FLASHMEM
namespace toern_audio {struct StateGuard {}; }
bool controllerMuteAllLatched=false;
bool appControllerMuteAllActive(){return controllerMuteAllLatched;}
void subpatternRememberPageMute(unsigned,int,bool){}
void showPageSelectionOverlay(){}
void applyMutesAfterPMODSwitch(){}
void silenceAllVoicesForFullMute(){}
using std::max;
template<class T>T constrain(T v,T a,T b){return std::clamp(v,a,b);}
constexpr int maxY=16,maxPages=16,DEFAULT_CHANNEL_VOLUME=10;
bool childLockEnabled=false,patternGlobalMix=false,SMP_PATTERN_MODE=true,isNowPlaying=false,voiceMode=false,songModeActive=false;
int patternMode=1,editpage=1,recMode=1,inputMonitoringState=0;unsigned maxX=32,beat=1,beatForUI=1,pendingPage=0;
struct {unsigned edit=1,page=1,x=1,y=2,currentChannel=1;} GLOB;
struct Mode {unsigned pos[4]={};} draw,singleMode;Mode *currentMode=&draw;
struct {int counter=0;void writeCounter(int value){counter=value;}void writeMax(int){}} Encoder[4];
namespace toern_grid { const Config &activeConfig() { return defaults; } }
bool globalMutes[16]={},pageMutes[16][16]={};
struct {unsigned channelVol[16]={};unsigned mute[16]={};bool globalMutes[16]={},pageMutes[16][16]={};} SMP;
uint8_t lastChannelVolBeforeMute[16]={},voiceEditPage[16]={};
bool exttouch=true,neoSliderInMuteDz[4]={true,true,true,true},neoSliderControllerOverride[4]={};
int neoSliderLastVol[4]={7,0,0,0},neoSliderLedVolWanted[4]={};
float neoSliderVelScale[4]={7.0f/16,0,0,0},neoSliderLastVelNorm[4]={1,1,1,1};
int ampWrites=0,gainWrites=0,stops=0;
bool appPerformanceActive(){return false;}bool appPerformanceMuted(int){return false;}void appPerformanceSetMute(int,bool){}
bool isChildVoiceMuted(int){return false;}void stopMutedVoiceAudio(int){stops++;}
bool isNeoSliderControlledChannel(int ch){return exttouch&&ch>=1&&ch<=4;}
bool appControllerSliderOwnsChannel(unsigned ch){return isNeoSliderControlledChannel(ch)&&!neoSliderInMuteDz[ch-1];}
void applyPlayAmplitude(int,float){ampWrites++;}void applyVoiceAmpGainFromVol(int,int){gainWrites++;}
int effectivePageCount(){return 8;}int encoderPageMax(){return 8;}
void voiceCuePage(int,int){}void appControllerStateChanged(){}
PARTS
int main(){
 SMP.channelVol[1]=7;lastChannelVolBeforeMute[1]=7;
 appControllerSetMuted(1,true);
 assert(pageMutes[0][1]&&neoSliderLastVol[0]==7&&neoSliderVelScale[0]==7.0f/16&&SMP.channelVol[1]==7);
 assert(ampWrites==0&&gainWrites==0);
 Encoder[1].counter=7;
 appControllerSetEditPage(4);
 assert(Encoder[2].counter==4&&Encoder[1].counter==7);
 assert(pageMutes[0][1]&&!pageMutes[3][1]); // old page must not be overwritten
 assert(!getMuteState(1)&&neoSliderVelScale[0]==7.0f/16);
 appControllerSetMuted(1,true);appControllerSetEditPage(1);
 assert(pageMutes[0][1]&&pageMutes[3][1]);
 appControllerSetMuted(1,false);assert(!pageMutes[0][1]&&pageMutes[3][1]&&SMP.channelVol[1]==7);
 // With NEXT, editing B4 must never store A1's playback mute into another page.
 patternMode=3;isNowPlaying=true;GLOB.page=1;appControllerSetEditPage(4);
 assert(!getMuteState(1)&&getMuteStateForUI(1));
 int priorStops=stops;appControllerSetMuted(1,false);appControllerSetMuted(1,true);
 assert(stops==priorStops&&!pageMutes[0][1]&&pageMutes[3][1]&&neoSliderVelScale[0]==7.0f/16);
 // GLOB shares playback and UI gates without editing the PAGE maps or fader gain.
 patternGlobalMix=true;
 for(int mode:{1,2,3}){
  patternMode=mode;GLOB.edit=4;GLOB.page=1;
  assert(!getMuteState(1)&&!getMuteStateForUI(1));
  appControllerSetMuted(1,true);GLOB.edit=GLOB.page=2;
  assert(getMuteState(1)&&getMuteStateForUI(1)&&globalMutes[1]);
  appControllerSetMuted(1,false);GLOB.edit=4;GLOB.page=1;
  assert(!getMuteState(1)&&!getMuteStateForUI(1)&&SMP.channelVol[1]==7);
  assert(!pageMutes[0][1]&&!pageMutes[1][1]&&pageMutes[3][1]);
 }
 patternGlobalMix=false;assert(!getMuteState(1)&&getMuteStateForUI(1));
 // PMOD mute is independent of a live mid-travel fader's gain.
 neoSliderInMuteDz[0]=false;appControllerSetMuted(1,false);assert(!pageMutes[3][1]&&SMP.channelVol[1]==7);
 // Outside PMOD, existing physical-fader priority is retained.
 SMP_PATTERN_MODE=false;globalMutes[1]=false;appControllerSetMuted(1,true);assert(!globalMutes[1]);
 // Temporary mute-all gates playback without overwriting page data.
 auto savedA=pageMutes[0][1],savedB=pageMutes[3][1];
 appControllerToggleMuteAll();assert(getMuteState(1)&&getMuteStateForUI(1));
 assert(pageMutes[0][1]==savedA&&pageMutes[3][1]==savedB);
 appControllerToggleMuteAll();assert(!appControllerMuteAllActive());
 assert(pageMutes[0][1]==savedA&&pageMutes[3][1]==savedB);
 // No-fader PMOD also retains the live volume rather than an old mute snapshot.
 SMP_PATTERN_MODE=true;exttouch=false;SMP.channelVol[1]=11;lastChannelVolBeforeMute[1]=2;
 appControllerSetMuted(1,true);appControllerSetMuted(1,false);assert(SMP.channelVol[1]==11);
}
'''.replace('PARTS',parts)
with tempfile.TemporaryDirectory(prefix='toern-lp-pmod-') as tmp:
    cpp=Path(tmp)/'test.cpp';exe=Path(tmp)/'test';cpp.write_text(code)
    cmd=['c++','-std=c++17','-fsanitize=address,undefined','-I',str(root)]
    if sys.platform=='darwin':cmd+=['-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
    subprocess.run(cmd+[str(cpp),'-o',str(exe)],check=True);subprocess.run([str(exe)],check=True)
print('PASS: PMOD/NEXT page mutes preserve live fader gain, outgoing maps, and no-fader levels.')
