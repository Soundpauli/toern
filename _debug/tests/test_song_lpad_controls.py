"""Exercise real SONG editing, saved cursor mapping and blue SONG/LPAD exits."""
from pathlib import Path
import subprocess,sys,tempfile
root=Path(__file__).resolve().parents[2]
code=r'''
#include "toern_app_api.h"
#include "toern_app_controller.h"
#include <cassert>
#include <cmath>
#include <string>
#include <vector>
std::vector<ToernApp*> apps;Mode *currentMode=nullptr;
bool toernRegisterApp(ToernApp *app){apps.push_back(app);return true;}
ToernApp *toernActiveApp(){for(auto *app:apps)if(app->mode==currentMode)return app;return nullptr;}
bool appRegisterController(const ToernController*){return true;}
bool held[4]={};uint8_t prior[4]={};unsigned exits=0,plays=0,pauses=0,width=32;
bool playing=false,songEnabled=false;uint8_t steps[64]={};
std::vector<int> indicators;std::vector<char> colors;std::vector<std::string>labels;
int encoderSets[4]={};
bool appButtonHeld(int n){return held[n];}bool appButtonWas(int n,uint8_t state){return prior[n]==state;}
bool appButtonsMatch(const uint8_t s[4],uint8_t a,uint8_t b,uint8_t c,uint8_t d){return s[0]==a&&s[1]==b&&s[2]==c&&s[3]==d;}
void appExitToApps(){++exits;currentMode=nullptr;}
bool appIsPlaying(){return playing;}void appPlay(bool start){assert(start);playing=true;++plays;}void appPause(){playing=false;++pauses;}
void appSetSongMode(bool on){songEnabled=on;}bool appSongModeActive(){return songEnabled;}
void appSetSongStep(int pos,uint8_t pattern){assert(pos>=0&&pos<64&&pattern<=16);steps[pos]=pattern;}
uint8_t appGetSongStep(int pos){assert(pos>=0&&pos<64);return steps[pos];}
int appSongPosition(){return 63;}float appMarqueePosition(){return 1;}
int appMatrixWidth(){return width;}int appMatrixHeight(){return 16;}
void appSetPixel(int x,int y,CRGB){assert(x>=1&&x<=(int)width&&y>=1&&y<=16);}
void appClearLeds(){indicators.clear();colors.clear();labels.clear();}
void appShowLeds(){}
void appDrawText(const char *text,int,int,CRGB){labels.push_back(text);}
void appDrawIndicator(char,char c,int enc){indicators.push_back(enc);colors.push_back(c);}
void appSetEncoder(int enc,int value){value=constrain(value,(int)currentMode->minValues[enc],(int)currentMode->maxValues[enc]);currentMode->pos[enc]=value;encoderSets[enc]=value;}
void launchpadHostBegin(){}void launchpadHostService(){}void launchpadNoteFlash(unsigned){}
void launchpadNotifyPageCopied(uint8_t,unsigned,uint8_t,unsigned){}void launchpadNotifyStateChanged(){}
bool launchpadKeysViewActive(){return false;}bool launchpadGridViewActive(){return false;}
bool launchpadGetGridBorder(unsigned&,unsigned&,unsigned&,unsigned&){return false;}
#include "apps/song/toern_app_song.ino"
#include "apps/launchpad/toern_app_launchpad.ino"
void enter(ToernApp &app){currentMode=app.mode;for(auto &state:prior)state=0;app.onEnter();}
void event(ToernApp &app,int enc,int state=1){uint8_t states[4]={};if(enc>=0)states[enc]=state;app.onButtons(states);for(int i=0;i<4;++i)prior[i]=states[i];}
int main(){
 assert(apps.size()==2&&!songApp.onTouches&&!launchpadApp.onTouches);
 assert(songMode.maxValues[2]==64&&songMode.maxValues[3]==0);
 assert(songMode.knobcolor[2]==0x00ffff&&songMode.knobcolor[3]==0x0000ff);
 enter(songApp);event(songApp,3);assert(exits==0);event(songApp,-1);
 appSetEncoder(1,12);appSetEncoder(2,64);event(songApp,2);assert(steps[63]==12&&!playing);
 event(songApp,-1);appSetEncoder(1,7);event(songApp,1);assert(steps[63]==7);
 event(songApp,-1);event(songApp,0);assert(steps[63]==0);
 event(songApp,-1);event(songApp,2,2);assert(playing&&songEnabled&&plays==1);
 event(songApp,2,2);assert(plays==1&&pauses==0);event(songApp,-1);
 event(songApp,2,2);assert(!playing&&!songEnabled&&pauses==1);event(songApp,-1);
 uint8_t saved[2]={12,42};songApp.preferences->load(saved);songApp.preferences->ready();
 assert(songMode.pos[1]==12&&songMode.pos[2]==42&&songMode.pos[3]==0&&encoderSets[2]==42&&encoderSets[3]==0);
 uint8_t roundTrip[2]={};songApp.preferences->save(roundTrip);assert(roundTrip[0]==12&&roundTrip[1]==42);
 for(unsigned w:{16u,32u}){width=w;appClearLeds();showSongApp();assert((indicators==std::vector<int>{2,3,4})&&(colors==std::vector<char>{'M','N','X'}));}
 const auto before=steps[41];event(songApp,3);assert(exits==1&&steps[41]==before);
 enter(songApp);event(songApp,-1);event(songApp,3,2);assert(exits==2);
 assert(launchpadMode.knobcolor[3]==0x0000ff);
 enter(launchpadApp);event(launchpadApp,3);assert(exits==2);event(launchpadApp,-1);
 launchpadAppDraw();assert((indicators==std::vector<int>{1,4})&&colors[1]=='X');
 event(launchpadApp,3);assert(exits==3);
 enter(launchpadApp);event(launchpadApp,-1);event(launchpadApp,3,2);assert(exits==4);
}
'''
with tempfile.TemporaryDirectory() as folder:
 p=Path(folder);(p/'test.cpp').write_text(code)
 flags=['-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1'] if sys.platform=='darwin' else []
 subprocess.run(['c++','-std=c++17','-fsanitize=address,undefined',*flags,'-I',str(root/'_debug/tests/fixtures/backing_track'),'-I',str(root/'platformio'),str(p/'test.cpp'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
print('PASS: SONG position/assignment on encoder 3, hold transport, saved-position compatibility, blue SONG/LPAD exits, entry guards and both display widths.')
