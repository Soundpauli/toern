"""Exercise production SETS menu/actions and the EEPROM commit boundary."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[2];s=(root/'platformio/toern_menu.ino').read_text()
def block(prefix):
 a=s.index(prefix);b=s.index('{',a)+1;depth=1
 while depth:depth+=(s[b]=='{')-(s[b]=='}');b+=1
 return s[a:b]
presence=block('static void refreshSettingsSlotExists()')
apply=block('FLASHMEM static bool applySettingsSnapshot(')
request=block('void requestSettingsPresetAction()')
service=block('FLASHMEM static void serviceSettingsPresetAction()')
control=block('    case 72: {\n      if(menuFirstEnter')
render=block('    case 72: { // Global settings presets')
code=r'''
#include <cassert>
#include <cstdint>
#include <algorithm>
#include <cstring>
#include <string>
#include <vector>
#define FILE_READ 0
#define O_WRITE 1
#define O_CREAT 2
#define O_TRUNC 4
#define FLASHMEM
#include "src/toern_settings_snapshot.h"
using std::min;
template<class T>T constrain(T x,T a,T b){return std::clamp(x,a,b);}
constexpr int EEPROM_DATA_START=43,EEPROM_LGHT=66,EEPROM_CHANNEL_ROUTES=62,EEPROM_SP0_STATE_ADDR=200,EEPROM_SAMPLEPACK_ADDR=0,EEPROM_MAGIC_ADDR=42,EEPROM_MAGIC=0xA7,EEPROM_AUDIO_TWEAK_ADDR=103,EEPROM_OUTPUT_DRIVE_ADDR=104,EEPROM_CODEC_BASS_ADDR=113,DEFAULT_LED_MODE=4,ETC_PAGES_COUNT=6;
struct{uint8_t data[2048]{};std::vector<std::pair<int,int>> writes;int fail=-1;uint8_t read(int a){return data[a];}
 void update(int a,uint8_t v){writes.push_back({a,v});if(a!=fail)data[a]=v;}
 template<class T>void put(int a,T v){auto p=(uint8_t*)&v;for(unsigned i=0;i<sizeof(v);++i)update(a+i,p[i]);}
 template<class T>void get(int a,T&v){memcpy(&v,data+a,sizeof(v));}}EEPROM;
struct Mode{unsigned pos[4]{};}menu,draw,*currentMode=&menu;
struct{int lo=0,hi=0,counter=0;void writeMin(int32_t v){lo=v;}void writeMax(int32_t v){hi=v;}void writeCounter(int32_t v){counter=v;}}Encoder[4];
enum class SystemMenuGroup{Etc};SystemMenuGroup currentSystemMenuGroup=SystemMenuGroup::Etc;
bool inEtcSubmenu=true,bypassModeSwitchDebounce=false,menuFirstEnter=true,setsLimitsDirty=true;
unsigned pendingPage=3,lastFlowPage=4,samplePackID=7;int currentMenuPage=4,setting=72,maxX=32;
struct{unsigned vol=0;}GLOB;struct{unsigned pack=0;}SMP;
unsigned micGain=0,previewVol=0,recInput=1;uint8_t lineOutLevelSetting=13,outputDriveDb=3,codecBassEnabled=0;
bool isNowPlaying=false,isRecording=false,fastRecordActive=false,quiet=true,saveOk=true,readOk=true;
uint8_t setsSlot=1,setsAction=0,setsPendingSlot=1,setsPendingAction=0;bool setsSlotExists=false,setsPending=false;const char *setsStatus="";
toern_settings::Snapshot setsWorkingSnapshot,live=toern_settings::defaults(),stored=toern_settings::defaults();
std::vector<std::string> files,saves,reads;int paused=0,loaded=0,flushed=0;
bool sdIoAudioSettled(){return quiet;}void pause(bool){++paused;isNowPlaying=false;}void allOff(){}void stopAllSetWavPreviewAudio(){}
void menuRequestFullRedraw(){}void redrawMain(int){}void markSettingsBackupDirty(){}
toern_app_preferences::Store appPreferencesStore;bool appPreferencesPending=false;
bool toernAppCapturePreferences(toern_app_preferences::Store&){return false;}void toernAppPreferencesReady(){}
void appDisableHome(){}void loadMenuFromEEPROM(){++loaded;}void loadSp0StateFromEEPROM(){}
void loadSamplePack(unsigned p,bool intro,bool preserve){assert(!intro&&preserve);assert(p==SMP.pack);currentMode=&draw;}
void unmuteAllChannels(){}void applyMutesAfterPMODSwitch(){}void loadColorSchemeAndBrightness(){}void applyAudioSettingsFromGlobals(){}void resetMidiClockState(){}
void switchMode(Mode* m){currentMode=m;}struct{void inputSelect(unsigned){}}sgtl5000_1;
void flushAllPendingSettings(){++flushed;}
toern_settings::Snapshot captureSettingsSnapshot(){return live;}
bool saveSettingsSnapshot(const char* path,const toern_settings::Snapshot&v){assert(toern_settings::valid(v));saves.push_back(path);if(saveOk)files.push_back(path);return saveOk;}
bool recoverSettingsSnapshot(const char* path,toern_settings::Snapshot&v){reads.push_back(path);v=stored;return readOk;}
const char *SETTINGS_BACKUP_PATH="settings.txt";
struct{bool exists(const char* p){return !strcmp(p,"settings")||std::find(files.begin(),files.end(),p)!=files.end();}bool mkdir(const char*){return true;}}SD;
struct CRGB{int value=0;};CRGB UI_GREEN{1},UI_RED{2},UI_YELLOW{3},UI_CYAN{4},UI_ORANGE{5};
CRGB indicator[4],slotText,actionText;CRGB currentMenuParentTextColor(){return {};}
void drawMenuText(const char*t,int x,int,CRGB c){assert(x+int(strlen(t))*4-2<=maxX);if(t[0]=='S'&&t[1]>='0'&&t[1]<='9')slotText=c;}
void drawMenuValue(const char*t,int x,int y,CRGB c){drawMenuText(t,x,y,c);if(maxX>=24&&x==2)slotText=c;else actionText=c;}
void drawMenuIndicator(char,char,int){}
void drawLargeIndicatorCustom(CRGB c,int n){indicator[n-1]=c;}
PRESENCE
APPLY
REQUEST
SERVICE
void tick(){switch(setting){CONTROL}}
void render(){switch(setting){RENDER}}
int main(){
 EEPROM.data[43+13]=4;EEPROM.data[42]=EEPROM_MAGIC;
 uint8_t on=1;stored.apps.put("4DEM",1,&on,1);
 live.pack=7;live.drive=3;stored.pack=12;stored.drive=6;stored.bass=1;stored.menu[13]=1;stored.menu[14]=0;stored.light[2]=5;
 tick();assert(Encoder[0].lo==1&&Encoder[0].hi==99&&Encoder[1].hi==3&&Encoder[2].hi==0);
 currentMode->pos[0]=99;currentMode->pos[1]=1;tick();assert(setsSlot==99&&setsAction==1);
 for(int width:{16,32}){maxX=width;for(unsigned a=0;a<4;++a){setsAction=a;
  for(bool exists:{false,true}){files.clear();if(exists)files.push_back("settings/preset-99.txt");refreshSettingsSlotExists();render();
   assert(setsSlotExists==exists&&slotText.value==(exists?UI_GREEN.value:UI_YELLOW.value));
   assert(indicator[0].value==slotText.value&&indicator[1].value==actionText.value);
  }
 }}
 files={"settings/preset-99.bak"};refreshSettingsSlotExists();assert(setsSlotExists);
 files={"settings/preset-99.tmp"};refreshSettingsSlotExists();assert(setsSlotExists);
 files.clear();refreshSettingsSlotExists();assert(!setsSlotExists);
 setsAction=0;isRecording=true;requestSettingsPresetAction();assert(!setsPending&&!strcmp(setsStatus,"BUSY"));
 isRecording=false;isNowPlaying=true;quiet=false;requestSettingsPresetAction();assert(setsPending&&paused==1);
 serviceSettingsPresetAction();assert(saves.empty()&&EEPROM.writes.empty());quiet=true;serviceSettingsPresetAction();
 assert(!setsPending&&!strcmp(setsStatus,"DONE")&&saves.back()=="settings/preset-99.txt"&&setsSlotExists);
 setsAction=1;readOk=false;saves.clear();requestSettingsPresetAction();serviceSettingsPresetAction();assert(!strcmp(setsStatus,"ERR")&&EEPROM.writes.empty()&&saves.empty());
 readOk=true;saveOk=false;requestSettingsPresetAction();serviceSettingsPresetAction();assert(!strcmp(setsStatus,"ERR")&&EEPROM.writes.empty());
 saveOk=true;saves.clear();requestSettingsPresetAction();serviceSettingsPresetAction();
 assert(!strcmp(setsStatus,"DONE")&&loaded==1&&EEPROM.data[43+13]==4&&EEPROM.data[104]==6&&EEPROM.data[113]==1&&codecBassEnabled==1);
 assert(EEPROM.data[EEPROM_DATA_START+14]==stored.menu[14]);
 assert(EEPROM.data[111]==5&&samplePackID==12&&GLOB.vol==stored.menu[17]&&currentMode==&menu&&inEtcSubmenu);
 toern_app_preferences::Store restoredApps;assert(toern_app_preferences::read(EEPROM,restoredApps)&&restoredApps.get("4DEM",1,1)[0]==1);
 assert(saves[0]=="settings-before-load.txt"&&saves[1]=="settings.txt");
 assert(EEPROM.writes.front()==std::make_pair(42,0));assert(EEPROM.writes.back()==std::make_pair(42,EEPROM_MAGIC));
 setsAction=2;reads.clear();requestSettingsPresetAction();serviceSettingsPresetAction();assert(reads[0]=="settings.txt");
 setsAction=3;requestSettingsPresetAction();serviceSettingsPresetAction();assert(EEPROM.data[43+13]==4&&EEPROM.data[104]==0&&EEPROM.data[113]==0&&EEPROM.data[109]==6&&samplePackID==1);
 // Rejected values and SD errors never touch EEPROM.
 auto invalid=stored;invalid.drive=7;EEPROM.writes.clear();assert(!applySettingsSnapshot(invalid)&&EEPROM.writes.empty());
 saveOk=false;assert(!applySettingsSnapshot(stored)&&EEPROM.writes.empty());saveOk=true;
 // A failed EEPROM write leaves the marker invalid so boot can restore the durable SD copy.
 EEPROM.fail=104;assert(!applySettingsSnapshot(stored)&&EEPROM.data[42]==0);
}
'''
for a,b in [('PRESENCE',presence),('APPLY',apply),('REQUEST',request),('SERVICE',service),('CONTROL',control),('RENDER',render)]:code=code.replace(a,b)
with tempfile.TemporaryDirectory(prefix='toern-settings-presets-') as tmp:
 p=Path(tmp);(p/'presets.cpp').write_text(code)
 cmd=['c++','-std=c++17','-fsanitize=address,undefined']
 sdk=Path('/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1')
 if sdk.exists():cmd+=['-isystem',str(sdk)]
 subprocess.run(cmd+['-I',str(root/'platformio'),str(p/'presets.cpp'),'-o',str(p/'presets')],check=True)
 subprocess.run([str(p/'presets')],check=True)
print('PASS: SETS controls, recording/audio guards, SAVE/LOAD/RESTORE/DEFAULT, rollback copy, physical layout preservation and EEPROM commit/failure boundary.')
