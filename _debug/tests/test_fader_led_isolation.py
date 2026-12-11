"""Run actual fader init/LED paths: faders present, dark startup, no runtime LED I/O."""
from pathlib import Path
import subprocess,tempfile,sys
root=Path(__file__).resolve().parents[2]/'platformio';source=(root/'toern.ino').read_text()
def function(signature):
 a=source.index(signature);b=source.index('{',a)+1;depth=1
 while depth:
  depth+=(source[b]=='{')-(source[b]=='}');b+=1
 return source[a:b]
code=r'''
#include <cassert>
#include <cstdint>
#include <algorithm>
#include "toern_hardware.h"
#define FLASHMEM
#define AudioNoInterrupts() (void)0
constexpr int NEOSLIDER_COUNT=4,NEOSLIDER_NUM_LEDS=4,NEOSLIDER_LED_BRIGHTNESS=255,INT_PIN=27,LOW=0;
constexpr uint8_t SS_NEOPIXEL_BASE=14,SS_NEOPIXEL_SPEED=2,SS_NEOPIXEL_BUF_LENGTH=3,SS_NEOPIXEL_PIN=1,SS_NEOPIXEL_BUF=4,SS_NEOPIXEL_SHOW=5,SS_NEOSLIDER_LED_PIN=14;
unsigned probes=0,ledWrites=0,blackouts=0,shows=0;
struct CRGB {uint8_t r=0,g=0,b=0;CRGB(unsigned r=0,unsigned g=0,unsigned b=0):r(r),g(g),b(b){}void nscale8(unsigned){}static const CRGB Black;};
const CRGB CRGB::Black{};
CRGB col[9],neoSliderLeds[4][4];
void fill_solid(CRGB *p,unsigned n,CRGB value){for(unsigned i=0;i<n;++i)p[i]=value;}
CRGB neoSliderPlasticCompensated(CRGB c){return c;}
template<class T>T constrain(T x,T a,T b){return std::clamp(x,a,b);}
int digitalRead(int){return 1;}
void delay(unsigned){}
struct Seesaw {
 bool begin(uint8_t){probes++;return true;}
 void getProdDatecode(uint16_t *p,uint8_t*,uint8_t*,uint8_t*){*p=5295;}
 void writeReg8(uint8_t,uint8_t,uint8_t){ledWrites++;}
 void writeReg(uint8_t,uint8_t reg,uint8_t *buf,unsigned len){
  ledWrites++;
  if(reg==SS_NEOPIXEL_BUF){for(unsigned i=0;i<len;++i)assert(buf[i]==0);blackouts++;}
  if(reg==SS_NEOPIXEL_SHOW)shows++;
 }
}neoSliderSS[4];
uint8_t neoSliderAddrs[4]={0x30,0x31,0x32,0x33},neoSliderVoiceCh[4]={1,2,3,4};
bool neoSliderAnyPresent=false,neoSliderPresent[4]{},neoSliderMuteLatched[4]{},neoSliderInMuteDz[4]{},neoSliderInFullDz[4]{},neoSliderControllerOverride[4]{},neoSliderOverlayActive[4]{};
int neoSliderLastVol[4]{},neoSliderLedVolShown[4]{},neoSliderLedVolWanted[4]{};
float neoSliderVelScale[4]{},neoSliderLastVelNorm[4]{};
unsigned neoSliderActiveUntil[4]{};
struct {bool isPlaying(){return false;}}playSdWav1;
FUNCTIONS
int main(){
 assert(exttouch&&neoSlidersEnabled&&!neoSliderLedsEnabled);
 initNeoSlider();assert(probes==4&&neoSliderAnyPresent&&blackouts==4&&shows==4);
 const auto bootWrites=ledWrites;
 for(int i=0;i<4;i++){assert(isNeoSliderEnabled(i)&&neoSliderPresent[i]);neoSliderLedVolWanted[i]=16;neoSliderShowLeds(i);neoSliderUpdateLeds(i,16);}
 for(int n=0;n<100;n++)neoSliderFlushPendingLeds();
 assert(ledWrites==bootWrites&&blackouts==4&&shows==4);
}
'''.replace('FUNCTIONS','\n'.join(function(s) for s in ['static inline bool isNeoSliderEnabled(', 'FLASHMEM static void neoSliderShowLeds(', 'FLASHMEM static void neoSliderUpdateLeds(', 'static void neoSliderFlushPendingLeds() {','FLASHMEM void initNeoSlider() {']))
with tempfile.TemporaryDirectory(prefix='toern-fader-led-isolation-') as tmp:
 p=Path(tmp);(p/'test.cpp').write_text(code)
 flags=['-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1'] if sys.platform=='darwin' else []
 subprocess.run(['c++','-std=c++17','-fsanitize=address,undefined','-DTOERN_EXT_TOUCH=1',*flags,'-I',str(root),str(p/'test.cpp'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
print('PASS: all four faders detected/enabled; one startup blackout each; zero runtime LED transfers.')
