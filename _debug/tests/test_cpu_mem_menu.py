"""Exercise production CPU+MEM metrics, selector range and Teensy RAM1 accounting."""
from pathlib import Path
import subprocess,sys,tempfile
root=Path(__file__).resolve().parents[2]
menu=(root/'platformio/toern_menu.ino').read_text()
def function(prefix):
 a=menu.index(prefix);b=menu.index('{',a)+1;depth=1
 while depth:depth+=(menu[b]=='{')-(menu[b]=='}');b+=1
 return menu[a:b]
functions='\n'.join(function(prefix) for prefix in [
 'static unsigned ram1HeadroomKilobytes(', 'static int computeReverbUsagePercent()',
 'static int computeAudioUsedPercent()', 'static int computeAudioFreeBlocks()',
 'FLASHMEM static void drawEtcRamPage()',
])
a=menu.index('    case 52: { // CPU+MEM - encoder');control=menu[a:menu.index('    case 72:',a)]
code=r'''
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cmath>
#include <string>
#include <algorithm>
#define FLASHMEM
#define TOERN_AUDIO_MEMORY_BLOCKS 96
using std::max;
template<class T>T constrain(T n,T a,T b){return std::clamp(n,a,b);}
using CRGB=int;constexpr CRGB UI_GREEN=1,UI_YELLOW=2,UI_RED=3;
constexpr int REVERB=0,maxfilterResolution=32;
struct{int filter_settings[15][1]={};}SMP;
int etcRamMetric=0,lastEtcRamEnc=-1,usedBlocks=10,peakBlocks=20;float audioCpu=34;
int AudioMemoryUsage(){return usedBlocks;}int AudioMemoryUsageMax(){return peakBlocks;}
float AudioProcessorUsage(){return audioCpu;}
unsigned ram1=112;
unsigned computeRam1HeadroomKB(){return ram1;}
CRGB currentMenuParentTextColor(){return 0;}
std::string label,value;CRGB valueColor=0;unsigned markers=0;
int textPixelWidth_3x5(const char *s){return std::string(s).size()*4;}
void drawText(const char *s,int x,int y,CRGB){assert(y==10);if(x==2)label=s;else{assert(x==18&&label=="RAM1"&&std::string(s)=="FREE");label+=" FREE";}}
void drawMenuValue(const char *s,int x,int y,CRGB c){assert(x==2&&y==3);value=s;valueColor=c;}
void drawMenuIndicator(char,char,int enc,bool a,bool b){assert(enc==3&&!a&&!b);++markers;}
struct Mode{unsigned pos[4]={};}mode;Mode *currentMode=&mode;
struct Knob{int lo=-1,hi=-1,counter=-1;void writeMin(int32_t n){lo=n;}void writeMax(int32_t n){hi=n;}void writeCounter(int32_t n){counter=n;}}Encoder[4];
bool menuFirstEnter=true;unsigned redraws=0;
void menuRequestFullRedraw(){}void redrawMain(int){++redraws;}
FUNCTIONS
void controls(int setting=52){switch(setting){CONTROL}}
int main(){
 constexpr uintptr_t base=0x20000000u,kb=1024u;
 assert(ram1HeadroomKilobytes(base+128*kb,base+256*kb,base+256*kb)==128);
 assert(ram1HeadroomKilobytes(base+128*kb,base+256*kb,base+240*kb)==112);
 assert(ram1HeadroomKilobytes(base+128*kb,base+256*kb,base+240*kb-1)==111);
 assert(ram1HeadroomKilobytes(base+128*kb,base+256*kb,base+300*kb)==128);
 assert(ram1HeadroomKilobytes(base+128*kb,base+256*kb,base+100*kb)==0);
 assert(ram1HeadroomKilobytes(base+100*kb,base+512*kb,base+508*kb)==408);
 assert(ram1HeadroomKilobytes(base-1,base+256*kb,base+240*kb)==0);
 assert(ram1HeadroomKilobytes(base+128*kb,base+512*kb+1,base+240*kb)==0);
 controls();assert(Encoder[2].lo==0&&Encoder[2].hi==4&&currentMode->pos[2]==0);
 drawEtcRamPage();assert(label=="AUDIO"&&value=="20%"&&valueColor==UI_GREEN);
 usedBlocks=peakBlocks=96;drawEtcRamPage();assert(value=="100%"&&valueColor==UI_RED);
 for(auto &voice:SMP.filter_settings)voice[REVERB]=32;
 currentMode->pos[2]=1;controls();drawEtcRamPage();assert(label=="REVERB"&&value=="100%"&&valueColor==UI_YELLOW);
 currentMode->pos[2]=2;controls();drawEtcRamPage();assert(label=="FREE"&&value=="0 BLK"&&valueColor==UI_RED);
 usedBlocks=10;drawEtcRamPage();assert(value=="86 BLK"&&valueColor==UI_GREEN);
 currentMode->pos[2]=3;controls();drawEtcRamPage();assert(label=="CPU"&&value=="34%");
 audioCpu=130;drawEtcRamPage();assert(value=="130%"&&valueColor==UI_RED);
 currentMode->pos[2]=4;controls();drawEtcRamPage();assert(label=="RAM1 FREE"&&value=="112KB"&&valueColor==UI_GREEN);
 ram1=25;drawEtcRamPage();assert(value=="25KB"&&valueColor==UI_RED);
 assert(etcRamMetric==4&&redraws==4&&markers>0);
}
'''.replace('FUNCTIONS',functions).replace('CONTROL',control)
with tempfile.TemporaryDirectory() as folder:
 p=Path(folder);(p/'test.cpp').write_text(code)
 flags=['-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1'] if sys.platform=='darwin' else []
 subprocess.run(['c++','-std=c++17','-fsanitize=address,undefined',*flags,str(p/'test.cpp'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
print('PASS: full CPU+MEM labels/units, five-metric selector, audio peak/free/CPU values and RAM1 free-headroom accounting including instruction/data/stack allocation.')
