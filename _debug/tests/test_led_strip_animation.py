"""Exercise the real strip animation: complete coverage, late fade and no idle flashes."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
mock = r'''
#pragma once
#include <cstdint>
#include <algorithm>
#include <cmath>
struct CHSV {uint8_t hue,sat,val;CHSV(uint8_t h=0,uint8_t s=0,uint8_t v=0):hue(h),sat(s),val(v){}};
struct CRGB {
 uint8_t r=0,g=0,b=0;
 CRGB(unsigned r=0,unsigned g=0,unsigned b=0):r(r),g(g),b(b){}
 CRGB(CHSV c){
  float h=c.hue/256.f*6,s=c.sat/255.f,v=c.val;int sector=int(h);float f=h-sector,p=v*(1-s),q=v*(1-s*f),t=v*(1-s*(1-f));
  switch(sector%6){case 0:r=v;g=t;b=p;break;case 1:r=q;g=v;b=p;break;case 2:r=p;g=v;b=t;break;case 3:r=p;g=q;b=v;break;case 4:r=t;g=p;b=v;break;default:r=v;g=p;b=q;}
 }
 static const CRGB Black;
 void nscale8(uint8_t n){r=(unsigned(r)*(n+1))>>8;g=(unsigned(g)*(n+1))>>8;b=(unsigned(b)*(n+1))>>8;}
 CRGB& operator+=(const CRGB& c){r=std::min(255,int(r)+c.r);g=std::min(255,int(g)+c.g);b=std::min(255,int(b)+c.b);return *this;}
};
const CRGB CRGB::Black{};
CHSV rgb2hsv_approximate(CRGB c){
 float hi=std::max({c.r,c.g,c.b}),lo=std::min({c.r,c.g,c.b}),d=hi-lo,h=0;
 if(d){if(hi==c.r)h=(c.g-c.b)/d;else if(hi==c.g)h=(c.b-c.r)/d+2;else h=(c.r-c.g)/d+4;h/=6;if(h<0)h+=1;}
 return CHSV(uint8_t(h*256),hi?uint8_t(d/hi*255):0,uint8_t(hi));
}
constexpr int SHORTEST_HUES=0;
CHSV blend(CHSV a,CHSV b,uint8_t weight,int){
 if(!a.sat)a.hue=b.hue;if(!b.sat)b.hue=a.hue;
 int delta=int(b.hue)-a.hue;if(delta>127)delta-=256;if(delta< -128)delta+=256;
 return CHSV(a.hue+delta*weight/255,((255-weight)*a.sat+weight*b.sat)/255,((255-weight)*a.val+weight*b.val)/255);
}
'''
harness = r'''
#include <cassert>
#include <cmath>
#include <algorithm>
#include <FastLED.h>
using std::min;
using std::max;
using std::abs;
template<class T>T constrain(T x,T a,T b){return std::clamp(x,a,b);}
#define DMAMEM
#define FLASHMEM
unsigned long clockMs=0;
unsigned long millis(){return clockMs;}
bool isNowPlaying=true;
CRGB col[15];
struct AudioAnalyzePeak { bool available(){return true;} float read(){return 1.0f;} }peakOutput;
#include "STRIP_SOURCE"
void frame(){clockMs+=33;updateLedStrip();}
void black(){for(const auto& p:stripLeds)assert(p.r==0 && p.g==0 && p.b==0);}
int main(){
 col[1]=CRGB(255,0,0);col[2]=CRGB(0,0,255);col[3]=CRGB(0,255,0);col[11]=CRGB(255,255,255);
 for(int length:{1,2,7,30,60,144,256}){
  ledStripLength=length;initLedStrip();setLedStripEnabled(true);isNowPlaying=true;
  // Even loud audio alone must not light either end (or any idle pixel).
  for(int n=0;n<10;++n){frame();black();}
  for(unsigned ch:{0,9,10,12,15,16,255})onNoteTriggered(ch);
  frame();black();
  onNoteTriggered(1);
  unsigned peaks[256]{};
  for(int n=0;n<400;++n){
   frame();
   for(int j=0;j<length;++j){
    assert(stripLeds[j].g==0 && stripLeds[j].b==0);
    peaks[j]=std::max(peaks[j],unsigned(stripLeds[j].r));
   }
  }
  black();
  for(int j=0;j<length;++j){
   assert(peaks[j]>0); // Includes the first and last LED, even at 256 pixels.
   if(j<=length*.9f)assert(peaks[j]==255);
   else{
    const float gain=(length-j)/(length-length*.9f);
    assert(std::abs(int(peaks[j])-int(255*gain))<=1);
    assert(peaks[j]<peaks[j-1]);
   }
  }
 }
 // Dense triggers must not continually replace waves before they reach the end.
 ledStripLength=256;initLedStrip();bool farEndLit=false;
 for(int n=0;n<400;++n){
  onNoteTriggered(1);
  bool emitted=false;for(const auto& r:ripples)emitted|=r.active && r.position==0;
  assert(emitted);frame();farEndLit|=stripLeds[255].r>0;
 }
 assert(farEndLit);
 // Even a completely saturated pool emits immediately; no end-of-strip wait.
 for(auto& r:ripples){r.active=true;r.position=10;r.channelCount=1;r.channels[0]=1;}
 ripples[0].position=200;clockMs+=60;onNoteTriggered(1);
 assert(ripples[0].active && ripples[0].position==0);
 for(int i=1;i<MAX_RIPPLES;++i)assert(ripples[i].position==10);
 // All supported pulse lengths still visit every pixel, including length 1.
 for(unsigned length:{1,2,5,32}){
  initLedStrip();setLedStripGap(0);setLedStripPulseLength(length);onNoteTriggered(1);
  unsigned peaks[256]{};
  for(int n=0;n<400;++n){frame();for(int j=0;j<256;++j)peaks[j]=std::max(peaks[j],unsigned(stripLeds[j].r));}
  for(int j=0;j<256;++j){assert(peaks[j]>0);if(j<=230)assert(peaks[j]==255);}
 }
 // GAP suppresses only triggers inside the requested clear edge-to-edge spacing.
 initLedStrip();setLedStripPulseLength(4);setLedStripGap(5);onNoteTriggered(1);onNoteTriggered(1);
 auto activeCount=[](){int n=0;for(const auto& r:ripples)n+=r.active;return n;};
 assert(activeCount()==1);
 while(ripples[0].position<9){onNoteTriggered(1);assert(activeCount()==1);frame();}
 onNoteTriggered(1);assert(activeCount()==2);
 setLedStripGap(0);onNoteTriggered(1);assert(activeCount()==3);
 setLedStripPulseLength(0);assert(!getLedStripEnabled());black();
 setLedStripPulseLength(12);assert(getLedStripEnabled());
 // MIX OFF preserves unblended voice colours, including already-merged waves.
 initLedStrip();setLedStripMixEnabled(true);onNoteTriggered(1);onNoteTriggered(2);setLedStripMixEnabled(false);frame();
 assert(stripLeds[0].r==0 && stripLeds[0].g==0 && stripLeds[0].b==255);
 initLedStrip();onNoteTriggered(1);onNoteTriggered(2);assert(activeCount()==2);frame();
 assert(stripLeds[0].r==0 && stripLeds[0].g==0 && stripLeds[0].b==255);
 setLedStripMixEnabled(true);
 // Merging retains voice colours, without adding a white/green background.
 initLedStrip();onNoteTriggered(1);onNoteTriggered(2);frame();
 assert(stripLeds[0].r>30 && stripLeds[0].g<10 && stripLeds[0].b>30);
 // Both simultaneous voices and separate overlapping waves retain chroma.
 initLedStrip();onNoteTriggered(2);onNoteTriggered(3);frame();
 assert(stripLeds[0].r<10 && stripLeds[0].g>30 && stripLeds[0].b>30);
 initLedStrip();onNoteTriggered(2);frame();clockMs+=60;onNoteTriggered(3);frame();
 assert(stripLeds[1].r<10 && stripLeds[1].g>10 && stripLeds[1].b>10);
 setLedStripEnabled(false);black();setLedStripEnabled(true);frame();black();
 onNoteTriggered(1);frame();isNowPlaying=false;frame();black();isNowPlaying=true;frame();black();
 // Whole-strip pulses are uniform, retrigger immediately and mix same-beat voices.
 initLedStrip();setLedStripWholePulse(true);setLedStripGap(0);setLedStripPulseLength(6);onNoteTriggered(1);frame();
 for(const auto& p:stripLeds)assert(p.r==255&&p.g==0&&p.b==0);
 frame();assert(stripLeds[0].r<255&&stripLeds[0].r==stripLeds[255].r);
 onNoteTriggered(1);frame();assert(stripLeds[0].r==255&&stripLeds[255].r==255);
 initLedStrip();onNoteTriggered(2);onNoteTriggered(3);assert(activeCount()==1);frame();
 for(const auto& p:stripLeds)assert(p.r<10&&p.g>30&&p.b>30);
 for(int n=0;n<10;++n)frame();black();
 // A positive whole-strip gap still holds after the previous pulse has gone dark.
 initLedStrip();setLedStripPulseLength(4);setLedStripGap(5);onNoteTriggered(1);
 for(int n=0;n<5;++n)frame();black();onNoteTriggered(1);assert(activeCount()==0);
 for(int n=0;n<5;++n)frame();onNoteTriggered(1);assert(activeCount()==1);
 setLedStripWholePulse(false);black();assert(activeCount()==0);setLedStripGap(0);setLedStripPulseLength(12);
 // BOTH: full-bright ripples over a dim, uniform, voice-coloured pulse.
 initLedStrip();setLedStripMode(2);setLedStripPulseLength(6);onNoteTriggered(1);frame();
 assert(stripLeds[0].r==255&&stripLeds[255].r>0&&stripLeds[255].r<=64);
 unsigned bg=stripLeds[255].r;frame();assert(stripLeds[255].r<bg);
 for(int n=0;n<6;++n)frame();assert(stripLeds[255].r==0);
 bool travelling=false;for(int j=5;j<30;++j)travelling|=stripLeds[j].r>0;assert(travelling);
 onNoteTriggered(1);frame();assert(stripLeds[255].r>0);
 initLedStrip();onNoteTriggered(2);onNoteTriggered(3);frame();
 assert(stripLeds[255].r<10&&stripLeds[255].g>0&&stripLeds[255].b>0);
 setLedStripMode(0);black();assert(getLedStripMode()==0);
 // White is still allowed when it is the actual assigned voice colour.
 onNoteTriggered(11);frame();assert(stripLeds[0].r==255 && stripLeds[0].g==255 && stripLeds[0].b==255);
}
'''.replace('STRIP_SOURCE', str(root / 'platformio/toern_leds.ino'))
with tempfile.TemporaryDirectory(prefix='toern-strip-animation-') as tmp:
    tmp = Path(tmp)
    (tmp / 'FastLED.h').write_text(mock)
    (tmp / 'strip.cpp').write_text(harness)
    command = ['c++', '-std=c++17', '-fsanitize=address,undefined', '-fno-omit-frame-pointer']
    sdk = Path('/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1')
    if sdk.exists():
        command += ['-isystem', str(sdk)]
    subprocess.run(command + ['-I', str(tmp), str(tmp / 'strip.cpp'), '-o', str(tmp / 'strip')], check=True)
    subprocess.run([str(tmp / 'strip')], check=True)
print('PASS: every LED, 90% full colour / 10% fade, no idle white glow, palette bounds, hue-mixed voices, whole-strip pulses, combined coloured background/ripples, retriggers/gaps and restart clearing.')
