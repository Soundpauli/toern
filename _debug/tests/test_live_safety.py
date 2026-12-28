"""Run firmware battery, SD failure, recording arm and TX saturation paths on host."""
from pathlib import Path
import subprocess, sys, tempfile

root = Path(__file__).resolve().parents[2] / 'platformio'
main = (root / 'toern.ino').read_text()
preview = (root / 'toern_sample.ino').read_text()
record = (root / 'toern_record.ino').read_text()
uart = (root / 'src/toern_midi_serial.h').read_text()

def section(s, start, end):
    i = s.index(start)
    return s[i:s.index(end, i)]

code = r'''
#include <cassert>
#include <cmath>
#include <cstdint>
#include <algorithm>
#include <initializer_list>
#include "src/toern_fast_record.h"
using std::min;
#define DMAMEM
#define FLASHMEM
#define A16 16
#define constrain(v,a,b) std::clamp(v,a,b)
uint32_t now, reads;
int raw;
uint32_t millis(){return now;}
int analogRead(int){++reads;return raw;}
''' + '\n'.join(line for line in main.splitlines() if line.startswith('#define BATT_')) + '\n' + section(main,'static int batteryPercentFromAdc','// True when no USB') + section(main,'// Renderers only consume','FLASHMEM void checkEncoders') + r'''
void batch(uint32_t start) {
  unsigned before=reads;
  for(unsigned i=0;i<8;i++){
    now=start+i;serviceBattery();serviceBattery();
    assert(reads==before+i+1);
  }
}
struct File {
  int result=0;
  bool open=true;
  operator bool()const{return open;}
  int read(uint8_t*,int){return result;}
  void close(){open=false;}
};
bool previewIsPlaying=true,sampleIsLoaded=true;
struct {void stop(){previewIsPlaying=false;}bool isPlaying(){return previewIsPlaying;}} playSdWav1;
int16_t sampled[9][128];
void rememberWholePeaks(const char*){assert(false);}
void publishWholePreviewCache(){assert(false);}
void feedWholePreviewPeaks(int16_t*,uint32_t){assert(false);}
void sdIoYield(){}
''' + section(preview,'struct WholeFilePreview {','static float g_wholePeakCache') + section(preview,'static void stopWholeFilePreview() {','static void publishWholePreviewCache') + section(preview,'static void serviceWholeFilePreview(uint32_t maxBytes) {','static void startWholeFilePreview') + r'''
constexpr int maxFiles=9,maxX=16,maxY=16,maxlen=33,defaultVelocity=100,NOTE_MIDI_PITCH_NONE=255;
struct {int channel,velocity,midiPitch,probability,condition;} note[maxlen][maxY+1]{};
struct {unsigned currentChannel=11,x=6;} GLOB;
unsigned recordingStartBeat=1,beatForUI=4,recChannelClear=5,fastRecWriteIndex[9],fastRecordChannel;
bool fastRecordActive,isRecording,paintMode,freshPaint,unpaintMode,pressed[4],preventPaintUnpaint;
bool isNowPlaying=true,recordingBorderArmed,pendingStartFastRecord,on1QueueStarted;
unsigned armedFastVoice=2,fastDropRemaining=7,stopped=0;
constexpr int SMP_FAST_REC=5,FAST_DROP_BLOCKS=8;
struct {
 bool active=false;int blocks=0;
 void begin(){active=true;clear();} void clear(){blocks=0;} void end(){active=false;}
 int available(){return blocks;}
} queue1;
bool toernAppPausesSequencer(){return false;}
void cancelFastArm(){pendingStartFastRecord=false;}
unsigned appRecordStep(unsigned s){return s;}
void updateLastPage(){}void presentRecordingBorder(){}
void samplePolyStopAll(int ch){stopped=ch;}
constexpr int LOW=0;void digitalWriteFast(int pin,int level){assert(pin==30&&level==LOW);}
void applySpkrHardware(){}void setInputMonitorGain(int){}int recInputMonitorGain(){return 0;}
''' + section(main,'static bool validFastVoice','static void cancelFastArm') + section(record,'void startFastRecord() {','// --------------------\nvoid flushAudioQueueToRAM') + '''
void boundary(){
''' + section(main,'      // No display, SD or pattern edits here.', '\n    }\n  }') + r'''
}
#define IMXRT_LPUART5 port
#define LPUART_CTRL_TIE 1
struct {int CTRL,DATA;} port;
void __disable_irq(){}void __enable_irq(){}
bool canLoadNormByte(){return false;}
unsigned lpuart5TxCount(){return 1;}
uint8_t normTxBuf[512],rtTxHead,rtTxTail;
uint16_t normTxHead=510,normTxTail=510;
bool clockPulseActive;
unsigned txRejected;
''' + section(uart,'  bool note(bool on,','\n};').replace('private:', '').replace('__asm__ volatile("mrs %0, primask" : "=r"(primask) :: "memory");','primask=0;') + r'''
int main(){
  for(raw=0;raw<4095&&batteryPercentFromAdc(raw)!=5;++raw){}
  assert(getBatteryPercent()==-1);batch(1);
  for(unsigned i=0;i<100;i++)assert(getBatteryPercent()==5);
  assert(reads==8);batch(55000);assert(!getBatteryWarningActive());
  now=60006;serviceBattery();assert(!getBatteryWarningActive());
  batch(60007);assert(getBatteryWarningActive());
  now+=5000;assert(!getBatteryWarningActive());
  batch(120000);raw=0;batch(125007);assert(!getBatteryWarningActive());
  batch(0xfffffffc);assert(getBatteryPercent()==0);
  for(int n:{0,-1,1,3})for(bool started:{false,true}){
    g_wholePreview={};g_wholePreview.f.result=n;
    g_wholePreview.active=g_wholePreview.playAudio=previewIsPlaying=sampleIsLoaded=true;
    g_wholePreview.started=started;g_wholePreview.framesTotal=g_wholePreview.capacity=128;
    serviceWholeFilePreview(256);
    assert(!g_wholePreview.active&&!g_wholePreview.f&&!previewIsPlaying&&!sampleIsLoaded);
  }
  boundary();assert(queue1.active&&pendingStartFastRecord);
  queue1.blocks=4;startFastRecord();
  assert(fastRecordActive&&fastRecordChannel==2&&stopped==2&&note[1][3].channel==2);
  assert(queue1.blocks==4&&fastDropRemaining==0);
  fastRecordActive=false;armedFastVoice=11;startFastRecord();assert(!fastRecordActive);
  for(int i=0;i<154;i++)assert(noteTx(true,60,99,1));
  assert(normTxBuf[510]==0x90&&normTxBuf[511]==60&&normTxBuf[0]==99);
  unsigned before=normTxHead;
  assert(!noteTx(true,61,99,2)&&normTxHead==before&&txRejected==1);
  for(int i=0;i<16;++i)assert(noteTx(false,60,0,1));
  assert(!noteTx(false,60,0,1)&&txRejected==2);
}
'''
code = code.replace('bool note(bool on,','bool noteTx(bool on,')
code = code.replace('  bool noteTx(', '  bool enqueue(const uint8_t*,unsigned,unsigned);\n  bool noteTx(')
with tempfile.TemporaryDirectory() as tmp:
    src=Path(tmp)/'live.cpp'
    src.write_text(code)
    flags=['-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1'] if sys.platform=='darwin' else []
    subprocess.run(['c++','-std=c++17','-fsanitize=address,undefined',*flags,'-I',root,src,'-o',src.with_suffix('')],check=True)
    subprocess.run([src.with_suffix('')],check=True)
print('PASS: nonblocking battery, truncated preview, aligned ON1, voice bounds and MIDI TX reserve')
