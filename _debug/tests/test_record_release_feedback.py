"""Exercise real capture shutdown and release presentation before SD persistence."""
from pathlib import Path
import subprocess, tempfile, sys
root=Path(__file__).resolve().parents[2]/'platformio'
source=(root/'toern_record.ino').read_text()+'\n'+(root/'toern_helpers.ino').read_text()+'\n'+(root/'toern.ino').read_text()
def function(signature):
    start=source.index(signature);end=source.index('{',start)+1;depth=1
    while depth:
        depth+=(source[end]=='{')-(source[end]=='}');end+=1
    return source[start:end]
stop=function('void stopFastRecord() {')
# Run the capture shutdown through its presentation, before file-system work.
shutdown=stop[:stop.index('  // Reset recording start beat tracking')]+ '}\n'
assert stop.index('presentRecordingStopped();') < stop.index('queueVoiceTake(')
assert 'SD.' not in stop and 'copySampleToSamplepack0(' not in stop
progress='\n'.join(function(sig) for sig in ('static bool captureFrameDue() {','static void showCaptureMatrix() {','static void showFastRecordProgress() {'))
ramstop=function('void stopRecordingRAM(int fnr, int snr) {')
assert 'SD.' not in ramstop and 'queueVoiceTake(' in ramstop
ramstop=ramstop[:ramstop.index('  // Publish RAM')]+'}\n'
code=r'''
#include <cassert>
#include <cstdint>
#include <cstring>
#include <array>
#include <deque>
using std::size_t;
#define FLASHMEM
constexpr size_t AUDIO_BLOCK_SAMPLES=128,FASTREC_MAX_SAMPLES=512;
bool fastRecordActive=true,isRecording=false,isNowPlaying=false;
bool recordingBorderArmed=true,pendingStartFastRecord=false,fastRecWaitRelease=false,pendingStopFastRecord=false;
bool on1QueueStarted=false,on1Published=false;void publishOn1Take(){assert(false);}
uint8_t fastRecordChannel=1;
constexpr int maxFiles=9;
size_t fastRecWriteIndex[9]{};int16_t sampled[9][FASTREC_MAX_SAMPLES]{};
unsigned fastDropRemaining=0;
struct Queue {
 bool active=true;std::deque<std::array<int16_t,128>> blocks;
 unsigned captured(){return 0;}
 unsigned available(){return blocks.size();}
 int16_t* readBuffer(){return blocks.front().data();}
 void freeBuffer(){blocks.pop_front();}
 void end(){active=false;}
}queue1;
bool inputMuted=false;
void setInputMonitorGain(float value){assert(value==0);inputMuted=true;}
constexpr size_t BUFFER_SAMPLES=270;
int16_t recBuffer[BUFFER_SAMPLES]={};
size_t recWriteIndex=0;
int recRamDropRemaining=0;
void stopRecordingRAM(int,int);
void applySpkrHardware(){}
int draw=0,singleMode=1,otherMode=2;int *currentMode=&draw;
unsigned long now=2,lastUpdate=2,RefreshTime=30,lastUserActivityMs=0;
unsigned long millis(){return now;}
static volatile bool noteFullPending;
''' + function('static void noteFullNotice() {') + '\n' + function('static bool noteFullVisible() {') + r'''
int fullLabels=0;
constexpr int UI_RED=1;
void drawCenteredOverlayLabel(const char *label,int color){assert(strcmp(label,"FULL")==0 && color==UI_RED);++fullLabels;}
unsigned SCB_ICSR=0;
constexpr int ICON_CLOCK=1,UI_BLUE=255;unsigned maxX=16,maxY=16;
struct CRGB {static constexpr int Black=0;int r,g,b;CRGB(int r,int g,int b):r(r),g(g),b(b){}};
unsigned recordingFill=0,recordingCursor=0;
int leds[512]{},recordingGrid[512]{};
unsigned beatForUI=3,matrixFrames=0,progressPixels=0;
void light(unsigned x,unsigned y,CRGB color){
 if(y>1&&y<maxY){assert(x==3);return;}
 assert(x>=1&&x<=maxX&&(y==1||y==maxY));assert(color.r==255);
 if(y==maxY&&color.g==100)++progressPixels;
 if(y==1)assert(color.g==(isNowPlaying&&x==3?180:0));
}
struct Matrix{void showLeds(int b){assert(b==42&&!queue1.available());++matrixFrames;}} matrix;
struct {Matrix& operator[](int i){assert(i==0);return matrix;}int getBrightness(){return 42;}} FastLED;
int blackPixels=0;
void light(int x,int y,int color){
 assert(!fastRecordActive&&color==CRGB::Black);
 int left=(int(maxX)-7)/2+1,top=int(maxY)-(int(maxY)-7)/2;
 assert(x>=left-1&&x<=left+7&&y>=top-7&&y<=top+1);
 blackPixels++;
}
int frames=0,baseDraws=0,timerDraws=0,icons=0;
void FastLEDclear(){assert(false && "Release feedback must preserve the grid");}
void showIconsAt(int icon,int color,int x,int y){assert(icon==ICON_CLOCK&&color==UI_BLUE);assert(x==(int(maxX)-7)/2+1&&y==(int(maxY)-7)/2);icons++;}
void drawBase(){assert(!fastRecordActive&&!queue1.active&&queue1.blocks.empty());baseDraws++;}
void drawTriggers(){}
void drawTimer(){timerDraws++;}
void FastLEDshow(){assert(!fastRecordActive&&!isRecording);assert(millis()-lastUpdate>RefreshTime);frames++;}
FUNCTIONS
int main(){
 for(unsigned width:{16u,32u})for(int mode=0;mode<2;mode++)for(bool playing:{false,true}){
  maxX=width;
  currentMode=mode?&singleMode:&draw;isNowPlaying=playing;
  frames=baseDraws=timerDraws=icons=blackPixels=0;lastUpdate=now;
  fastRecordActive=true;recordingBorderArmed=true;fastRecordChannel=1;fastRecWriteIndex[1]=0;
  queue1.active=true;inputMuted=false;fastDropRemaining=0;
  for(int b=0;b<2;b++){std::array<int16_t,128> data;for(int i=0;i<128;i++)data[i]=b*128+i-128;queue1.blocks.push_back(data);}
  presentRecordingStopped();assert(frames==0);
  matrixFrames=progressPixels=recordingFill=0;
  now+=100;showFastRecordProgress();assert(!matrixFrames); // Queue wins.
  flushAudioQueueToRAM();showFastRecordProgress();
  assert(matrixFrames==1&&progressPixels==maxX/2);
  now+=99;showFastRecordProgress();assert(matrixFrames==1);
  now++;showFastRecordProgress();assert(matrixFrames==1); // No redraw without change.
  noteFullNotice();fullLabels=0;showFastRecordProgress();
  assert(fullLabels==1 && matrixFrames==2 && fastRecordActive && isNowPlaying==playing);
  now+=1249;assert(noteFullVisible());now++;showFastRecordProgress();assert(matrixFrames==3 && fullLabels==1);
  // A final block arrives during the matrix transfer.
  queue1.blocks.push_back({});
  stopFastRecord();assert(frames==1&&baseDraws==1&&icons==1&&blackPixels==81&&timerDraws==(playing?1:0));
  assert(inputMuted&&!recordingBorderArmed&&!pendingStartFastRecord&&fastRecWaitRelease);
  assert(fastRecWriteIndex[1]==384);
  for(int i=0;i<256;i++)assert(sampled[1][i]==i-128); // Final PCM is unchanged.
 }
 for(int invalid:{0,9,11,15,255}) {
    fastRecordActive=true;fastRecordChannel=invalid;queue1.active=true;pendingStopFastRecord=false;
    flushAudioQueueToRAM();assert(pendingStopFastRecord);
    showFastRecordProgress();stopFastRecord();assert(!queue1.active&&!fastRecordActive);
 }
 int previous=frames;SCB_ICSR=1;presentRecordingStopped();assert(frames==previous);
 SCB_ICSR=0;isRecording=true;presentRecordingStopped();assert(frames==previous);
 isRecording=false;currentMode=&otherMode;presentRecordingStopped();assert(frames==previous);
 // The last 14 slots cannot hold a full 128-sample block. Stop once and
 // discard overflow without recursing or touching memory beyond the buffer.
 isRecording=true;queue1.active=true;
 for(int i=0;i<3;i++)queue1.blocks.push_back({});
 flushAudioQueueToRAM2();
 assert(!isRecording&&!queue1.active&&!queue1.available()&&recWriteIndex==256);
}
'''.replace('FUNCTIONS', function('static bool validFastVoice(unsigned ch) {')+'\n'+progress+'\n'+function('void flushAudioQueueToRAM2() {')+'\n'+ramstop+ function('void flushAudioQueueToRAM() {')+'\n'+function('void presentRecordingStopped() {')+'\n'+shutdown)
with tempfile.TemporaryDirectory(prefix='toern-record-release-') as tmp:
    path=Path(tmp);(path/'test.cpp').write_text(code)
    flags=['-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1'] if sys.platform=='darwin' else []
    subprocess.run(['c++','-std=c++17','-fsanitize=address,undefined',*flags,str(path/'test.cpp'),'-o',str(path/'test')],check=True)
    subprocess.run([str(path/'test')],check=True)
print('PASS: capture queue stops before release redraw; final PCM retained; centered blue clock bypasses throttle before SD work; capture/ISR guards preserved.')
