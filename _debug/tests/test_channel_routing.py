"""Exercise real routing UI, persistence and old/new SD backup recovery."""
from pathlib import Path
import subprocess,tempfile,sys
root=Path(__file__).resolve().parents[2]/'platformio'
menu=(root/'toern_menu.ino').read_text()
main=(root/'toern.ino').read_text()
def main_function(signature):
 start=main.index(signature);end=main.index('{',start)+1;depth=1
 while depth:
  depth+=(main[end]=='{')-(main[end]=='}');end+=1
 return main[start:end]
def function(name):
 import re
 m=re.search(r'^(?:FLASHMEM )?(?:static )?[^\n]*\b'+name+r'\([^\n]*\) \{',menu,re.M)
 assert m,name
 start=m.start();end=menu.index('{',start)+1;depth=1
 while depth:
  depth+=(menu[end]=='{')-(menu[end]=='}');end+=1
 return menu[start:end]
graph=(root/'audioinit.h').read_text()
assert 'patchCustomSplitLeft(channelMixLeft,0,splitSelectLeft,1)' in graph
assert 'patchCustomSplitRight(channelMixRight,0,splitSelectRight,1)' in graph
assert 'patchUsbBusR(splitSelectLeft, 0, usbMixR, 2)' in graph
assert 'patchUsbBusL(splitSelectRight, 0, usbMixL, 2)' in graph
assert 'patchCord227(mixer_stereoR, 0, phantomBassR, 0)' in graph
assert 'patchCord228(mixer_stereoL, 0, phantomBassL, 0)' in graph
assert 'patchPhantomR(phantomBassR, 0, i2s1, 0)' in graph
assert 'patchPhantomL(phantomBassL, 0, i2s1, 1)' in graph
assert 'patchCordUsb0(usbMixR, 0, usb1, 0)' in graph
assert 'patchCordUsb1(usbMixL, 0, usb1, 1)' in graph
a=menu.index('    case 36: { // enc1 voice');b=menu.index('\n    case ',a+15)
ui=menu[a:b]
code=r'''
#include <cassert>
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <cstdio>
#include <algorithm>
#include <string>
#include <map>
#include "toern_channel_routing.h"
#define FLASHMEM
#define HEX 16
#define O_WRITE 1
#define O_CREAT 2
#define O_TRUNC 4
#define FILE_READ 0
#include "toern_settings_snapshot.h"
#define constrain(x,a,b) std::clamp(x,a,b)
constexpr unsigned SETTINGS_EEPROM_BLOCK_LEN=60,EEPROM_SP0_STATE_COUNT=8,EEPROM_SP0_STATE_ADDR=200,EEPROM_SAMPLEPACK_ADDR=0,EEPROM_DATA_START=43,EEPROM_CHANNEL_ROUTES=62;
constexpr unsigned MIX_GAIN_MAX=20,MIX_GAIN_UNITY=10;
const char *SETTINGS_BACKUP_PATH="settings.txt",*SETTINGS_BACKUP_TMP_PATH="settings.tmp",*SETTINGS_BACKUP_HEADER="TOERN_SETTINGS_V1";
char g_settingsBackupReadLine[512];
std::map<std::string,std::string> files;
struct File {
 std::string *data=nullptr;size_t pos=0;
 operator bool()const{return data;}
 bool available(){return data&&pos<data->size();}
 int read(){return available()?uint8_t((*data)[pos++]):-1;}
 void close(){}void flush(){}size_t write(const uint8_t *bytes,size_t n){data->append((const char*)bytes,n);return n;}
 void print(const char *s){*data+=s;}
 void println(const char *s){print(s);*data+='\n';}
 void println(unsigned n,int base=10){char b[32];snprintf(b,sizeof(b),base==16?"%X":"%u",n);println(b);}
};
struct Card {
 bool exists(const char *p){return files.count(p);}
 bool remove(const char *p){return files.erase(p)>0;}
 bool rename(const char *a,const char *b){if(!files.count(a))return false;files[b]=files[a];files.erase(a);return true;}
 File open(const char *p,int mode){if(mode){files[p].clear();return {&files[p]};}return exists(p)?File{&files[p]}:File{};}
}SD;
struct Eeprom {
 uint8_t bytes[1400]{};unsigned writes=0;
 uint8_t read(unsigned p){return bytes[p];}
 void update(unsigned p,uint8_t v){bytes[p]=v;writes++;}
 void get(unsigned p,unsigned &v){memcpy(&v,bytes+p,sizeof(v));}
}EEPROM;
toern_app_preferences::Store appPreferencesStore;
bool isNowPlaying=false,fastRecordActive=false,isRecording=false,channelRoutesPending=false;
unsigned dirty=0,gainUpdates=0,routeUpdates=0;
uint32_t channelOutputRoutes=0xffffffffu;
uint8_t triggerChannel=0;uint8_t getSidechainVoice(){return triggerChannel;}
unsigned channelRouteSelection=0;
int8_t stereoChannel=0;
void stopSdPreviewIfPlaying(){}
void sdIoYield(){}
void markSettingsBackupDirty(){dirty++;}
void applyChannelOutputGains(){gainUpdates++;}
void applyStereoChannelRouting();
namespace toern_audio {struct StateGuard {}; }
struct AudioStream {bool enabled=false;float gains[4]{};void enable(bool b){enabled=b;}void gain(unsigned i,float v){assert(i<4);gains[i]=v;}};
AudioStream channelMixLeft,channelMixRight,mixer1,mixer2,mixer_stereoL,mixer_stereoR,usbMixL,usbMixR;
AudioStream splitSelectLeft,splitSelectRight;
float outputDriveGain(){return 1;}float headphoneVolumeLinear(){return .5f;}
bool usbSmpPreview=false;
void saveSingleModeToEEPROM(int index,int value){EEPROM.update(EEPROM_DATA_START+index,value);}
struct EncoderMock {
 int min=0,max=0,counter=0;
 void writeMin(int v){min=v;}void writeMax(int v){max=v;}void writeCounter(int v){counter=v;}
}Encoder[3];
struct Mode {unsigned pos[4]{};}mode,backingTrackMode,set_Wav,*currentMode=&mode;
bool stereoChMenuFirstEnter=true;int lastStereoCh=-1,setting=36;
bool toernAppMutesMainBus(){return currentMode==&backingTrackMode;}
uint8_t restoredLedStripSettings[3]={},restoredOutputDrive=0,restoredCodecBass=0,outputDriveDb=0,codecBassEnabled=0;
unsigned getLedStripPulseLength(){return 6;}unsigned getLedStripGap(){return 0;}
bool getLedStripMixEnabled(){return true;}unsigned getLedStripMode(){return 0;}
bool validLedStripSettings(const uint8_t *bytes){return bytes[0]>=1&&bytes[0]<=32&&bytes[1]<=64&&bytes[2]<=5;}
FUNCTIONS
void menuTick(){auto redrawMain=[](int){};switch(36){UI}}
int main(){
 for(auto ch:toern_routing::channels)assert(toern_routing::side(0xffffffffu,ch)==(ch<=3?toern_routing::Left:toern_routing::Right));
 menuTick();assert(Encoder[2].max==3&&stereoChannel==0);
 mode.pos[2]=3;menuTick();assert(stereoChannel==3&&Encoder[0].max==10&&Encoder[1].max==2&&mode.pos[1]==0);
 mode.pos[1]=1;menuTick();assert(toern_routing::side(channelOutputRoutes,1)==toern_routing::Right);
 mode.pos[0]=10;menuTick();assert(channelRouteSelection==10&&mode.pos[1]==1);
 mode.pos[1]=0;menuTick();assert(toern_routing::side(channelOutputRoutes,14)==toern_routing::Left);
 mode.pos[0]=4;menuTick();mode.pos[1]=2;menuTick();assert(toern_routing::side(channelOutputRoutes,5)==toern_routing::Both);
 assert(channelMixLeft.enabled&&channelMixRight.enabled);
 assert(splitSelectLeft.gains[0]==0&&splitSelectLeft.gains[1]==1);
 assert(splitSelectRight.gains[0]==0&&splitSelectRight.gains[1]==1);
 assert(mixer_stereoR.gains[2]==.5f&&mixer_stereoL.gains[2]==.5f&&mixer_stereoR.gains[0]==0&&mixer_stereoR.gains[1]==0);
 triggerChannel=14;menuTick();mode.pos[0]=10;menuTick();assert(Encoder[1].max==3);
 mode.pos[1]=3;menuTick();assert(toern_routing::outputSide(channelOutputRoutes,14,14)==toern_routing::SidechainOnly);
 assert(toern_routing::outputSide(channelOutputRoutes,14,1)==toern_routing::Left);
 triggerChannel=1;menuTick();assert(Encoder[1].max==2&&mode.pos[1]==0);
 triggerChannel=14;menuTick();assert(Encoder[1].max==3&&mode.pos[1]==3);
 assert(toern_routing::assignOutput(channelOutputRoutes,5,toern_routing::SidechainOnly,14)==channelOutputRoutes);
 const auto wanted=channelOutputRoutes;auto writes=EEPROM.writes;
 isNowPlaying=true;flushChannelRouteSettings();assert(EEPROM.writes==writes&&channelRoutesPending);
 isNowPlaying=false;fastRecordActive=true;flushChannelRouteSettings();assert(EEPROM.writes==writes);
 fastRecordActive=false;flushChannelRouteSettings();assert(!channelRoutesPending&&EEPROM.writes==writes+4);
 uint32_t reloaded=0;for(unsigned i=0;i<4;i++)reloaded|=uint32_t(EEPROM.read(EEPROM_DATA_START+EEPROM_CHANNEL_ROUTES+i))<<(8*i);
 assert(reloaded==wanted);
 mode.pos[2]=0;menuTick();assert(!channelMixLeft.enabled&&!channelMixRight.enabled);
 assert(splitSelectLeft.gains[0]==1&&splitSelectLeft.gains[1]==0&&splitSelectRight.gains[0]==1&&splitSelectRight.gains[1]==0);
 assert(mixer_stereoR.gains[0]==.5f&&mixer_stereoL.gains[0]==.5f&&mixer_stereoR.gains[1]==1);
 mode.pos[2]=3;menuTick();assert(channelOutputRoutes==wanted);
 currentMode=&backingTrackMode;applyStereoChannelRouting();assert(mixer_stereoR.gains[2]==0&&usbMixR.gains[2]==0);
 currentMode=&set_Wav;usbSmpPreview=false;applyStereoChannelRouting();
 assert(usbMixR.gains[1]==0&&mixer_stereoR.gains[1]==1&&mixer_stereoL.gains[1]==1);
 usbSmpPreview=true;applyStereoChannelRouting();assert(usbMixR.gains[1]==1&&usbMixL.gains[1]==1);
 stereoChannel=2;currentMode=&mode;applyStereoChannelRouting();
 assert(mixer_stereoR.gains[1]==0&&mixer_stereoL.gains[1]==0&&mixer_stereoR.gains[2]==.5f);
 currentMode=&set_Wav;applyStereoChannelRouting();
 assert(mixer_stereoR.gains[1]==1&&mixer_stereoL.gains[1]==1&&mixer_stereoR.gains[2]==.5f&&usbMixR.gains[1]==1);
 currentMode=&mode;applyStereoChannelRouting();assert(mixer_stereoR.gains[1]==0&&mixer_stereoL.gains[1]==0);
 stereoChannel=3;currentMode=&mode;applyStereoChannelRouting();
 currentMode=&mode;
 for(unsigned i=0;i<60;i++)EEPROM.bytes[43+i]=1;
 EEPROM.bytes[43+23]=3;
 assert(writeSettingsBackupToSD());auto original=files["settings.txt"];
 uint8_t block[60],sp0[8];unsigned pack=0;uint32_t routes=0;
 assert(readSettingsBackupFromSD(pack,block,60,sp0,8,routes));assert(routes==wanted&&block[23]==3);
 // Construct a historical V1 file, then exercise the actual legacy migration reader.
 uint8_t payload[72]={};memcpy(payload,&pack,4);memcpy(payload+4,block,60);memcpy(payload+64,sp0,8);
 char hexPayload[145];encodeHexBytes(payload,72,hexPayload,sizeof(hexPayload));
 char legacy[512];snprintf(legacy,sizeof(legacy),"TOERN_SETTINGS_V1\nLEN=72\nCRC=%08X\nDATA=%s\n",crc32_compute(payload,72),hexPayload);
 std::string base=legacy;
 uint8_t routeBytes[4];for(unsigned i=0;i<4;++i)routeBytes[i]=wanted>>(8*i);
 char routeHex[9];encodeHexBytes(routeBytes,4,routeHex,sizeof(routeHex));
 char extension[80];snprintf(extension,sizeof(extension),"ROUTE=%s\nRCRC=%08X\n",routeHex,crc32_compute(routeBytes,4));
 original=base+extension;
 auto offset=original.find("ROUTE=");assert(offset!=std::string::npos);
 files["settings.txt"]=original.substr(0,offset); // Historical backup: default mapping.
 assert(readLegacySettingsSnapshot("settings.txt",pack,block,60,sp0,8,routes)&&routes==0xffffffffu);
 files["settings.txt"]=original;files["settings.txt"][offset+6]=original[offset+6]=='0'?'1':'0';
 assert(readLegacySettingsSnapshot("settings.txt",pack,block,60,sp0,8,routes)&&routes==0xffffffffu); // Bad extension CRC never changes routing.
 files["settings.txt"]=original;auto dataAt=original.find("DATA=")+5;files["settings.txt"][dataAt]='Z';
 assert(!readLegacySettingsSnapshot("settings.txt",pack,block,60,sp0,8,routes));
}
'''.replace('FUNCTIONS','\n'.join(function(n) for n in ['crc32_update','crc32_compute','readLine','hexNibble','decodeHexBytes','encodeHexBytes','readLegacySettingsSnapshot','normalizeLegacyMenu','readSettingsSnapshot','recoverSettingsSnapshot','saveSettingsSnapshot','captureSettingsSnapshot','writeSettingsBackupToSD','readSettingsBackupFromSD','flushChannelRouteSettings'])+'\n'+main_function('FLASHMEM void selectChannelOutputRouting() {')+'\n'+main_function('FLASHMEM void applyStereoChannelRouting() {')).replace('UI',ui)
with tempfile.TemporaryDirectory(prefix='toern-channel-routing-') as tmp:
 p=Path(tmp);(p/'test.cpp').write_text(code)
 flags=['-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1'] if sys.platform=='darwin' else []
 subprocess.run(['c++','-std=c++17','-fsanitize=address,undefined',*flags,'-I',str(root/'src'),str(p/'test.cpp'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
print('PASS: channel routing UI, independent L/R/Both assignments, deferred EEPROM, backup roundtrip, historical backup and corrupt extension handling.')
