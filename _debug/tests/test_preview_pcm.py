"""Run the actual preview reader, waveform, reverse and voice copy against a small RAM slot."""
from pathlib import Path
import subprocess, tempfile, sys
root=Path(__file__).resolve().parents[2]/'platformio'
source=(root/'toern_sample.ino').read_text()
main=(root/'toern.ino').read_text()
def function(signature):
    start=source.index(signature)
    end=source.index('{',start)+1
    depth=1
    while depth:
        depth+=(source[end]=='{')-(source[end]=='}')
        end+=1
    return source[start:end]
code=r'''
#include "src/toern_sample_window.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>
#define FLASHMEM
#define DMAMEM
using std::min;using std::max;
#define constrain(x,a,b) std::clamp(x,a,b)
constexpr int maxFiles=3;
unsigned maxX=16;
alignas(4) uint8_t sampled[3][256];
int peakIndex=0,PrevSampleRate=0,defaultVelocity=100,rateFactor=1;
float peakValues[32];
bool g_previewUseLivePeaks=false,g_encoder0PressedMode=false,g_previewPlayImmediate=false;
bool g_browseListDirty=false,isNowPlaying=false,sdIoKeepAudioFed=false,sampleIsLoaded=false;
std::vector<int16_t> pcm,heard;
struct {
 bool isPlaying(){return false;}
 void playPcm(const int16_t *p,uint32_t n){heard.assign(p,p+n);}
} playSdWav1;
bool previewIsPlaying=false;
void updatePreviewVolume(){}
struct {void fadeIn(unsigned){}} sdPreviewFade;
constexpr int FILE_READ=0;
bool g_queuedSdPreview=false,scanning=false;
struct {bool active=false;} g_wholePreview;
void yield(){}
char g_browseDir[3][8]={};
const char *g_wavPickName[]={"take.wav"};
unsigned g_wavPickCount=1;
struct {unsigned currentChannel=1,seek=0,seekEnd=100,smplen=0;} GLOB;
struct {char samplePathRel[3][128];struct {int oldID,fileID;} wav[3];} SMP;
struct Mode {unsigned pos[4]={0,0,100,1};} mode,*currentMode=&mode;
struct i2cEncoderLibV2 {void writeCounter(int32_t){}} Encoder[4];
int loadedSampleRate[3],loadedSampleLen[3],channelDirection[3];
bool busy[3]={};
int opens=0;
struct File {
 size_t offset=0;
 operator bool(){return true;}
 size_t size(){return 64+pcm.size()*2;}
 bool available(){return offset<size();}
 bool seek(size_t at){offset=at;return at<size();}
 size_t read(uint8_t *dst,size_t n){
   if(scanning)n=min(n,size()-offset);
   assert((busy[0]||scanning)&&offset>=64&&offset+n<=size());
   memcpy(dst,(uint8_t*)pcm.data()+offset-64,n);offset+=n;return n;
 }
 void close(){}
};
struct {bool exists(const char*){return true;} File open(const char *path,int=0){assert(!strcmp(path,"samples/take.wav"));++opens;return {};}} SD;
bool findWavDataChunk(File &f,uint32_t &start,uint32_t &bytes){start=64;bytes=f.size()-64;return true;}
void sdIoYield(){}size_t sdIoChunkSize(){return 22;}
void beginChannelSampleReload(int ch){assert(!busy[ch]);busy[ch]=true;}
void endChannelSampleReload(int ch){assert(busy[ch]);busy[ch]=false;}
void sampleLoadUiThrottled(uint8_t,bool,uint8_t&){}
void stopSdPreviewAndWait(){}void sampleBrowserRefreshList(int){}
int sampleBrowserEntryTypeAt(int){return 2;}
bool encoderI2cWritesAllowed(){return false;}
int streamed=0;
void startSdPreviewNow(const char *path){assert(path&&!strcmp(path,"samples/take.wav"));++streamed;}
void startWholeFilePreview(const char *path,bool,bool keepPeaks){assert(path&&!strcmp(path,"samples/take.wav"));++streamed;if(!keepPeaks)peakIndex=0;}
bool restoreWholePeaks(const char*){return false;}
bool g_previewPeakCaptureArm=false;
void samplerAddSample(int ch,int,int16_t *p,size_t n,int){
 assert(busy[ch]);if(!ch)heard.assign(p,p+n);
}
void samplerNoteEvent(int,int,int,bool,bool){}
bool previewPlaysOnSelect(){return true;}
bool sampleLoadProgressAllowed(){return false;}
void commitCurrentBrowsePathToChannel(int){}
void buildSamplePath(int,int,char *p,size_t){strcpy(p,"samples/take.wav");}
bool buildCurrentBrowseSamplePath(char*,size_t){return false;}
void setVoiceLoadedPathRel(int,const char*){}
''' + source[source.index('struct PeakScanState {'):source.index('volatile bool g_pendingSyncPreviewPlay')] + main[main.index('struct CachedSample {'):main.index('CachedSample previewCache;')+len('CachedSample previewCache;')]+'\n'+'\n'.join(function(sig) for sig in [
 'static void stopPeakScan() {', 'void startPeakScan(const char *path)', 'static void servicePeakScan(uint32_t maxBytesThisCall) {',
 'FLASHMEM static bool preparePreviewWindow(', 'FLASHMEM void previewSample(bool setMaxSampleLength, bool playAudio) {',
 'void reversePreviewSample() {','FLASHMEM bool loadPreviewToChannel('])+r'''
void check(unsigned a,unsigned b,bool reverse=false){
 std::vector<int16_t> expected(pcm.begin()+a,pcm.begin()+b);
 if(reverse)std::reverse(expected.begin(),expected.end());
 assert(heard==expected);
 assert(loadPreviewToChannel(2,false));
 assert(!memcmp(sampled[2],expected.data(),expected.size()*2));
 for(unsigned i=expected.size();i<128;i++)assert(((int16_t*)sampled[2])[i]==0);
 assert(peakIndex==int(maxX));
 for(unsigned x=0;x<maxX;++x){
   int peak=0;unsigned first=x*expected.size()/maxX;
   unsigned end=std::max(first+1,unsigned((x+1)*expected.size()/maxX));
   for(unsigned i=first;i<end;++i)peak=std::max(peak,std::abs(int(expected[i])));
   assert(peakValues[x]==peak/32768.f);
 }
}
int main(){
 for(unsigned width:{16u,32u}){
   maxX=width;scanning=true;
   for(unsigned length:{3u,101u,529199u}){
     pcm.assign(length,0);pcm.front()=8192;pcm[length/2]=1234;pcm.back()=-32768;
     startPeakScan("samples/take.wav");
     while(g_peakScan.active)servicePeakScan(4096);
     float expected[32];toern_sample::columnPeaks(pcm.data(),length,expected,maxX);
     assert(peakIndex==int(maxX)&&peakValues[maxX-1]==1.f);
     assert(!memcmp(expected,peakValues,maxX*sizeof(float)));
   }
   scanning=false;previewCache.valid=false;pcm.resize(101);
   GLOB.seek=0;GLOB.seekEnd=100;peakIndex=int(maxX);
   int beforeWhole=opens,beforeStream=streamed;
   previewSample(false,true);
   assert(streamed==beforeStream+1&&opens==beforeWhole&&peakIndex==0);
   g_previewPeakCapture=true;toernPreviewPeaksBegin(pcm.size());
   for(int16_t sample:pcm)toernPreviewPeakSample(sample);
   float captured[32];toern_sample::columnPeaks(pcm.data(),pcm.size(),captured,maxX);
   assert(peakIndex==int(maxX)&&!memcmp(captured,peakValues,maxX*sizeof(float)));
   g_previewPeakCapture=false;
   for(int i=0;i<101;++i)pcm[i]=i;
   pcm[96]=-32768;pcm[100]=-12345;
   GLOB.seek=17;GLOB.seekEnd=100;previewSample(false,true);check(17,101);
   reversePreviewSample();check(17,101,true);
   reversePreviewSample();check(17,101);
   GLOB.seek=99;previewSample(false,true);check(99,101);
   previewCache.valid=false;pcm.resize(1003);
   for(int i=0;i<1003;++i)pcm[i]=i;
   GLOB.seek=90;GLOB.seekEnd=98;previewSample(false,true);check(902,982);
   int before=opens;
   GLOB.seek=93;previewSample(false,true);check(932,982);assert(opens==before);
   GLOB.seekEnd=100;previewSample(false,true);check(932,1003);assert(opens==before);
   reversePreviewSample();check(932,1003,true);
   GLOB.seek=70;GLOB.seekEnd=80;previewSample(false,true);check(200,300,true);
   previewCache.valid=false;GLOB.seek=95;GLOB.seekEnd=100;
   assert(loadPreviewToChannel(2,false));assert(!memcmp(sampled[2],pcm.data()+952,51*2));
 }
}
'''
with tempfile.TemporaryDirectory() as tmp:
    cpp=Path(tmp)/'pcm.cpp';exe=cpp.with_suffix('')
    cpp.write_text(code)
    flags=['-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1'] if sys.platform=='darwin' else []
    subprocess.run(['c++','-std=c++17','-fsanitize=address,undefined',*flags,'-I',str(root),str(cpp),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
print('PASS: selected PCM, matrix peaks, reverse and channel load agree for odd lengths, short cuts and moving long-file slices')
