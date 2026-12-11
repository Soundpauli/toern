"""Exercise the background app, real touch routing and nonselecting voice API."""
from pathlib import Path
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[2]
host = (root / 'platformio/toern_apps.ino').read_text()
main = (root / 'platformio/toern.ino').read_text()
def function(source, prefix):
    start = source.index(prefix)
    end = source.index('{', start) + 1
    depth = 1
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[start:end]

dispatch = '\n'.join(function(host, signature) for signature in [
    'bool toernAppClaimsTouch(', 'void toernAppServiceBackground()',
    'FLASHMEM bool toernAppHandleTouches()', 'bool appReadTouch(',
    'bool toernAppCapturePreferences(', 'void toernAppRestorePreferences(',
    'void toernAppPreferencesReady()', 'bool toernAppPreferencesBusy()',
])
voice = '\n'.join([
    function(main, 'static inline int basePitchRowForChannel('),
    function(host, 'int appVoicePitchRow('),
    function(main, 'static void triggerVoiceAudition(int ch, int pitchRow, int auditionVelocity) {'),
    function(host, 'void appTriggerVoice('),
])
reader = (root / 'platformio/toern_touch_input.ino').read_text()
code = r'''
#include "toern_app_api.h"
#include "toern_touch_input.h"
#include <cassert>
#include <string>
#include <vector>
constexpr int SWITCH_1=0,SWITCH_2=1,SWITCH_3=2,SWITCH_4=3,SWITCH_5=4;
constexpr int BUTTON_A=10,BUTTON_B=11,BUTTON_C=12,BUTTON_D=13,LOW=0,touchThreshold=45;
bool exttouch=false,buttons[4]={},playing=true;
bool appExitTouchHeld=true;uint32_t appExitTouchReadyAt=0;
int readings[5]={};
int fastTouchRead(int pin){return readings[pin];}
int digitalReadFast(int){return 1;}
ToernApp *registered=nullptr,*g_registeredApps[1]={};int g_registeredAppCount=0;
Mode stockMode={"DRAW",{},{},{},{}},otherMode={"OTHER",{},{},{},{}};
Mode *currentMode=&stockMode;
ToernApp otherApp={"OTHER","OTHER",UI_CYAN,&otherMode,APP_FLAG_OWN_TOUCH_PADS};
unsigned notes=0,stockNotes=0,exits=0,frames=0;
int lastVoice=-1,lastRow=-1,lastVelocity=-1,defaultVelocity=100;
struct {int currentChannel=2,y=7;} GLOB;
std::vector<std::string> labels;std::vector<int> indicators;
bool toernRegisterApp(ToernApp *app){registered=app;g_registeredApps[0]=app;g_registeredAppCount=1;return true;}
ToernApp *toernActiveApp(){return currentMode==&otherMode?&otherApp:registered&&currentMode==registered->mode?registered:nullptr;}
bool handleTouchFillChord(bool,bool){return false;}
bool appButtonHeld(int enc){return buttons[enc];}
bool appPanelTouchHeld(int){return false;}
int appGetEncoder(int enc){return currentMode->pos[enc];}
void appSetEncoder(int enc,int n){currentMode->pos[enc]=constrain(n,(int)currentMode->minValues[enc],(int)currentMode->maxValues[enc]);}
void appExitToApps(){++exits;currentMode=&stockMode;}
void toernExitCurrentAppToMenu(){appExitToApps();}
void appSyncTouch(int,bool){}
void appClearLeds(){labels.clear();indicators.clear();}
void appDrawText(const char *text,int,int,CRGB){labels.push_back(text);}
void appDrawIndicator(char,char,int enc){indicators.push_back(enc);}
void appShowLeds(){++frames;}
bool isSingleModeChannelAllowed(int ch){return (ch>=1&&ch<=8)||ch==11||ch==13||ch==14;}
bool isChildVoiceDisabled(int){return false;}
void noteUserActivity(){}void onNoteTriggered(int){}
bool isChannelSampleReloadBusy(unsigned){return false;}
int samplePitchForNote(const Note&,int,int row){return row;}
int sampleVoiceOctaveSemis(int){return 0;}
void triggerSamplerVoice(int,int,int,bool){}
int ch11PitchForNote(const Note&,int row){return row;}
void playSound(int,int,int){}
void playSynth(int voice,int row,int velocity,bool persistent){
  assert(!persistent);++notes;lastVoice=voice;lastRow=row;lastVelocity=velocity;
}
READER
DISPATCH
VOICE
#include "apps/4demo/toern_app_4demo.ino"
bool stockHeld[5]={},stockLast4=false;
void tick(){
  toernAppServiceBackground();
  if(!toernAppHandleTouches()){
    for(int p=0;p<5;++p)stockHeld[p]=readDebouncedTouch(p);
    if(stockHeld[3]&&!stockLast4)++stockNotes;
    stockLast4=stockHeld[3];
  }
  assert(GLOB.currentChannel==2&&GLOB.y==7&&playing);
}
void pad(int p,bool held){readings[p]=held?100:0;tick();clockMs+=held?10:30;tick();}
void enter(){currentMode=registered->mode;registered->onEnter();}
void button(int enc,int state=1){uint8_t states[4]={};if(enc>=0)states[enc]=state;registered->onButtons(states);}
void releaseEntry(){button(-1);}
int main(){
  assert(registered==&fourDemoApp&&std::string(registered->menuLabel)=="DEMO-BTN");
  assert(registered->flags&APP_FLAG_BACKGROUND_SERVICE);assert(registered->menuOrder==32767&&std::string(registered->id)=="4DEM");
  assert(registered->flags&APP_FLAG_KEEP_PERFORMANCE);
  assert(!(registered->flags&(APP_FLAG_PAUSE_SEQUENCER|APP_FLAG_EXCLUSIVE_LOOP|APP_FLAG_STAY_HOME)));
  assert(!fourDemoEnabled&&!toernAppClaimsTouch(3));
  assert(!toernAppClaimsTouch(-1)&&!toernAppClaimsTouch(5));
  // OFF preserves normal stock touch 4.
  pad(3,true);assert(stockNotes==1&&notes==0);pad(3,false);
  enter();buttons[3]=true;button(3);assert(exits==0);
  buttons[3]=false;button(3,9);assert(exits==0);releaseEntry();
  // Enabling with a held pad does not synthesize a fresh note.
  pad(3,true);button(2);assert(fourDemoEnabled&&toernAppClaimsTouch(3));
  tick();assert(notes==0);pad(3,false);pad(3,true);
  assert(notes==1&&lastVoice==13&&lastRow==14&&lastVelocity==127);
  for(int n=0;n<10;++n)tick();assert(notes==1);
  registered->onDraw();assert(frames==1);
  assert((labels==std::vector<std::string>{"DEMO-BTN","ON"}));
  assert((indicators==std::vector<int>{3,4}));
  // Exiting leaves ON active on top of the stock editor.
  button(3);assert(exits==1&&toernActiveApp()==nullptr&&fourDemoEnabled);
  tick();assert(notes==1&&!stockHeld[3]&&stockNotes==1);
  pad(3,false);pad(3,true);assert(notes==2&&stockNotes==1);
  pad(3,false);
  for(int p:{0,1,2,4}){
    pad(p,true);assert(stockHeld[p]&&!toernAppClaimsTouch(p));pad(p,false);
  }
  // Background overlay yields to another foreground app and resumes without
  // retriggering a pad already held across the screen transition.
  currentMode=&otherMode;tick();assert(!toernAppClaimsTouch(3));
  pad(3,true);assert(appReadTouch(3)&&notes==2);
  currentMode=&stockMode;tick();assert(notes==2&&!stockHeld[3]);
  pad(3,false);pad(3,true);assert(notes==3);
  // OFF while held must not leak a phantom stock press on exit.
  enter();releaseEntry();button(2);assert(!fourDemoEnabled);
  button(3,2);tick();assert(!stockHeld[3]&&notes==3);
  const auto stockBefore=stockNotes;
  pad(3,false);pad(3,true);assert(stockNotes==stockBefore+1&&notes==3);pad(3,false);
  // Encoder rotation also enables the overlay; existing transport/selection survive.
  enter();releaseEntry();appSetEncoder(2,1);registered->onDraw();assert(fourDemoEnabled);
  button(3);pad(3,true);assert(notes==4);
  appTriggerVoice(0,14,127);appTriggerVoice(15,14,127);assert(notes==4);
  toern_app_preferences::Store saved;
  assert(toernAppCapturePreferences(saved)&&!toernAppCapturePreferences(saved));
  assert(saved.get("4DEM",1,1)&&saved.get("4DEM",1,1)[0]==1);
  fourDemoEnabled=false;toernAppRestorePreferences(saved);toernAppPreferencesReady();
  assert(fourDemoEnabled&&!toernAppPreferencesBusy());clockMs+=50;tick();assert(notes==4);
  pad(3,false);pad(3,true);assert(notes==5);
  toernAppRestorePreferences({});assert(!fourDemoEnabled);

}
'''.replace('READER', reader).replace('DISPATCH', dispatch).replace('VOICE', voice)
with tempfile.TemporaryDirectory() as folder:
    tmp = Path(folder)
    (tmp / 'test.cpp').write_text(code)
    flags = ['-isystem', '/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1'] if sys.platform == 'darwin' else []
    subprocess.run(['c++', '-std=c++17', '-fsanitize=address,undefined', *flags,
                    '-I', str(root / '_debug/tests/fixtures/backing_track'),
                    '-I', str(root / 'platformio'), str(tmp / 'test.cpp'), '-o', str(tmp / 'test')], check=True)
    subprocess.run([str(tmp / 'test')], check=True)
print('PASS: 4Demo background ON/OFF, CH13/C4, stock touch isolation, held-input handover, other-app priority, unchanged selected voice/cursor/transport, indicators and APPS exit.')
