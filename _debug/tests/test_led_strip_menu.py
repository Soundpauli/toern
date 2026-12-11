"""Run actual LGHT menu handlers and saved-setting validation on the host."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[2]
s=(root/'platformio/toern_menu.ino').read_text()
def block(prefix):
 a=s.index(prefix);b=s.index('{',a)+1;depth=1
 while depth:
  depth+=(s[b]=='{')-(s[b]=='}');b+=1
 return s[a:b]
control=block('    case 40: { // LGHT settings')
click=block('      case 40: {\n        // Encoder 3 press')
render=block('    case 40: { // LGHT: E1')
toggle_mode=block('void toggleLedStripModeFromMenu()')
valid=block('static bool validLedStripSettings(')
save=block('void saveLedStripSettings()')
flush=block('FLASHMEM void flushLedStripSettings()')
a=s.index('  // Load ledStripEnabled from EEPROM');b=s.index('  // Load spkrEnabled',a);load=s[a:b]
backup_reader=block('FLASHMEM static bool readLegacySettingsSnapshot(')
backup_helpers='\n'.join(block(prefix) for prefix in ['static inline uint32_t crc32_update(', 'static uint32_t crc32_compute(', 'static int hexNibble(', 'static bool decodeHexBytes(', 'static void encodeHexBytes('])
code=r'''
#include <cassert>
#include <cstdint>
#include <algorithm>
#include <cstring>
#include <cstdio>
#include <string>
#include <vector>
#include <sstream>
#include <cstdlib>
using std::min;
template<class T>T constrain(T x,T a,T b){return std::clamp(x,a,b);}
#define FLASHMEM
struct CRGB{int r=0,g=0,b=0;};
CRGB UI_GREEN{0,255,0},UI_RED{255,0,0},UI_YELLOW{255,255,0},UI_CYAN{0,255,255};
constexpr int EEPROM_DATA_START=43,EEPROM_LGHT=66;
struct{uint8_t data[256];unsigned writes=0;uint8_t read(int a){return data[a];}void update(int a,uint8_t v){data[a]=v;++writes;}}EEPROM;
uint8_t length=12,gap=0;bool enabled=true,mix=true,whole=false;uint8_t stripMode=0;
uint8_t getLedStripPulseLength(){return length;}uint8_t getLedStripGap(){return gap;}
uint16_t getLedStripFadeTimeMs(){return length*33;}
uint8_t getLedStripMode(){return stripMode;}void setLedStripMode(uint8_t v){stripMode=v;whole=v==1;}
bool getLedStripWholePulse(){return whole;}void setLedStripWholePulse(bool v){setLedStripMode(v?1:0);}
bool getLedStripEnabled(){return enabled;}bool getLedStripMixEnabled(){return mix;}
void setLedStripEnabled(bool v){enabled=v;}
void setLedStripPulseLength(uint8_t v){if(v)length=min(v,uint8_t(32));enabled=v!=0;}
void setLedStripGap(uint8_t v){gap=min(v,uint8_t(64));}void setLedStripMixEnabled(bool v){mix=v;}
struct EncoderMock{int lo=0,hi=0,value=0;void writeMin(int32_t v){lo=v;}void writeMax(int32_t v){hi=v;}void writeCounter(int32_t v){value=v;}}Encoder[4];
struct Mode{unsigned pos[4]{};}mode,*currentMode=&mode;
bool menuFirstEnter=true,ledStripSettingsPending=false;uint8_t ledStripMenuFocus=0;
int setting=40,maxX=32,redraws=0;
void markSettingsBackupDirty(){}void menuRequestFullRedraw(){++redraws;}void redrawMain(int){}
void saveSingleModeToEEPROM(int offset,int8_t value){EEPROM.update(EEPROM_DATA_START+offset,uint8_t(value));}
CRGB currentMenuParentTextColor(){return UI_GREEN;}
std::vector<std::string>labels;
void drawMenuText(const char* t,int x,int,CRGB){assert(x+int(strlen(t))*4-2<=maxX);labels.push_back(t);}
void drawMenuValue(const char* t,int x,int y,CRGB c){drawMenuText(t,x,y,c);}
void drawMenuIndicator(char,char,int,bool,bool){}
VALID
SAVE
FLUSH
BACKUP_HELPERS
constexpr int SETTINGS_EEPROM_BLOCK_LEN=60,EEPROM_SP0_STATE_COUNT=8,FILE_READ=0,MIX_GAIN_MAX=20,MIX_GAIN_UNITY=10;
const char *SETTINGS_BACKUP_PATH="settings.txt",*SETTINGS_BACKUP_HEADER="TOERN_SETTINGS_V1";
char g_settingsBackupReadLine[1024];uint8_t restoredLedStripSettings[3]={6,0,1};
struct File{std::istringstream input;File(std::string s):input(s){}operator bool()const{return true;}void close(){}};
struct{std::string content;bool exists(const char*){return true;}File open(const char*,int){return File(content);}}SD;
bool readLine(File& f,char* out,size_t n){std::string s;if(!std::getline(f.input,s))return false;snprintf(out,n,"%s",s.c_str());return true;}
BACKUP_READER
void checkBackup(){
 uint8_t bytes[72]{};unsigned pack=7;memcpy(bytes,&pack,4);char hex[145],crc[9];
 encodeHexBytes(bytes,72,hex,sizeof(hex));snprintf(crc,sizeof(crc),"%08X",crc32_compute(bytes,72));
 std::string base=std::string("TOERN_SETTINGS_V1\nLEN=72\nCRC=")+crc+"\nDATA="+hex+"\n";
 uint8_t routes[]={1,2,3,4};char rh[9];encodeHexBytes(routes,4,rh,sizeof(rh));snprintf(crc,sizeof(crc),"%08X",crc32_compute(routes,4));
 base+=std::string("ROUTE=")+rh+"\nRCRC="+crc+"\n";
 uint8_t light[]={5,17,5};char lh[7];encodeHexBytes(light,3,lh,sizeof(lh));snprintf(crc,sizeof(crc),"%08X",crc32_compute(light,3));
 uint8_t settings[60],sp0[8];unsigned restored=0;uint32_t r=0;
 SD.content=base+"LGHT="+lh+"\nLCRC="+crc+"\n";
 assert(readLegacySettingsSnapshot("settings.txt",restored,settings,60,sp0,8,r));
 assert(restored==7&&r==0x04030201&&!memcmp(light,restoredLedStripSettings,3));
 SD.content=base;assert(readLegacySettingsSnapshot("settings.txt",restored,settings,60,sp0,8,r));
 assert(restoredLedStripSettings[0]==6&&restoredLedStripSettings[1]==0&&restoredLedStripSettings[2]==1);
 SD.content=base+"LGHT="+lh+"\nLCRC=00000000\n";
 assert(readLegacySettingsSnapshot("settings.txt",restored,settings,60,sp0,8,r));assert(restoredLedStripSettings[0]==6);
}
TOGGLE_MODE
void load(){LOAD}
void tick(){switch(setting){CONTROL}}
void click3(){switch(setting){CLICK}}
void render(){labels.clear();switch(setting){RENDER}}
int main(){
 checkBackup();
 memset(EEPROM.data,255,sizeof(EEPROM.data));EEPROM.data[43+25]=1;
 load();assert(enabled&&length==6&&gap==0&&mix&&ledStripSettingsPending&&EEPROM.writes==0);
 tick();assert(Encoder[0].lo==0&&Encoder[0].hi==32&&Encoder[0].value==6);
 assert(Encoder[1].lo==0&&Encoder[1].hi==64&&Encoder[2].hi==1);
 currentMode->pos[0]=4;currentMode->pos[1]=9;currentMode->pos[2]=0;tick();
 assert(enabled&&length==4&&gap==9&&!mix&&ledStripMenuFocus==2);
 flushLedStripSettings();assert(!ledStripSettingsPending);
 assert(EEPROM.data[43+66]==4&&EEPROM.data[43+67]==9&&EEPROM.data[43+68]==0&&EEPROM.data[43+69]==0xA5);
 length=20;gap=30;mix=true;load();assert(enabled&&length==4&&gap==9&&!mix);
 click3();assert(mix&&enabled&&currentMode->pos[2]==1);tick();render();
 currentMode->pos[0]=0;tick();assert(!enabled&&length==4&&EEPROM.data[43+25]==0);render();
 flushLedStripSettings();load();assert(!enabled&&length==4);
 currentMode->pos[0]=5;tick();assert(enabled&&length==5);
 for(unsigned focus=0;focus<3;++focus){ledStripMenuFocus=focus;maxX=16;render();maxX=32;render();}
 // E1 press toggles mode, preserves ON/OFF and stores it in the extension flags.
 whole=false;mix=true;toggleLedStripModeFromMenu();assert(whole&&ledStripMenuFocus==3&&enabled);
 maxX=16;render();assert(labels[0]=="TIME"&&labels[1]=="165");maxX=32;render();flushLedStripSettings();assert(EEPROM.data[111]==3);
 whole=false;mix=false;load();assert(whole&&mix);
 toggleLedStripModeFromMenu();assert(!whole&&getLedStripMode()==2);
 flushLedStripSettings();assert(EEPROM.data[111]==5);
 setLedStripMode(0);load();assert(getLedStripMode()==2&&mix);
 maxX=16;render();maxX=32;render();
 toggleLedStripModeFromMenu();assert(getLedStripMode()==0);
 // Invalid/uninitialised extension bytes migrate without changing legacy ON/OFF.
 for(unsigned index=0;index<4;++index){
  EEPROM.data[109]=4;EEPROM.data[110]=9;EEPROM.data[111]=0;EEPROM.data[112]=0xA5;
  EEPROM.data[109+index]=255;load();assert(length==6&&gap==0&&mix&&ledStripSettingsPending);
 }
}
'''
for a,b in [('BACKUP_HELPERS',backup_helpers),('BACKUP_READER',backup_reader),('TOGGLE_MODE',toggle_mode),('VALID',valid),('SAVE',save),('FLUSH',flush),('LOAD',load),('CONTROL',control),('CLICK',click),('RENDER',render)]:code=code.replace(a,b)
with tempfile.TemporaryDirectory(prefix='toern-lght-menu-') as tmp:
 p=Path(tmp);(p/'menu.cpp').write_text(code)
 cmd=['c++','-std=c++17','-fsanitize=address,undefined']
 sdk=Path('/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1')
 if sdk.exists():cmd+=['-isystem',str(sdk)]
 subprocess.run(cmd+[str(p/'menu.cpp'),'-o',str(p/'menu')],check=True)
 subprocess.run([str(p/'menu')],check=True)
print('PASS: LGHT encoder mapping, ranges, OFF/ON, MIX click, narrow/wide display, whole-strip mode toggle/persistence, SD-backup restore/CRC/legacy fallback and invalid-byte migration.')
