"""Simulate delayed SD insertion, encoder interrupts and mixer attachment."""
from pathlib import Path
import subprocess, sys, tempfile

root = Path(__file__).resolve().parents[2] / 'platformio'
main = (root / 'toern.ino').read_text()
ui = (root / 'toern_ui.ino').read_text()
mixer = (root / 'apps/midimap/app.cpp').read_text()
audio = (root / 'audioinit.h').read_text()

def section(s, first, end):
    start = s.index(first)
    return s[start:s.index(end, start)]

code = r'''
#include <cassert>
#include <initializer_list>
#include <cstdint>
#include <cstring>
#define FLASHMEM
#define TOERN_REMOTE_CONTROL 1
constexpr int AUDIO_BLOCK_SAMPLES=128;
#include "src/toern_release.h"
#include "src/toern_page_detents.h"
PageDetents pageDetents, allPageDetents;
struct audio_block_t {int16_t data[128];} sample;
struct AudioPlayArrayResmp {
  bool playing=true,lastOutValid=true;
  int16_t lastOut[2]={32767,-32768},declickFrom[2];
  int declickLeft=0,updates=0,sent=0;
  bool isPlaying(){return playing;}
  audio_block_t *allocate(){return &sample;}
  void transmit(audio_block_t *b,int c){
    ++sent;
    assert(b->data[127]==0);
    for(int i=1;i<128;i++)assert(c?b->data[i]>=b->data[i-1]:b->data[i]<=b->data[i-1]);
  }
  void release(audio_block_t*){}
  virtual void update(){updates++;}
};
''' + section(audio,'class ReloadableVoice','// Audio Processing Nodes') + r'''
uint32_t now=0xfffffff0u, lastUpdate=0, RefreshTime=30;
uint32_t millis(){return now;}
int attempts=0,invalidations=0,displays=0,migrations=0;
bool drawNoSD_hasRun=false,inserted=false;
struct {bool begin(int){++attempts;return inserted;}} SD;
struct {bool isPlaying(){return false;}} playSdWav1;
constexpr int INT_SD=1,UI_RED=1;
void stopSdPreviewForSdAccess(){}void cancelPlaybackAutosave(){}
void FastLEDclear(){}void drawText(const char*,int,int,int){}
void FastLEDshow(){++displays;}void noteUserActivity(){}
void sampleBrowserInvalidate(){++invalidations;}
void migrateSdLibraryFolders(){++migrations;}
''' + section(ui,'FLASHMEM static bool drawNoSD()','FLASHMEM void drawBase()') + r'''
int recoveryCount=0;
constexpr int INT_PIN=27, LOW=0;
bool held=false,fnHeld=false,injected=false,remote=false;
int digitalRead(int){return held?0:1;}
int toernI2cRecoveries(){return recoveryCount;}
bool appPanelTurnPending(){return injected;}
bool remotePanelTurnPending(){return remote;}
bool scanPanel(bool modeChangedGlobal=false){
''' + section(main,'  static uint32_t lastScan = 0, lastRecovery','  for (int i = 0; i < NUM_ENCODERS; i++)') + r'''
  return scan;
}
bool connected=false;
unsigned drainPasses=0;
struct Port {
  int pending=0,reads=0;
  bool read(){++reads;if(!pending)return false;--pending;return true;}
};
void connect(Port *port) {
''' + section(mixer,'  if (!connected) {','  for (unsigned budget = 0; budget < 16 && port->read()') + r'''
}
struct {int pos[4]={1,8,1,1};} grid, *currentMode=&grid;
struct {int page=2;} gridTurns;
namespace i2cEncoderLibV2 { constexpr unsigned RMAX=32,RMIN=16; }
struct TestEncoder {
  uint8_t status=0;
  uint8_t readStatus(){return status;}
  int value=1;
  void writeCounter(int32_t v){value=v;}
} Encoder[4];
bool childLockEnabled=false;
bool hasNotes[9]={false,true,true,true,true,true,true,true,true};
int effectivePageCount(){return 8;}
bool subpatternSelector=false, pageTurnActive=true;
int fnPageTicks=0, editpage=1;
int fnTurnPage(int ticks){
  int pageRequest=0;
  fnPageTicks=ticks;
''' + section(main,'    if (fnPageTicks && pageTurnActive','    if (pageRequest && pageTurnActive') + r'''
  if(pageRequest) editpage=pageRequest;
  return editpage;
}
void noteUserActivityForTurn(){}
#define noteUserActivity noteUserActivityForTurn
int turn(int i, int ticks, bool physicalPage=true, bool fnTurn=false, bool allowEncWrite=true){
  int pageRequest=0;
  int rawValue=Encoder[i].value+=ticks;
''' + section(main,'    if (physicalPage && i == gridTurns.page','#if TOERN_REMOTE_CONTROL\n    remoteApplyEncoderTurn') + r'''
  if(pageRequest) rawValue=Encoder[i].value=pageRequest;
  return currentMode->pos[i]=rawValue;
}
#undef noteUserActivity
int main(){
  assert(turn(2,1)==1 && turn(2,0)==1 && turn(2,1)==2);
  assert(turn(2,5)==4 && turn(2,1)==5);
  assert(turn(2,1)==5 && turn(2,-1)==5 && turn(2,-1)==4);
  assert(turn(2,1)==4 && turn(2,0,true,true)==4 && turn(2,1)==4);
  assert(turn(2,1,true,false,false)==4 && turn(2,0)==5);
  assert(turn(2,1)==5);
  Encoder[2].value=currentMode->pos[2]=8;
  assert(turn(2,1)==8 && turn(2,1,false)==9);
  Encoder[1].value=8;
  assert(turn(1,1)==9);

  pageDetents.reset();
  currentMode->pos[2]=Encoder[2].value=1;
  hasNotes[3]=hasNotes[4]=hasNotes[6]=hasNotes[8]=false;
  assert(turn(2,2)==2 && turn(2,1)==2 && turn(2,1)==5 && turn(2,2)==7);
  assert(turn(2,2)==7 && turn(2,-4)==2 && turn(2,-2)==1 && turn(2,-2)==1);
  currentMode->pos[2]=Encoder[2].value=4;
  assert(turn(2,-2)==2 && turn(2,4)==7);
  Encoder[2].value=currentMode->pos[2]=2;
  Encoder[2].status=i2cEncoderLibV2::RMAX;
  assert(turn(2,0)==2 && turn(2,0)==5);
  Encoder[2].status=0xff;
  assert(turn(2,0)==5 && turn(2,0)==5);
  Encoder[2].status=0;
  assert(turn(2,2)==7);
  memset(hasNotes,0,sizeof(hasNotes));
  assert(turn(2,-8)==7 && turn(2,2)==7);
  fnHeld=true;
  for(int n=1;n<8;n++){assert(fnTurnPage(1)==n);assert(fnTurnPage(1)==n+1);}
  assert(fnTurnPage(2)==8 && fnTurnPage(-4)==6);
  subpatternSelector=true;assert(fnTurnPage(2)==6);subpatternSelector=false;
  childLockEnabled=true;assert(fnTurnPage(-2)==6);childLockEnabled=false;
  fnHeld=false;assert(fnTurnPage(2)==6);

  assert(!drawNoSD()&&attempts==1&&displays==1);
  for(unsigned i=1;i<1000;i++){++now;assert(!drawNoSD());}
  assert(attempts==1&&!migrations);inserted=true;++now;
  assert(drawNoSD()&&attempts==2&&migrations==1&&invalidations==1);
  assert(drawNoSD()&&attempts==2);
  now=0xfffffff8u;assert(scanPanel(true));
  for(unsigned i=1;i<16;++i){++now;assert(!scanPanel());}
  ++now;assert(scanPanel());assert(!scanPanel());
  held=true;assert(scanPanel());held=false;
  injected=true;assert(scanPanel());injected=false;
  remote=true;assert(scanPanel());remote=false;
  fnHeld=true;assert(scanPanel());fnHeld=false;assert(scanPanel());
  ++recoveryCount;assert(scanPanel());assert(!scanPanel());
  for(int backlog:{0,1,100,399,999}){
    connected=false;Port port{backlog};int passes=0;
    while(!connected){
      int before=port.reads;connect(&port);++passes;
      assert(port.reads-before<=16&&passes<=25);
    }
    assert(port.pending==0||backlog>400);
  }
  ReloadableVoice voice;
  voice.prepareRelease();voice.playing=false;voice.update();
  assert(voice.sent==2&&!voice.lastOutValid);
  voice.update();assert(voice.sent==2&&voice.updates==1);
  voice.lastOutValid=voice.playing=true;voice.prepareRelease();voice.update();
  assert(voice.declickLeft==64&&voice.declickFrom[1]==-32768&&voice.updates==2);
}
'''
with tempfile.TemporaryDirectory() as tmp:
    src=Path(tmp)/'budget.cpp'
    src.write_text(code)
    flags=['-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1'] if sys.platform=='darwin' else []
    subprocess.run(['c++','-std=c++17','-fsanitize=address,undefined',*flags,'-I',root,src,'-o',src.with_suffix('')],check=True)
    subprocess.run([src.with_suffix('')],check=True)
print('PASS: SD insertion and rollover, encoder fallback and injection, bounded mixer drain, release and retrigger')
