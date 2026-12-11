"""Exercise AGEN's app-owned UI and input callbacks against the public app API."""
from pathlib import Path
import subprocess,sys,tempfile
root=Path(__file__).resolve().parents[2]
app=(root/'platformio/apps/agen/toern_app_agen.ino').read_text()
ui=app[app.index('static Mode agenMode'):app.index('static uint8_t agenGenerationRole')]
preferences=app[app.index('static void saveAgenPreferences'):app.index('static void readyAgenPreferences')]
code=r'''
#include "toern_app_api.h"
#include "apps/agen/toern_autogen_roles.h"
#include <cassert>
#include <string>
#include <cstring>
Mode *currentMode=nullptr;
bool autogenAssignmentView=false,active=false,touches[5]={},heldButtons[4]={};
unsigned autogenAssignmentIndex=1;int autogenMenuFocus=2,exits=0,toggles=0;
uint8_t scale=0,density=1,motion=1;
uint8_t autogenMotion(){return motion;}uint8_t autogenScaleChoice(){return scale;}uint8_t autogenDensity(){return density;}
void setAutogenMotion(uint8_t n){motion=n;}void setAutogenScaleChoice(uint8_t n){scale=n;}void setAutogenDensity(uint8_t n){density=n;}
toern_autogen_roles::Assignments assignments;
auto &autogenAssignments=assignments;auto &autogenScaleLevel=scale;auto &autogenDensityLevel=density;auto &autogenMotionLevel=motion;
unsigned autogenAssignmentKind(unsigned ch){return assignments.kind(ch,ch);}
const char *autogenAssignmentLabel(unsigned ch){return toern_autogen_roles::names[autogenAssignmentKind(ch)];}
void setAutogenAssignment(unsigned ch,unsigned kind){assignments.set(ch,kind);}
bool autogenActive(){return active;}
bool playing=false;bool appIsPlaying(){return playing;}
ToernApp *toernActiveApp(){return nullptr;}bool appCanPerform(){return true;}void serviceAutogen(){}
bool toggleAutogen(){++toggles;return active=!active;}
std::string title,value;
void appClearLeds(){}void appShowLeds(){}void appDrawIndicator(char,char,int){}
void appDrawText(const char *text,int,int y,CRGB){(y==10?title:value)=text;}
CRGB appVoiceColor(int){return UI_WHITE;}
void appSetEncoder(int enc,int value){currentMode->pos[enc]=value;}
int appGetEncoder(int enc){return currentMode->pos[enc];}
void appSetEncoderRange(int enc,int low,int high,int value){currentMode->minValues[enc]=low;currentMode->maxValues[enc]=high;appSetEncoder(enc,value);}
bool appReadTouch(int pad){return touches[pad];}void appSyncTouch(int,bool){}
bool appButtonHeld(int enc){return heldButtons[enc];}bool appButtonWas(int,uint8_t){return false;}
void appExitToApps(){++exits;}
UI
PREFERENCES
void button(int enc){uint8_t states[4]={};states[enc]=1;handleAgenButtons(states);}
void release(){uint8_t states[4]={};handleAgenButtons(states);}
int main(){
 currentMode=&agenMode;enterAgenSettings();
 button(3);assert(toggles==0);release();button(3);assert(toggles==1&&active);
 drawAgenSettings();assert(title=="MOVE"&&value=="SOFT");
 appSetEncoder(0,1);drawAgenSettings();assert(title=="SCAL"&&value=="MAJ");
 appSetEncoder(1,2);drawAgenSettings();assert(title=="DENS"&&value=="HIGH");
 appSetEncoder(2,4);drawAgenSettings();assert(title=="MOVE"&&value=="DEEP");
 button(2);release();drawAgenSettings();assert(title=="CH1"&&value=="KICK");
 assert(agenMode.maxValues[0]==11&&agenMode.maxValues[1]==9&&agenMode.maxValues[2]==0);
 appSetEncoder(1,8);drawAgenSettings();assert(value=="VOIC");
 for(unsigned i=1;i<toern_autogen_roles::channelCount;++i){
  appSetEncoder(0,i);drawAgenSettings();
  assert(assignments.automatic(toern_autogen_roles::channels[i])==(i!=1));
  assert(appGetEncoder(1)==(int)autogenAssignmentKind(toern_autogen_roles::channels[i]));
 }
 assert(title=="CH14");
 appSetEncoder(0,0);drawAgenSettings();appSetEncoder(1,2);drawAgenSettings();
 for(unsigned ch:toern_autogen_roles::channels)if(ch)assert(autogenAssignmentKind(ch)==2);
 assert(assignments.role(0)==0);
 button(2);release();drawAgenSettings();
 assert(scale==1&&density==2&&motion==4&&title=="MOVE");
 assert(agenMode.maxValues[0]==6&&agenMode.maxValues[1]==3&&agenMode.maxValues[2]==4);
 button(3);assert(toggles==2&&!active);
 button(0);assert(exits==1);
 touches[0]=true;checkAgenTouches();assert(exits==2);checkAgenTouches();assert(exits==2);
 uint8_t saved[20];active=true;saveAgenPreferences(saved);active=false;
 loadAgenPreferences(nullptr);assert(scale==0&&density==1&&motion==1&&!agenRestoreArmed);
 loadAgenPreferences(saved);assert(agenRestoreArmed&&scale==1&&density==2&&motion==4);
 assert(assignments.choices[1]==2);serviceAgenApp();assert(!active);
 playing=true;serviceAgenApp();assert(active&&agenRestoreArmed);
 active=false;playing=false;serviceAgenApp();assert(agenRestoreArmed);
 button(3);assert(!agenRestoreArmed&&!active);

}
'''.replace('UI\n',ui+'\n').replace('PREFERENCES\n',preferences+'\n')
with tempfile.TemporaryDirectory() as tmp:
 p=Path(tmp);(p/'test.cpp').write_text(code)
 flags=['-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1'] if sys.platform=='darwin' else []
 subprocess.run(['c++','-std=c++17',*flags,'-I',str(root/'_debug/tests/fixtures/backing_track'),'-I',str(root/'platformio'),str(p/'test.cpp'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
print('PASS: AGEN app owns scale/density/motion, assignments, entry-release guard, start/stop and exit controls.')
