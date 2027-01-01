"""Exercise actual app launcher, IMG/PONG controls and Pong collisions with host IO."""
from pathlib import Path
import re
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[2]
menu = (root / 'platformio/toern_menu.ino').read_text()
mode_pages = menu.split('MenuPage modePages[] = {', 1)[1].split('};', 1)[0]
assert re.findall(r'\{"([A-Z-]+)"', mode_pages) == ['FLOW', 'P-MODE', 'LOOP', 'V-MODE', 'CHILD']
root_pages = menu.split('MenuPage menuPages[MENU_PAGES_COUNT] = {', 1)[1].split('};', 1)[0]
assert re.findall(r'\{"([A-Z]+)"', root_pages).count('APPS') == 1
assert not any(f'{{"{name}"' in root_pages for name in ['AUTO','AGEN','SONG','BACK','TCHY','IMG','PONG','LPAD'])
assert '"OPEN"' not in menu
look = menu.split('MenuPage lookPages',1)[1].split('};',1)[0]
advanced = menu.split('MenuPage advancedPages',1)[1].split('};',1)[0]
assert '{"CURSOR", 32' in look and '{"CURSOR"' not in advanced
assert '{"MUTE", 74' in look and '{"MUTES", 47' in advanced
assert '{"MATRIX", 23' in advanced and '{"LEDS", 23' not in advanced
assert '{"FIRE"' not in advanced
etc = menu.split('MenuPage etcPages',1)[1].split('};',1)[0]
assert '{"ADVANCED", 62' in look and '{"ADV"' not in etc
assert '{"CPU+MEM", 52' in etc and '{"RAM"' not in advanced
assert '{"WEB", 49' in etc and '"SCON"' not in menu


host = (root / 'platformio/toern_apps.ino').read_text().split('// Beginner-Friendly App API Wrappers', 1)[0]
auto = (root / 'platformio/apps/auto/toern_app_auto.ino').read_text().replace('#include "auto_engine.ino.h"', '')
code = r'''
#include "toern_app_api.h"
#include "toern_app_controller.h"
#include <cassert>
#include <cmath>
#include <string>
#include <vector>
constexpr int NUM_ENCODERS=4;
unsigned maxX=32,maxY=16;
Mode menu={"MENU",{},{},{},{}};
Mode draw={"DRAW",{},{},{},{}};
Mode single={"SINGLE",{},{},{},{}};
Mode *currentMode=&menu;bool bypassModeSwitchDebounce=false;
struct EncoderStub {
 uint32_t rgb=0;int maximum=0;void writeRGBCode(uint32_t n){rgb=n;}
 void writeMax(int32_t n){maximum=n;}
 void writeCounter(int32_t){}
} Encoder[4];
bool held[4]={},touches[5]={},imageEnabled=false,disabled[16]={},muted[16]={};
unsigned clears=0,flushes=0,rootReturns=0,appExits=0,triggers=0,imageWrites=0,generated=0;
std::vector<std::string> labels;
std::vector<int> indicators;
void switchMode(Mode*);
void clearAllSubmenus(){}
namespace toern_midi {unsigned rxTail=0,rxHead=0;}
void checkEncoders(){}void checkButtons(){}void checkTouchInputs(){}void yield(){}void serviceSettingsBackup(){}
void handleTouchFillChord(bool,bool){}
void FastLEDclear(){++clears;labels.clear();indicators.clear();}
void FastLEDshow(){++flushes;}
void drawText(const char *text,int,int,CRGB){labels.push_back(text);}
void light(int x,int y,CRGB){assert(x>=1&&x<=(int)maxX&&y>=1&&y<=(int)maxY);}
uint32_t color(char c){return c=='G'?0x00FF00:c=='R'?0xFF0000:c=='X'?0x0000FF:c=='Y'?0xFFFF00:c=='B'?0x0096FF:0xFFFFFF;}
void drawIndicator(char,char c,int enc,bool=false,bool=true,uint8_t brightness=255){
 indicators.push_back(enc);Encoder[enc-1].rgb=brightness==120?0x007800:color(c);
}
bool appButtonHeld(int n){return held[n];}
bool appButtonWas(int,uint8_t){return false;}
bool appReadTouch(int n){return touches[n];}
void appSyncTouch(int,bool){}
int appGetEncoder(int enc){return currentMode->pos[enc];}
void appSetEncoder(int enc,int n){currentMode->pos[enc]=constrain(n,(int)currentMode->minValues[enc],(int)currentMode->maxValues[enc]);}
void appSetEncoderRange(int enc,int lo,int hi,int n){currentMode->minValues[enc]=lo;currentMode->maxValues[enc]=hi;appSetEncoder(enc,n);}
int appMatrixWidth(){return maxX;}int appMatrixHeight(){return maxY;}
void appClearLeds(){FastLEDclear();}void appShowLeds(){FastLEDshow();}
void appDrawText(const char *s,int x,int y,CRGB c){drawText(s,x,y,c);}
void appSetPixel(int x,int y,CRGB c){light(x,y,c);}
void appDrawIndicator(char size,char c,int enc){drawIndicator(size,c,enc);}
void appOpenMainMenu(){++rootReturns;switchMode(&menu);}
void appExitToApps(){++appExits;toernExitCurrentAppToMenu();}
bool appImageModeEnabled(){return imageEnabled;}
void appSetImageMode(bool enabled){imageEnabled=enabled;++imageWrites;}
bool appInPatternEditor(){return currentMode==&draw||currentMode==&single;}
bool appControllerIsSingleMode(){return currentMode==&single;}
bool appVoiceDisabled(int voice){return disabled[voice];}
bool appVoiceMuted(int voice,bool){return muted[voice];}
long random(long lo,long hi){return lo+std::rand()%(hi-lo);}
uint8_t noteDisplayFocus=0;
Note cells[APP_PATTERN_COLUMNS][17]={};NoteGridView grid=cells;
unsigned editPage=3,page=1,cursor=1,step=1,stepUI=1;uint16_t loops=0;int editorPage=3;
ToernPatternAccess& appPattern(){static ToernPatternAccess a={grid,editPage,page,cursor,step,stepUI,loops,editorPage};return a;}
void appTriggerGridNote(unsigned step,unsigned row,bool force){assert(force);assert(step>(editPage-1)*maxX&&step<=editPage*maxX);assert(row>=1&&row<=16);++triggers;}
int companionEffectivePages(){return 256/maxX;}
void generateSong(){++generated;}
void appStopPerformance(){}void appShowFailure(){}
HOST
void switchMode(Mode *next){Mode *old=currentMode;currentMode=next;toernAppOnModeSwitch(old,next);}
#include "apps/img/toern_app_img.ino"
#include "apps/pong/toern_app_pong.ino"
AUTO
void event(void (*fn)(const uint8_t*),int enc,int value){uint8_t states[4]={};if(enc>=0)states[enc]=value;fn(states);}
void release(void (*fn)(const uint8_t*)){event(fn,-1,0);}
int main(){
 assert(toernAppCount()==3);
 for(unsigned width:{16u,32u}){
  maxX=width;switchMode(&appsLauncherMode);appsLauncherMode.pos[3]=2;
  showAppsLauncher();assert(labels==std::vector<std::string>{"AUTOGEN"});
  assert(appsLauncherMode.maxValues[3]==2);
  if(width==16)assert(Encoder[3].maximum==2);
  appsLauncherMode.pos[3]=15;showAppsLauncher();assert(appsLauncherMode.pos[3]==2);
  assert(indicators==std::vector<int>{4});assert(Encoder[3].rgb==0x007800);
  for(int enc=0;enc<3;++enc)assert(Encoder[enc].rgb==0);
  auto rendered=clears;showAppsLauncher();assert(clears==rendered);
  event(handleAppsLauncherButtons,3,1);assert(currentMode==&appsLauncherMode);
  release(handleAppsLauncherButtons);event(handleAppsLauncherButtons,3,1);
  assert(currentMode==&autoMode);drawAutoSettings();
  assert((indicators==std::vector<int>{1,2,3,4}));
  for(int enc=0;enc<4;++enc)assert(Encoder[enc].rgb==autoMode.knobcolor[enc]);
  switchMode(&appsLauncherMode);showAppsLauncher();assert(labels[0]=="AUTOGEN");
  assert(clears>rendered);release(handleAppsLauncherButtons);
  event(handleAppsLauncherButtons,3,2);assert(currentMode==&menu);
  toernLaunchApp(&imageApp);release(imageAppButtons);assert(currentMode==&imageAppMode);
  assert(appGetEncoder(2)==(imageEnabled?1:0));
  event(imageAppButtons,2,1);assert(imageEnabled);drawImageApp();
  assert((indicators==std::vector<int>{3,4}));assert(Encoder[2].rgb==0x00FF00);
  event(imageAppButtons,3,1);assert(currentMode==&appsLauncherMode&&imageEnabled&&appsLauncherMode.pos[3]==0);
  toernLaunchApp(&imageApp);release(imageAppButtons);assert(appGetEncoder(2)==1);
  appSetEncoder(2,0);drawImageApp();assert(!imageEnabled&&imageWrites>=2);
  assert(Encoder[2].rgb==0xFF0000);
  toernLaunchApp(&pongApp);release(pongAppButtons);assert(!pongEnabled);
  appSetEncoder(2,40);drawPongApp();assert(pongEnabled&&pongUpdateInterval>=20&&pongUpdateInterval<=300);
  assert((indicators==std::vector<int>{3,4}));assert(Encoder[2].rgb==0x0096FF);
  for(auto &col:cells)for(auto &cell:col)cell.channel=1;
  muted[1]=true;event(pongAppButtons,3,1);assert(currentMode==&appsLauncherMode&&appsLauncherMode.pos[3]==1);switchMode(&draw);
  auto before=triggers;
  for(int i=0;i<30;++i){clockMs+=1000;toernAppServiceEditorLoop();toernAppDrawEditorOverlays();}
  assert(triggers>before);
  muted[1]=false;before=triggers;
  for(int i=0;i<30;++i){clockMs+=1000;toernAppServiceEditorLoop();toernAppDrawEditorOverlays();}
  assert(triggers==before);
  muted[1]=true;disabled[1]=true;
  for(int i=0;i<30;++i){clockMs+=1000;toernAppServiceEditorLoop();}
  assert(triggers==before);disabled[1]=false;
  switchMode(&single);toernAppServiceEditorLoop();assert(!pongBallInitialized);
  toernLaunchApp(&pongApp);release(pongAppButtons);event(pongAppButtons,2,1);
  assert(!pongEnabled);switchMode(&draw);toernAppServiceEditorLoop();assert(!pongBallInitialized);
 }
 assert(rootReturns==2);
 // Persistent home apps release their borrowed state before returning to APPS.
 Mode homeMode={"HOME",{},{},{},{}};ToernApp homeApp={};
 homeApp.id="HOME";homeApp.mode=&homeMode;homeApp.flags=APP_FLAG_STAY_HOME|APP_FLAG_SHOW_IN_APPS_MENU;
 static unsigned homes=0,departures=0;
 homeApp.onEnable=[](bool on){homes+=on?1:-1;};homeApp.onExit=[](){++departures;};
 assert(toernRegisterApp(&homeApp));toernLaunchApp(&homeApp);assert(toernHomeApp()==&homeApp&&homes==1);
 appExitToApps();assert(currentMode==&appsLauncherMode&&toernHomeApp()==nullptr&&homes==0&&departures==1);
 assert(appsLauncherMode.pos[3]==3&&!bypassModeSwitchDebounce);

 // Touch 1 defaults to APPS even without an app touch callback. An app
 // handling other pads still gets the fallback; custom touch 1 opts out.
 Mode defaultMode={"DFLT",{},{},{},{}};ToernApp defaultApp={};
 defaultApp.id="DFLT";defaultApp.mode=&defaultMode;defaultApp.flags=APP_FLAG_SHOW_IN_APPS_MENU;
 assert(toernRegisterApp(&defaultApp));touches[0]=false;toernLaunchApp(&defaultApp);
 clockMs+=60;toernAppHandleTouches();touches[0]=true;
 assert(toernAppHandleTouches()&&currentMode==&appsLauncherMode&&appsLauncherMode.pos[3]==4);
 // Carrying a held touch through launch must not exit again.
 toernLaunchApp(&defaultApp);clockMs+=60;toernAppHandleTouches();assert(currentMode==&defaultMode);
 touches[0]=false;toernAppHandleTouches();touches[0]=true;toernAppHandleTouches();assert(currentMode==&appsLauncherMode);
 static unsigned touchCalls=0;defaultApp.onTouches=[](){++touchCalls;};
 touches[0]=false;toernLaunchApp(&defaultApp);clockMs+=60;toernAppHandleTouches();
 touches[0]=true;toernAppHandleTouches();assert(touchCalls==2&&currentMode==&appsLauncherMode);
 defaultApp.flags|=APP_FLAG_CUSTOM_TOUCH1|APP_FLAG_OWN_TOUCH_PADS;
 touches[0]=false;toernLaunchApp(&defaultApp);clockMs+=60;toernAppHandleTouches();
 touches[0]=true;toernAppHandleTouches();assert(currentMode==&defaultMode&&touchCalls==4);
 appExitToApps();touches[0]=false;

 // App preferences restore actual PONG/AUTO settings, preserve absent app IDs,
 // and do not write hardware or resume transport while loading.
 toern_app_preferences::Store saved;const uint8_t absent[]={42};
 assert(saved.put("TEST",1,absent,1));pongEnabled=true;pongUpdateInterval=123;
 aiTargetPage=7;aiBaseStartPage=2;aiBaseEndPage=4;
 assert(toernAppCapturePreferences(saved));pongEnabled=false;pongUpdateInterval=70;
 aiTargetPage=6;aiBaseStartPage=aiBaseEndPage=1;
 toernAppRestorePreferences(saved);assert(pongEnabled&&pongUpdateInterval==123);
 assert(aiTargetPage==7&&aiBaseStartPage==2&&aiBaseEndPage==4&&saved.get("TEST",1,1)[0]==42);
 toernAppRestorePreferences({});assert(!pongEnabled&&pongUpdateInterval==70&&aiTargetPage==6);

 // Menu order is independent of registration; exits select the sorted index.
 defaultApp.menuOrder=32767;
 Mode regularMode={"ORDR",{},{},{},{}};ToernApp regularApp={};regularApp.id="ORDR";
 regularApp.mode=&regularMode;regularApp.flags=APP_FLAG_SHOW_IN_APPS_MENU;
 assert(toernRegisterApp(&regularApp));
 assert(toernAppAt(4)==&defaultApp&&appsLauncherAt(5)==&defaultApp&&appsLauncherAt(4)==&regularApp);
 toernLaunchApp(&defaultApp);appExitToApps();assert(appsLauncherMode.pos[3]==5);

 // The base firmware has no apps: selection and activation must stay safe.
 g_registeredAppCount=0;assert(!toernAppCapturePreferences(saved)&&saved.get("TEST",1,1)[0]==42);switchMode(&appsLauncherMode);showAppsLauncher();
 assert(labels==std::vector<std::string>{"NONE"});assert(appsLauncherMode.maxValues[3]==0);
 assert(indicators==std::vector<int>{4});release(handleAppsLauncherButtons);
 event(handleAppsLauncherButtons,3,1);assert(currentMode==&menu&&rootReturns==3);
}
'''.replace('HOST\n',host+'\n').replace('AUTO\n',auto+'\n')
with tempfile.TemporaryDirectory() as tmp:
    source=Path(tmp)/'test.cpp';source.write_text(code)
    binary=Path(tmp)/'test'
    flags=['-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1'] if sys.platform=='darwin' else []
    subprocess.run(['c++','-std=c++17','-fsanitize=address,undefined',*flags,
                    '-I',str(root/'_debug/tests/fixtures/backing_track'),'-I',str(root/'platformio'),
                    str(source),'-o',str(binary)],check=True)
    subprocess.run([str(binary)],check=True)
print('PASS: APPS-only entries, launch/back/entry release, cached re-entry, AUTO indicators, IMG state, PONG controls/collisions/overlays on both panel sizes.')
