"""Run the P-MODE encoder case and page mix against mock hardware."""
from pathlib import Path
import subprocess, sys, tempfile

root = Path(__file__).resolve().parents[2] / 'platformio'
main = (root / 'toern.ino').read_text()
menu = (root / 'toern_menu.ino').read_text()

def section(text, start, end):
    pos = text.index(start)
    return text[pos:text.index(end, pos)]

code = r'''
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <limits>
#define constrain(x,l,h) std::clamp((x),(l),(h))
#define FLASHMEM
namespace toern_audio {struct StateGuard {};}
constexpr int maxPages=16, maxY=16, PARAM_COUNT=6, SAMPLE_TRIG_SLOT=13;
struct Device {unsigned channelVol[16];unsigned mute[16];float param_settings[16][15];} SMP;
struct {unsigned edit=1,page=1;} GLOB;
bool childLockEnabled=false,patternGlobalMix=false,SMP_PATTERN_MODE=true;
bool pageMutes[16][16]={},globalMutes[16]={};
bool songModeActive=false,isNowPlaying=false,muteNext=true,menuFirstEnter=true,pmodeScopeShown=false;
int patternMode=3,ctrlMode=2,drawMode=1,modeChanges=0;
unsigned pendingPage=4;
bool appPerformanceActive(){return false;}
struct Amp {float value=1;void gain(float v){value=v;}} amp[16],*amps[16];
bool sampleVolOnReader[9]={};
float amplitude[9]={};
void applyPlayAmplitude(int ch,float v){if(ch>=0&&ch<=8)amplitude[ch]=v;}
uint8_t lastChannelVolBeforeMute[16]={};
Amp **voices=amps;
float sampleTriggerAmp[9]={};
void applyVoiceAmpGainFromVol(int ch,int vol){amps[ch]->gain(vol/16.f);}
bool isNeoSliderControlledChannel(int){return false;}
float playAmpForVoice(int){return 1;}
struct Mode {unsigned pos[4]={};} draw,singleMode,menu;
Mode *currentMode=&menu;
struct {int lo=-1,hi=-1,value=-1;void writeCounter(int v){value=v;}
  void writeMin(int v){lo=v;}void writeMax(int v){hi=v;}} Encoder[4];
int saved[60]={};
void saveSingleModeToEEPROM(int key,int value){saved[key]=value;}
void unmuteAllChannels(){++modeChanges;}
int muteRefreshes=0;
void applyMutesAfterPMODSwitch(){++muteRefreshes;}
void updateLastPage(){}
void syncCtrlPageEncoderMax(){}
int ctrlPageEncoder(){return 2;}
void redrawMain(int){SMP_PATTERN_MODE=patternMode!=-1;}
''' + section(main, 'static inline bool isVolumeVoiceChannel(int ch) {', '#define SS_NEOPIXEL_BASE') + \
    'bool getMuteState(int ch){return pageMixActive()?pageMutes[(patternMode==3?GLOB.page:GLOB.edit)-1][ch]:globalMutes[ch];}' \
    'bool getMuteStateForUI(int ch){return pageMixActive()?pageMutes[GLOB.edit-1][ch]:globalMutes[ch];}' \
    'void setMuteState(int ch,bool muted){if(pageMixActive())pageMutes[GLOB.edit-1][ch]=muted;else globalMutes[ch]=muted;}' + \
    section(main, 'static float sampleChannelVolScale(int ch) {', 'static inline uint8_t effectiveNoteVelocity') + \
    section(main, 'static void applyControlVolumeLocked(int ch,int requestedVol,int prevVolume){', 'void samplerNoteEvent(') + \
    section(menu, 'static void saveDrawPreferences() {', 'FLASHMEM bool handleAdditionalFeatureControls') + \
    'void controls(){int setting=9;switch(setting){' + \
    section(menu, 'case 9: { // P-MODE:', 'case 10:') + r'''}}
int main(){
  for(int ch=0;ch<16;++ch){amps[ch]=&amp[ch];SMP.channelVol[ch]=12;}
  SMP.param_settings[1][6]=std::numeric_limits<float>::quiet_NaN();
  SMP.param_settings[1][7]=42;
  SMP.param_settings[1][13]=73;
  controls();
  assert(Encoder[1].lo==0&&Encoder[1].hi==1&&Encoder[1].value==0);
  assert(Encoder[2].value==2&&editVoiceVolume(1)==12);
  syncPatternVolumes();
  editPatternVolume(1,7);editPatternVolume(11,4);
  isNowPlaying=true;GLOB.edit=4;
  assert(editVoiceVolume(1)==12);
  editPatternVolume(1,0);editPatternVolume(11,0);syncPatternVolumes();
  assert(SMP.channelVol[1]==7&&amp[11].value==.25f);
  assert(pageMutes[3][1]&&pageMutes[3][11]&&!pageMutes[0][1]&&!getMuteState(1)&&getMuteStateForUI(1));
  writePatternVolume(1,9,false);
  assert(editVoiceVolume(1)==9&&pageMutes[3][1]&&SMP.channelVol[1]==7);
  writePatternVolume(1,0,false);
  assert(editVoiceVolume(1)==0&&pageMutes[3][1]&&SMP.channelVol[1]==7);
  writePatternVolume(2,0,false);
  assert(editVoiceVolume(2)==0&&!pageMutes[3][2]);
  writePatternVolume(2,12,false);
  GLOB.page=4;syncPatternVolumes();
  assert(amplitude[1]==0&&sampleChannelVolScale(1)==0&&amp[11].value==0);
  assert(getMuteState(1)&&getMuteStateForUI(1));
  Device snapshot=SMP;
  menu.pos[1]=1;controls();
  assert(patternGlobalMix&&saved[21]==7&&saved[3]==0&&pendingPage==4&&modeChanges==0&&muteRefreshes==1);
  editPatternVolume(1,10);editPatternVolume(11,6);
  assert(amplitude[1]==10/16.f&&sampleChannelVolScale(1)==10/16.f&&amp[1].value==1);
  assert(!globalMutes[1]&&!globalMutes[11]&&!getMuteStateForUI(1));
  for(int page=1;page<=16;page++){
    GLOB.edit=GLOB.page=page;syncPatternVolumes();
    assert(editVoiceVolume(1)==10&&SMP.channelVol[11]==6&&editVoiceVolume(2)==12);
  }
  assert(!memcmp(SMP.param_settings,snapshot.param_settings,sizeof(SMP.param_settings)));
  editPatternVolume(11,0);GLOB.edit=GLOB.page=1;syncPatternVolumes();
  assert(amp[11].value==0&&editVoiceVolume(11)==0&&globalMutes[11]&&getMuteStateForUI(11));
  menu.pos[1]=0;controls();syncPatternVolumes();
  assert(!patternGlobalMix&&saved[21]==3&&modeChanges==0&&muteRefreshes==2);
  assert(SMP.channelVol[1]==7&&SMP.channelVol[11]==4);
  assert(pageMutes[3][1]&&pageMutes[3][11]&&!pageMutes[0][11]);
  patternMode=2;songModeActive=true;menuFirstEnter=true;controls();
  assert(patternMode==2&&songModeActive&&Encoder[2].value==1&&pendingPage==4);
  GLOB.page=4;syncPatternVolumes();assert(SMP.channelVol[1]==0);
  menu.pos[2]=2;controls();assert(patternMode==3&&!songModeActive&&pendingPage==4&&saved[3]==3&&!pmodeScopeShown);
  menu.pos[2]=1;controls();assert(patternMode==1&&pendingPage==0&&saved[3]==1);
  for(unsigned p=1;p<=16;p++){GLOB.edit=p;syncPatternVolumes();editPatternVolume(1,p);}
  for(unsigned p=1;p<=16;p++){GLOB.edit=p;syncPatternVolumes();assert(SMP.channelVol[1]==p);}
  assert(SMP.param_settings[1][13]==73);
  menu.pos[2]=0;controls();GLOB.edit=1;syncPatternVolumes();
  assert(!SMP_PATTERN_MODE&&editVoiceVolume(1)==16);
  menu.pos[1]=1;controls();
  assert(!patternGlobalMix&&pmodeScopeShown);
}
'''
with tempfile.TemporaryDirectory() as tmp:
    src = Path(tmp) / 'pmode.cpp'
    src.write_text(code)
    cmd = ['c++', '-std=c++17', '-fsanitize=address,undefined']
    if sys.platform == 'darwin':
        cmd += ['-isystem', '/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
    subprocess.run(cmd + [str(src), '-o', str(src.with_suffix(''))], check=True)
    subprocess.run([str(src.with_suffix(''))], check=True)
print('PASS: P-MODE menu, global and page gain, legacy fallback, NEXT cue, app SONG and OFF.')
