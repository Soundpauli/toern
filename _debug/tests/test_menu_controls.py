"""Exercise actual PREVIEW/LEDS/SWAP controls, rendering and button routing."""
from pathlib import Path
import subprocess,tempfile,sys
root=Path(__file__).resolve().parents[2]
menu=(root/'platformio/toern_menu.ino').read_text();main=(root/'platformio/toern.ino').read_text()
def case(start,end):
 a=menu.index(start);return menu[a:menu.index(end,a)]
def block(text,start):
 a=text.index(start);b=text.index('{',a)+1;depth=1
 while depth:depth+=(text[b]=='{')-(text[b]=='}');b+=1
 return text[a:b]
render='\n'.join([case('    case 29: { // PREV:','    case 30:'),case('    case 71: { // LEDS - Matrix LED brightness (3..255,','    case 38:'),case('    case 67: {\n      const uint8_t from','    case 61:')])
control=case('    case 29: { // PREV - audition','    case 30:')
apply=case('      case 67:\n        if (swapFromChoice','      case 1:')
a=menu.index('static const uint8_t swapVoices');state=menu[a:menu.index('extern void swapChannelNotes',a)]
a=main.index('  // SWAP: encoder 1 applies;');a=main.index('  if (',a)
dispatch=block(main,main[a:main.index('{',a)])
code=r'''
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>
#include <algorithm>
struct CRGB{unsigned r,g,b;constexpr CRGB(unsigned a=0,unsigned c=0,unsigned d=0):r(a),g(c),b(d){}};
const CRGB UI_WHITE(120,120,120),UI_GREEN(0,120,0),UI_RED(120,0,0),UI_YELLOW(120,120,0);
CRGB col[16]={};
uint32_t CRGBToUint32(CRGB c){return(c.r<<16)|(c.g<<8)|c.b;}
CRGB getIndicatorColor(char c){return c=='Y'?UI_YELLOW:UI_WHITE;}
CRGB normalizeToMaxBrightness(CRGB c){return c;}
CRGB currentMenuParentTextColor(){return UI_WHITE;}
template<class T>T constrain(T n,T a,T b){return std::clamp(n,a,b);}
struct Mode{int pos[4]={};}menuMode;Mode &menu=menuMode;Mode *currentMode=&menu;
struct Knob{int lo=-1,hi=-1,counter=-1;uint32_t rgb=0;void writeMin(int32_t v){lo=v;}void writeMax(int32_t v){hi=v;}void writeCounter(int32_t v){counter=v;}void writeRGBCode(uint32_t v){rgb=v;}}Encoder[4];
int maxX=32,previewTriggerMode=0;
extern const int PREVIEW_MODE_ON=0,PREVIEW_MODE_PRESS=1,PREVIEW_MODE_SYNC=2;
bool prevMenuFirstEnter=true,previewModeLabelVisible=false;
uint8_t ledBrightness=64;
unsigned pixels=0,swaps=0;std::vector<std::string>labels;
int marks[5]={};char colors[5]={};int setting=67,savedSlot=-1,savedValue=-1;
uint8_t currentButtonStates[4]={};
void drawMenuText(const char *s,int,int,CRGB){labels.push_back(s);}
void drawMenuValue(const char *s,int,int,CRGB){if(*s)labels.push_back(s);}
void light(int,int,CRGB){++pixels;}
void drawMenuIndicator(char,char c,int enc){++marks[enc];colors[enc]=c;Encoder[enc-1].rgb=c=='X'?0x0000ff:c=='G'?0x00ff00:c=='R'?0xff0000:0xffff00;}
void drawLargeIndicatorCustom(CRGB c,int enc){++marks[enc];Encoder[enc-1].rgb=CRGBToUint32(c);}
void saveSingleModeToEEPROM(int slot,int8_t value){savedSlot=slot;savedValue=value;}
void redrawMain(int){}void menuRequestFullRedraw(){}
unsigned long millis(){return 100;}
STATE
void swapChannelNotes(uint8_t from,uint8_t to,int8_t a,int8_t b){assert(from==1&&to==11&&a==2&&b==-1);++swaps;}
void switchMenu(int pos){switch(pos){APPLY}}
int getCurrentMenuMainSetting(){return setting;}
bool match_buttons(const uint8_t *s,int a,int b,int c,int d){return s[0]==a&&s[1]==b&&s[2]==c&&s[3]==d;}
void buttons(){DISPATCH}
void controls(){switch(29){CONTROL}}
void render(int item){labels.clear();pixels=0;for(auto &n:marks)n=0;for(auto &c:colors)c=0;switch(item){RENDER}}
int main(){
 for(int initial=0;initial<=2;++initial){
  previewTriggerMode=initial;prevMenuFirstEnter=true;controls();
  assert(Encoder[1].lo==0&&Encoder[1].hi==0&&Encoder[2].lo==0&&Encoder[2].hi==2);
  assert(menu.pos[2]==initial);menu.pos[1]=99;controls();assert(previewTriggerMode==initial);
  const int next=(initial+1)%3;menu.pos[2]=next;controls();
  assert(previewTriggerMode==next&&savedSlot==20&&savedValue==next);
  render(29);assert(marks[2]==0&&marks[3]==1);
  assert((labels==std::vector<std::string>{"PREVIEW",next==0?"ON":next==1?"PRSS":"SYNC"}));
 }
 for(int width:{16,32})for(int level:{3,64,255}){
  maxX=width;ledBrightness=level;render(71);
  assert(pixels==0&&labels.size()==2&&labels[0]=="LEDS"&&labels[1]==std::to_string(level));
  assert(marks[3]==1&&colors[3]==(level==64?'Y':'W'));
 }
 swapFromChoice=0;swapToChoice=8;swapOctaves[0]=2;swapOctaves[1]=-1;
 render(67);assert(marks[1]==1&&colors[1]=='G'&&marks[4]==1&&colors[4]=='X'&&Encoder[3].rgb==0x0000ff);
 currentButtonStates[3]=1;buttons();assert(swaps==0&&currentMode==&menu);
 currentButtonStates[3]=0;currentButtonStates[0]=1;buttons();assert(swaps==1&&swapLastAt==100&&currentMode==&menu);
 swapToChoice=swapFromChoice;buttons();assert(swaps==1);
}
'''
for key,value in [('STATE',state),('APPLY',apply),('DISPATCH',dispatch),('CONTROL',control),('RENDER',render)]:code=code.replace(key,value)
with tempfile.TemporaryDirectory() as folder:
 p=Path(folder);(p/'test.cpp').write_text(code)
 flags=['-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1'] if sys.platform=='darwin' else []
 subprocess.run(['c++','-std=c++17','-fsanitize=address,undefined',*flags,str(p/'test.cpp'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
print('PASS: PREVIEW encoder/indicator 3 and persistence, numeric-only LEDS, SWAP encoder-1 apply, blue navigation and encoder-4 no-op.')
