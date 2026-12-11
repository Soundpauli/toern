"""Exercise archived FIRE in a temporary restore; firmware keeps it inactive."""
from pathlib import Path
import subprocess
import sys
import tempfile

root=Path(__file__).resolve().parents[2]
menu=(root/'platformio/toern_menu.ino').read_text()
def function(prefix):
    start=menu.index(prefix);end=menu.index('{',start)+1;depth=1
    while depth:
        depth+=(menu[end]=='{')-(menu[end]=='}');end+=1
    return menu[start:end]
preferences='\n'.join(function(prefix) for prefix in [
    'static inline void pendingEepromSet(',
    'FLASHMEM void saveSingleModeToEEPROM(',
    'uint8_t appReadSettingsByte(',
    'void appWriteSettingsByte(',
])
code=r'''
#include "toern_app_api.h"
#include <cassert>
#include <string>
#include <vector>
constexpr int SETTINGS_EEPROM_BLOCK_LEN=60,EEPROM_DATA_START=43;
uint8_t g_pendingEepromBytes[60]={},g_pendingEepromMask[8]={};bool g_pendingEepromAny=false;
bool isNowPlaying=false,editor=false,held[4]={},touches[5]={};
struct {uint8_t bytes[128]={};unsigned writes=0;uint8_t read(unsigned p){assert(p<128);return bytes[p];}void write(unsigned p,uint8_t v){assert(p<128);bytes[p]=v;++writes;}} EEPROM;
void markSettingsBackupDirty(){}
PREFERENCES
Mode *currentMode=nullptr;ToernApp *registered=nullptr;
bool toernRegisterApp(ToernApp *app){registered=app;return true;}
unsigned width=32,exits=0,pixels=0,flushes=0;int playhead=0;
std::vector<std::string> labels;std::vector<int> indicators;
struct TextBox {int left,right,y;};std::vector<TextBox> textBoxes;
int appMatrixWidth(){return width;}int appMatrixHeight(){return 16;}
int appGetEncoder(int enc){return currentMode->pos[enc];}
void appSetEncoder(int enc,int n){currentMode->pos[enc]=constrain(n,(int)currentMode->minValues[enc],(int)currentMode->maxValues[enc]);}
void appSetEncoderRange(int enc,int lo,int hi,int n){currentMode->minValues[enc]=lo;currentMode->maxValues[enc]=hi;appSetEncoder(enc,n);}
bool appReadTouch(int pad){return touches[pad];}bool appButtonHeld(int enc){return held[enc];}
void appSyncTouch(int,bool){}void appExitToApps(){++exits;editor=false;}
bool appIsPlaying(){return isNowPlaying;}bool appInPatternEditor(){return editor;}
void appClearLeds(){labels.clear();indicators.clear();textBoxes.clear();}
void appShowLeds(){++flushes;}
void appDrawText(const char *text,int x,int y,CRGB){
 const int right=x+(int)strlen(text)*4-2;
 assert(x>=1&&right<=(int)width);
 for(const auto &box:textBoxes)if(box.y==y)assert(right<box.left||x>box.right);
 textBoxes.push_back({x,right,y});labels.push_back(text);
}
void appDrawIndicator(char,char,int enc){indicators.push_back(enc);}
void appSetPixel(int x,int y,CRGB){assert(x>=1&&x<=(int)width&&y>=1&&y<=16);if(playhead)assert(x!=playhead&&y<16);++pixels;}
CRGB appVoiceColor(int ch){return CRGB(ch*10,120,100);}
#include "apps/fire/toern_app_fire.ino"
void button(int enc,int state=1){uint8_t states[4]={};if(enc>=0)states[enc]=state;fireAppButtons(states);}
void clearPending(){for(auto &n:g_pendingEepromMask)n=0;g_pendingEepromAny=false;}
void seed(uint8_t voice,uint8_t level,uint8_t size,uint8_t gravity,uint8_t color){
 clearPending();uint8_t values[]={voice,level,size,gravity,color};
 for(unsigned i=0;i<5;++i)EEPROM.bytes[EEPROM_DATA_START+43+i]=values[i];
 registered->onSettingsLoaded();
}
int main(){
 assert(registered==&fireApp&&registered->onPlayheadDraw&&registered->onSettingsLoaded);
 assert(fireApp.flags&APP_FLAG_KEEP_PERFORMANCE);
 for(unsigned layout:{16u,32u}){
  width=layout;currentMode=&fireAppMode;isNowPlaying=false;editor=false;
  EEPROM.bytes[EEPROM_DATA_START+42]=7;EEPROM.bytes[EEPROM_DATA_START+48]=1;
  seed(255,255,255,255,255);
  assert(fireVoice==0&&fireLevel==8&&fireSize==1&&fireGravity==0&&fireColor==8);
  assert(EEPROM.bytes[EEPROM_DATA_START+42]==7&&EEPROM.bytes[EEPROM_DATA_START+48]==1);
  enterFireApp();button(-1);
  isNowPlaying=true;const auto physicalWrites=EEPROM.writes;
  appSetEncoder(0,4);appSetEncoder(1,25);appSetEncoder(2,1);drawFireApp();
  assert((indicators==std::vector<int>{1,2,3,4}));assert(labels[0]==(width==32?"FIRE":"VOIC"));
  assert(fireSize==4&&fireLevel==25&&fireVoice==15);
  assert(g_pendingEepromAny&&EEPROM.writes==physicalWrites);
  assert(appReadSettingsByte(43)==15&&appReadSettingsByte(44)==25&&appReadSettingsByte(45)==4);
  button(2);assert(fireFocus==1&&fireAppMode.maxValues[2]==8);
  appSetEncoder(2,5);drawFireApp();assert(fireGravity==5&&appReadSettingsByte(46)==5);
  button(2);appSetEncoder(2,0);drawFireApp();assert(fireColor==0&&appReadSettingsByte(47)==0);
  button(2);assert(fireFocus==0&&fireAppMode.maxValues[2]==12&&appGetEncoder(2)==1);
  // Reload must see queued writes while playing, before EEPROM is flushed.
  registered->onSettingsLoaded();assert(fireVoice==15&&fireLevel==25&&fireSize==4&&fireGravity==5&&fireColor==0);
  button(3);assert(!editor);editor=true;
  const ToernPlayheadHit hits[]={{4,6,1},{4,10,13}};
  clockMs+=1000;playhead=4;registered->onPlayheadDraw(4,1,hits,2);
  assert(fireLiving()>0&&fireLiving()<=25&&pixels>0);
  const int count=fireLiving();registered->onPlayheadDraw(4,1,hits,2);assert(fireLiving()==count);
  for(unsigned col=1;col<=width;++col){clockMs+=33;playhead=col;registered->onPlayheadDraw(col,1,hits,2);assert(fireLiving()<=25);}
  playhead=0;registered->onPlayheadDraw(0,0,nullptr,0);assert(fireLiving()==0);
  // A selected voice only emits for matching audible playhead hits.
  seed(2,8,2,0,8);playhead=4;registered->onPlayheadDraw(4,1,hits,2);assert(fireLiving()==0);
  seed(13,8,4,0,8);clockMs+=1000;registered->onPlayheadDraw(4,2,hits,2);assert(fireLiving()>0);
  for(auto &particle:fireFlies)if(particle.life)assert(particle.ch==13);
  isNowPlaying=false;registered->onEditorLoop();assert(fireLiving()==0);playhead=0;
  // Restoring a preset while the app screen is open updates the controls too.
  seed(8,3,2,7,1);drawFireApp();
  assert(fireVoice==8&&fireLevel==3&&fireSize==2&&appGetEncoder(0)==2&&appGetEncoder(1)==3);
  const auto writes=EEPROM.writes;appWriteSettingsByte(60,77);assert(appReadSettingsByte(60)==0&&EEPROM.writes==writes);
 }
 assert(exits==2);
}
'''.replace('PREFERENCES',preferences)
with tempfile.TemporaryDirectory() as tmp:
    tmp=Path(tmp)
    archived=tmp/'apps/fire';archived.mkdir(parents=True)
    for backup in (root/'platformio/apps/fire').glob('*.bak'):
        (archived/backup.name[:-4]).write_bytes(backup.read_bytes())
    # Minimal color arithmetic for the real particle renderer; no LED hardware.
    fastled=(root/'_debug/tests/fixtures/backing_track/FastLED.h').read_text().replace(
        '  static const CRGB Black;',
        '  void nscale8(uint8_t n){r=r*n/256;g=g*n/256;b=b*n/256;}\n  static const CRGB Black;')
    fastled+='\ninline CRGB blend(CRGB a,CRGB b,uint8_t n){return CRGB((a.r*(255-n)+b.r*n)/255,(a.g*(255-n)+b.g*n)/255,(a.b*(255-n)+b.b*n)/255);}\n'
    (tmp/'FastLED.h').write_text(fastled);(tmp/'test.cpp').write_text(code)
    flags=['-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1'] if sys.platform=='darwin' else []
    subprocess.run(['c++','-std=c++17','-DTOERN_APP_FIRE=1','-fsanitize=address,undefined',*flags,'-I',str(tmp),
                    '-I',str(root/'_debug/tests/fixtures/backing_track'),'-I',str(root/'platformio'),
                    str(tmp/'test.cpp'),'-o',str(tmp/'test')],check=True)
    subprocess.run([str(tmp/'test')],check=True)
print('PASS: FIRE controls, entry/focus/exit, deferred preference reads/writes, validation, preset reload, voice filtering, bounded particles and both panel widths.')
