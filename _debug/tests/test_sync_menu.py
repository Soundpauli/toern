"""Exercise real SYNC rendering, encoder banks, persistence and hold transport."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[2]
source=(root/'platformio/toern_menu.ino').read_text()
main=(root/'platformio/toern.ino').read_text()
def function(text,prefix):
 a=text.index(prefix);b=text.index('{',a)+1;depth=1
 while depth:depth+=(text[b]=='{')-(text[b]=='}');b+=1
 return text[a:b]
def cases(start,end):
 a=source.index(start);return source[a:source.index(end,a)]
helper=function(source,'static bool syncDelayHasEffect(')
render=cases('    case 45: // SYNC - Transport delay','    case 50:')
control=cases('    case 45: { // SYNC - SNC1/SNC2','    case 50:')
a=main.index('  // SNC1/SNC2: encoder 2 long press');a=main.index('  if (',a)
hold=function(main,main[a:main.index('{',a)])
code=r'''
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <algorithm>
using CRGB=int;
const int UI_GREEN=1,UI_RED=2,UI_YELLOW=3;
template<class T>T constrain(T n,T a,T b){return std::clamp(n,a,b);}
struct Mode{int pos[4]={};}mode;Mode &menu=mode;Mode *currentMode=&mode;
struct Knob{int lo=-1,hi=-1,counter=-1;void writeMin(int32_t v){lo=v;}void writeMax(int32_t v){hi=v;}void writeCounter(int32_t v){counter=v;}}Encoder[4];
int8_t transportSendDelayMs=0,transportRcveDelayMs=0;
bool MIDI_CLOCK_SEND=false,MIDI_TRANSPORT_RECEIVE=false,analogExt=false,analogEnabled=true,menuFirstEnter=true;
bool getAnalogInEnabled(){return analogEnabled;}bool getAnalogExtClock(){return analogExt;}
CRGB currentMenuParentTextColor(){return 0;}
std::string label,value;CRGB valueColor=0,arrowColor=0;
int textPixelWidth_3x5(const char *s){return strlen(s)*4-1;}
void drawMenuText(const char *s,int x,int y,CRGB c){
 assert(y==10);if(!strcmp(s,"SYNC"))label=s;else{label+=" ";label+=s;arrowColor=c;assert(x>16);}
}
void drawMenuValue(const char *s,int,int,CRGB c){value=s;valueColor=c;}
int marks[5]={};char markColors[5]={};
void drawMenuIndicator(char,char c,int enc){++marks[enc];markColors[enc]=c;}
int saves=0,savedSlot=-1,savedValue=0,redraws=0;
void saveTransportDelayToEEPROM(int slot,int8_t value){++saves;savedSlot=slot;savedValue=value;}
void redrawMain(int){++redraws;}
bool inMidiSubmenu=true,isNowPlaying=false;uint8_t currentButtonStates[4]={},oldButtons[4]={};
unsigned long now=2000,playStartTime=0;unsigned plays=0,pauses=0;
unsigned long millis(){return now;}
int getCurrentMenuMainSetting(){return 45;}
bool match_buttons(const uint8_t *s,int a,int b,int c,int d){return s[0]==a&&s[1]==b&&s[2]==c&&s[3]==d;}
bool was_buttons_0000(const uint8_t *s){return match_buttons(s,0,0,0,0);}
void play(bool fromStart){assert(fromStart);isNowPlaying=true;playStartTime=now;++plays;}
void pause(bool skip){assert(!skip);isNowPlaying=false;++pauses;}
HELPER
void render(){switch(45){RENDER}}
void controls(int setting=45){switch(45){CONTROL}}
void buttons(){HOLD}
int main(){
 for(int clock=0;clock<2;++clock)for(int receive=0;receive<2;++receive)
 for(int analog=0;analog<2;++analog)for(int enabled=0;enabled<2;++enabled)
 for(int edit=0;edit<2;++edit)for(int offset:{-20,0,20}){
  MIDI_CLOCK_SEND=clock;MIDI_TRANSPORT_RECEIVE=receive;analogExt=analog;analogEnabled=enabled;
  mode.pos[2]=edit;transportSendDelayMs=transportRcveDelayMs=offset;
  bool active=((edit==0&&offset>=0)||(edit==1&&offset<0))?bool(clock):(clock?bool(receive):(!analog||enabled));
  for(auto &m:marks)m=0;
  render();assert(label==(edit==0?"SYNC >":"SYNC <")&&arrowColor==UI_YELLOW);
  assert(value==(active?std::to_string(offset):"0"));assert(valueColor==(!active||edit==1?UI_RED:UI_GREEN));
  assert(marks[1]==0&&marks[2]==1&&marks[3]==1&&markColors[3]=='Y');
  assert(markColors[2]==(valueColor==UI_GREEN?'G':'R'));
  assert(transportSendDelayMs==offset&&transportRcveDelayMs==offset);
 }
 transportSendDelayMs=20;transportRcveDelayMs=-10;mode.pos[2]=0;menuFirstEnter=true;
 controls();assert(Encoder[1].lo==0&&Encoder[1].hi==254&&mode.pos[1]==147);
 assert(Encoder[2].lo==0&&Encoder[2].hi==1&&mode.pos[2]==0&&saves==0);
 mode.pos[2]=1;controls();assert(mode.pos[1]==117&&saves==0);
 mode.pos[1]=254;controls();assert(savedSlot==31&&savedValue==127&&transportRcveDelayMs==127&&saves==1);
 mode.pos[2]=0;controls();assert(mode.pos[1]==147&&saves==1);
 mode.pos[1]=0;controls();assert(savedSlot==29&&savedValue==-127&&transportSendDelayMs==-127&&saves==2);
 currentButtonStates[2]=2;buttons();assert(plays==0);currentButtonStates[2]=0;
 currentButtonStates[1]=2;buttons();assert(isNowPlaying&&plays==1);
 buttons();assert(pauses==0);now+=1001;buttons();assert(!isNowPlaying&&pauses==1);
}
'''
for key,value in [('HELPER',helper),('RENDER',render),('CONTROL',control),('HOLD',hold)]:code=code.replace(key,value)
with tempfile.TemporaryDirectory() as folder:
 p=Path(folder);(p/'test.cpp').write_text(code)
 flags=['-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1'] if Path('/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1').exists() else []
 subprocess.run(['c++','-std=c++17','-fsanitize=address,undefined',*flags,str(p/'test.cpp'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
print('PASS: SYNC value/hold on encoder 2, yellow direction on encoder 3, matching text/indicators, bank reloads, signed persistence and all transport modes.')
