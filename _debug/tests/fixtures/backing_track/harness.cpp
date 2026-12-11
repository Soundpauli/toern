#include "Arduino.h"
#include "play_backing_track.h"
#include <cassert>
#include <iostream>

#include "toern_app_api.h"
using Color=CRGB;
Mode appsMenu={"APPS",{},{},{},{}};Mode *currentMode=nullptr;
unsigned maxX=32;
#define PROGMEM
#include "font_3x5.h"
bool oldButtons[4]={},isPressed[4]={},touchState[4]={},lastTouchState[4]={};
bool touch[5]={},waitForFourBars=true,subpatternSelector=false,subpatternReady=false;
bool instrumentPaused=false;
void onBackingTrackExit();
void switchMode(Mode *m) { onBackingTrackExit(); currentMode=m; }
void pause(bool) { instrumentPaused=true; }
void allOff() {} void samplePolyNoteOffAll(int) {} void releaseAllPolySynthVoices() {}
void stopSynthChannel(int) {} void pulseClockForceIdle() {} void stopSdPreviewForSdAccess() {}
bool readDebouncedTouch(int i) { return touch[i]; }
void noteUserActivity() {} void FastLEDclear() {} void FastLEDshow() {}
struct Pixel { int x,y,color; };
std::vector<Pixel> pixels;
void light(int x,int y,Color c) { pixels.push_back({x,y,c.value}); } void getIndicatorXPositions(int i,int &x,int &y,int &z) { static const int starts[]={4,11,19,26};x=starts[i-1];y=x+1;z=x+2; }
bool toernRegisterApp(ToernApp*) { return true; }
int appGetEncoder(int enc){return currentMode->pos[enc];}
bool appReadTouch(int pad){return touch[pad];}
bool appButtonHeld(int enc){return isPressed[enc];}
bool appButtonWas(int enc,uint8_t state){return oldButtons[enc]==state;}
void appSyncTouch(int pad,bool held){if(pad<4)touchState[pad]=lastTouchState[pad]=held;}
void appNoteActivity(){}
void appPrepareStandaloneAudio(){instrumentPaused=true;waitForFourBars=false;}
AudioStream *connectedStream=nullptr;
bool appConnectStereoOutput(AudioStream &stream){assert(!connectedStream);connectedStream=&stream;return true;}
void appDisconnectStereoOutput(AudioStream &stream){assert(connectedStream==&stream);connectedStream=nullptr;}
void appExitToApps(){switchMode(&appsMenu);}
int appMatrixWidth(){return maxX;}
void appClearLeds(){}void appShowLeds(){}
void appSetPixel(int x,int y,CRGB c){light(x,y,c);}
void appIndicatorPositions(int i,int &x,int &y,int &z){getIndicatorXPositions(i,x,y,z);}
int appGlyphWidth(unsigned char c){return c>=32&&c<=126?alphabet[c-32][0]:3;}
uint8_t appGlyphColumn(unsigned char c,int column){return alphabet[c-32][column+1];}
#include "toern_app_backing.ino"
static bool initialMode=(currentMode=&backingTrackMode,true);

void u16(std::vector<uint8_t>&v,unsigned n) { v.push_back(n);v.push_back(n>>8); }
void u32(std::vector<uint8_t>&v,unsigned n) { u16(v,n);u16(v,n>>16); }
void tag(std::vector<uint8_t>&v,const char *s) { v.insert(v.end(),s,s+4); }
std::vector<uint8_t> wav(int channels,int frames,int rate=44100) {
 std::vector<uint8_t> v;
 tag(v,"RIFF");u32(v,48+frames*channels*2);tag(v,"WAVE");
 tag(v,"fmt ");u32(v,16);u16(v,1);u16(v,channels);u32(v,rate);u32(v,rate*channels*2);u16(v,channels*2);u16(v,16);
 tag(v,"LIST");u32(v,4);tag(v,"TEST"); // Data starts at 56, not the usual 44.
 tag(v,"data");u32(v,frames*channels*2);
 for(int i=0;i<frames;i++) { u16(v,i%10000);if(channels==2)u16(v,-(i%10000)); }
 return v;
}
void file(const char *p,std::vector<uint8_t> bytes) { fs[p]=std::make_shared<Node>();fs[p]->bytes=std::move(bytes); }
void dir(const char *p,std::vector<std::string> entries) { fs[p]=std::make_shared<Node>();fs[p]->directory=true;fs[p]->entries=entries; }
void tick(int n=1) { for(int i=0;i<n;i++) { backingTrackAudio.update();backingTrackAudio.service(); } }
void button(int i) { uint8_t states[4]={};states[i]=1;handleBackingTrackButtons(states); }
void tap(int i) { touch[i]=true;checkBackingTrackTouches();touch[i]=false;checkBackingTrackTouches(); }
int main() {
 file("/stereo.wav",wav(2,100000));file("/mono.wav",wav(1,100000));
 assert(backingTrackAudio.open("/stereo.wav"));tick();
 assert(AudioStream::output[0][31]==31 && AudioStream::output[1][31]==-31);
 assert(backingTrackAudio.lengthMillis()==2267);
 backingTrackAudio.pause(true);auto position=backingTrackAudio.positionMillis();tick(3);assert(backingTrackAudio.positionMillis()==position);
 backingTrackAudio.pause(false);AudioStream::output[0].clear();AudioStream::output[1].clear();tick();
 assert(AudioStream::output[0][0]==128 && AudioStream::output[1][0]==-128);
 tick(1000);assert(backingTrackAudio.ended());
 assert(backingTrackAudio.positionMillis()==backingTrackAudio.lengthMillis());
 assert(backingTrackAudio.open("/mono.wav"));AudioStream::output[0].clear();AudioStream::output[1].clear();tick();
 assert(AudioStream::output[0]==AudioStream::output[1]);
 backingTrackAudio.pause(false);tick(1000);assert(backingTrackAudio.ended());
 file("/short-mono.wav",wav(1,1000));assert(backingTrackAudio.open("/short-mono.wav"));
 AudioStream::output[0].clear();AudioStream::output[1].clear();tick(20);
 assert(AudioStream::output[0]==AudioStream::output[1]);
 file("/bad.wav",wav(2,100,48000));assert(backingTrackAudio.open("/bad.wav"));tick();assert(backingTrackAudio.error());
 auto truncated=wav(2,100);truncated.pop_back();file("/truncated.wav",truncated);
 assert(backingTrackAudio.open("/truncated.wav"));tick();assert(backingTrackAudio.error());
 file("/empty.wav",wav(2,0));assert(backingTrackAudio.open("/empty.wav"));tick();assert(backingTrackAudio.error());
 // Invalid frame alignment must fail before the 16-bit decoder can underflow.
 auto odd=wav(2,100);odd[52]=143;odd[53]=1;file("/odd.wav",odd);
 assert(backingTrackAudio.open("/odd.wav"));tick();assert(backingTrackAudio.error());
 assert(!backingTrackAudio.open("/missing.wav"));
 // Real mode handlers: folder ordering, selection, transport, loop priority, exit.
 dir("/",{"/set"});dir("/set",{"/set/b.wav","/set/a.wav","/set/readme.txt"});
 file("/set/b.wav",wav(2,1000));file("/set/a.wav",wav(1,1000));file("/set/readme.txt",{});
 onBackingTrackEnter();assert(instrumentPaused && !waitForFourBars && connectedStream==&backingTrackAudio);
 uint8_t released[4]={};handleBackingTrackButtons(released);
 tap(2);assert(backingBrowser);while(backingScanning)serviceBackingTrack();
 button(3);assert(!strcmp(backingBrowserPath,"/set"));while(backingScanning)serviceBackingTrack();
 button(2);assert(!backingBrowser);while(backingScanning)serviceBackingTrack();
 assert(backingTrackCount==2 && !strcmp(backingTracks[0],"a.wav"));tick();
 backingTrackAudio.pause(true);auto still=backingTrackAudio.positionMillis();
 backingTrackMode.pos[1]+=100;showBackingTrackMode();assert(backingTrackAudio.positionMillis()==still);
 backingTrackAudio.pause(false);
 button(1);assert(backingRemaining);button(2);assert(backingTrackAudio.paused());button(2);assert(!backingTrackAudio.paused());
 tap(4);tap(3);assert(backingLoop && backingAutoNext);
 tick(20);serviceBackingTrack();assert(backingTrackIndex==0 && !backingTrackAudio.ended());
 tap(4);tick(20);serviceBackingTrack();assert(backingTrackIndex==1);
 tick(20);serviceBackingTrack();assert(backingTrackAudio.paused()); // No implicit folder loop.
 button(0);assert(backingTrackIndex==0);button(3);assert(backingTrackIndex==1);
 // Touch 2 is intentionally inactive in this exclusive mode.
 tap(1);assert(currentMode==&backingTrackMode);
 tick();tap(2);assert(backingBrowser && backingTrackAudio.paused());
 tap(0);assert(currentMode==&appsMenu && !backingTrackAudio.loaded() && !connectedStream);
 // An overfull folder must never produce a silently truncated playlist.
 currentMode=&backingTrackMode;onBackingTrackEnter();std::vector<std::string> many;
 for(int i=0;i<129;i++) { auto p="/large/"+std::to_string(i)+".wav";file(p.c_str(),wav(1,128));many.push_back(p); }
 dir("/large",many);strcpy(backingFolder,"/large");backingStartScan(true);
 while(backingScanning)serviceBackingTrack();
 assert(backingTrackCount==0 && !strcmp(backingMessage,"FULL!"));
 onBackingTrackExit();
 // Filename scrolls only its overflow, then reverses; changes start at offset 0.
 int left=0,right=0;
 auto bounds=[&]() { left=100;right=-1;for(auto p:pixels){left=min(left,p.x);right=max(right,p.x);} };
 // 'i' is one column in the real firmware font. Six i's occupy 11 pixels.
 clockMs=100;pixels.clear();backingText("iiiiii",1,8,12,UI_GREEN,0);bounds();assert(left==1 && right==7);
 clockMs=399;pixels.clear();backingText("iiiiii",1,8,12,UI_GREEN,0);bounds();assert(left==1);
 clockMs=400;pixels.clear();backingText("iiiiii",1,8,12,UI_GREEN,0);bounds();assert(left==2); // offset 1
 clockMs=450;pixels.clear();backingText("iiiiii",1,8,12,UI_GREEN,0);
 clockMs=500;pixels.clear();backingText("iiiiii",1,8,12,UI_GREEN,0);bounds();assert(right==8); // last glyph at edge
 clockMs=999;pixels.clear();backingText("iiiiii",1,8,12,UI_GREEN,0);bounds();assert(right==8);
 clockMs=1000;pixels.clear();backingText("iiiiii",1,8,12,UI_GREEN,0);bounds();assert(right==7); // offset 2: returning
 clockMs=1050;pixels.clear();backingText("iiiiii",1,8,12,UI_GREEN,0);
 clockMs=1100;pixels.clear();backingText("iiiiii",1,8,12,UI_GREEN,0);bounds();assert(left==1);
 pixels.clear();backingText("hi",1,8,12,UI_GREEN,0);bounds();assert(left==1);
 // The compact fixed clock fits all four digits, with no animation at any time.
 pixels.clear();backingText("99:59",17,32,12,UI_WHITE,3);auto fixed=pixels;bounds();assert(left==18 && right==32);
 clockMs=999999;pixels.clear();backingText("99:59",17,32,12,UI_WHITE,3);
 assert(pixels.size()==fixed.size());for(unsigned i=0;i<pixels.size();i++)assert(pixels[i].x==fixed[i].x && pixels[i].y==fixed[i].y);
 // Directory paths/entries use yellow; the USE action is separately green.
 backingBrowser=true;backingScanning=false;backingMessage=nullptr;backingFolderCount=1;
 strcpy(backingBrowserPath,"/set");strcpy(backingFolders[0],"band");backingFolderIndex=0;
 pixels.clear();showBackingTrackMode();bool yellowPath=false,yellowName=false,greenUse=false;
 for(auto p:pixels){if(p.color==UI_YELLOW.value && p.y>=12)yellowPath=true;if(p.color==UI_YELLOW.value && p.x<=16 && p.y>=6 && p.y<=10)yellowName=true;if(p.color==UI_GREEN.value && p.x>=19 && p.y>=6 && p.y<=10)greenUse=true;}
 assert(yellowPath && yellowName && greenUse);
 // No scrub icon over encoder 2 in player view.
 backingBrowser=false;pixels.clear();showBackingTrackMode();
 for(auto p:pixels)assert(!(p.y<=5 && p.x>=11 && p.x<=15));
 // Preferences restore the filename and flags without autoplay.
 strcpy(backingFolder,"/set");strcpy(backingTracks[0],"a.wav");strcpy(backingTracks[1],"b.wav");
 backingTrackCount=2;backingTrackIndex=1;backingLoop=true;backingAutoNext=true;backingRemaining=true;
 uint8_t preferences[385]={};backingApp.preferences->save(preferences);
 backingApp.preferences->load(nullptr);assert(!backingLoop&&!backingAutoNext&&!strcmp(backingFolder,"/"));
 backingApp.preferences->load(preferences);onBackingTrackEnter();while(backingScanning)serviceBackingTrack();
 assert(backingLoop&&backingAutoNext&&backingRemaining&&backingTrackIndex==1);
 assert(!strcmp(backingTracks[backingTrackIndex],"b.wav")&&!backingTrackAudio.loaded());onBackingTrackExit();
 std::cout << "Backing track audio and mode tests passed\n";
}
