"""Exercise real A–E switching/storage/UI with failure-injectable SD.

Includes the former single-file confirmation and browser-identity regressions:
NO/YES/cancel, selected targets, partial kits, WAV snapshots, cache reuse,
transaction failures, loaded ownership, and Save As rollback.
"""
from pathlib import Path
import subprocess, tempfile, sys
root=(Path(__file__).resolve().parents[2] / 'platformio')
main=(root/'toern.ino').read_text()
ops=(root/'toern_fileoperations.ino').read_text()
slots=(root/'toern_pattern_slots.ino').read_text()
loader=ops[ops.index('FLASHMEM void loadPattern'):ops.index('FLASHMEM void autoLoad')]
confirm_buttons=main[main.index('  if (currentMode == &patternConfirmMode) {',main.index('FLASHMEM void checkMode')):main.index('  //checkFastRec();')]
fn_delete_start=main.index('  if (currentMode == &loadSaveTrack && currentMode->pos[3] > 1 && fnEvents[1] == 4)')
fn_delete=main[fn_delete_start:main.index('\n  }',fn_delete_start)+4]
renderer=main[main.index('FLASHMEM void showLoadSave()'):main.index('FLASHMEM void showPresetLoadSave() {')]
sample=main[main.index('struct Sample {'):main.index('// Declare the device struct')]
device=main[main.index('struct Device {'):main.index('// Global variables struct')]
state=main[main.index('// File subpatterns are separate'):main.index('// End file subpattern declarations.')]
validator=ops[ops.index('FLASHMEM bool validPatternFile'):ops.index('FLASHMEM void saveSamplePack')]
# Includes the actual writer helpers and header, without unrelated sample loading.
helpers=ops[ops.index('static bool lastPatternSaveOk'):ops.index('FLASHMEM bool validPatternFile')]
harness=r'''
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <map>
#include <set>
#include <memory>
#include <string>
#include <vector>
#include "toern_pattern_slots.h"
#include "toern_note_scope.h"
#include "toern_subpattern_visual.h"
#include "pattern_transaction.h"
#include "toern_grid_paint.h"
using std::min;
#define EXTMEM
#define DMAMEM
#define FLASHMEM
struct TestSerial { void println(const char *) {} } Serial;
#define __DMB() ((void)0)
#define TOERN_TEST_POLY 3
int sampleTrigModeSlider(int){return 1;}
constexpr unsigned MAX_STEPS=256;
const unsigned maxlen=257,maxY=16,maxPages=16,maxFiles=9,maxFilters=15;
unsigned maxX=16;
const uint8_t defaultVelocity=100,NOTE_MIDI_PITCH_NONE=255;
struct Note {uint8_t channel,velocity,probability,condition,midiPitch;};
#include "toern_note_store.h"
uint8_t noteDisplayFocus=0;
NoteBank noteBanks[9];
NoteBank patternLoadStage;
NoteGridView note=&noteBanks[0];
Note cellOf(const NoteBank *bank,unsigned x,unsigned y){return bank?noteBankCell(*bank,(uint16_t)x,(uint8_t)y,0):Note{};}
void clearLive(){if(note.bank)noteBankClear(*note.bank);}
SAMPLE
DEVICE
Device SMP;
bool globalMutes[maxY]={},pageMutes[maxPages][maxY]={};
struct Mode {unsigned pos[4]={};} draw,menu,singleMode,loadSaveTrack,patternConfirmMode,set_Wav,set_SamplePack;Mode *currentMode=&draw;
struct {unsigned x=1,page=1,edit=1,currentChannel=1;bool singleMode=false,activeCopy=false;unsigned copyChannel=0;} GLOB;
struct Encoder {uint32_t rgb=0;void writeCounter(int32_t){}void writeMax(int32_t){}void writeRGBCode(uint32_t color){rgb=color;}} Encoder[4];
const int NUM_ENCODERS=4;bool pressed[4]={};bool bypassModeSwitchDebounce=false;
bool fnHeld=false,fastRecordActive=false,isRecording=false,childLockEnabled=false,imageMode=false;
bool SMP_PATTERN_MODE=false,patternGlobalMix=false;
PAGE_MIX_ACTIVE
bool isNowPlaying=false,voiceMode=false,songModeActive=false,preventPaintUnpaint=false;
unsigned lastPage=1,beat=1,beatForUI=1,loopCount=1,pendingPage=0;
uint8_t voicePageLen[16]={},voiceModePages=1;
uint16_t voicePageMask[16]={},voiceRowMask[16]={},voiceLoopCount[16]={};
bool hasNotes[maxPages+1]={};int loopLength=0,editpage=1;
unsigned fullNotices=0;void noteFullNotice(){++fullNotices;}
unsigned long now=100;unsigned long millis(){return now;}
void (*beforeStateGuard)()=nullptr;
namespace toern_audio {struct StateGuard {StateGuard(){if(beforeStateGuard){auto hook=beforeStateGuard;beforeStateGuard=nullptr;hook();}}};}
struct CRGB {uint8_t r=0,g=0,b=0;CRGB(int v=0):r(v){}CRGB(int red,int green,int blue):r(red),g(green),b(blue){}operator int()const{return r;}};
const int UI_RED=1,UI_GREEN=2,UI_BLUE=3,UI_WHITE=4,UI_BRIGHT_GREEN=5,UI_DIM_RED=6,ICON_FOLDER_BIG=0;
CRGB getIndicatorColor(char){return {};}
CRGB getCurrentChannelColor(){return {};}
CRGB normalizeToMaxBrightness(CRGB c){return c;}
void getIndicatorXPositions(int enc,int &a,int &b,int &c){b=enc==2?6:10;a=b-1;c=b+1;}
struct PixelCall {int x,y,color;uint32_t rgb;};std::vector<PixelCall> pixelCalls;
void light(int x,int y,CRGB c){pixelCalls.push_back({x,y,(int)c,(uint32_t(c.r)<<16)|(uint32_t(c.g)<<8)|c.b});}void showIconsAt(int,CRGB,int,int){}
std::vector<int> indicatorCalls;void drawIndicator(char,char,int enc,bool,bool){indicatorCalls.push_back(enc);}int numberY=0;void drawNumber(unsigned,CRGB,int y){numberY=y;}
struct TextCall {std::string text;int x,y,color;};std::vector<TextCall> textCalls;
void FastLEDclear(){}void FastLEDshow(){}bool drawNoSD(){return true;}
void drawText(const char *s,int x,int y,CRGB c){textCalls.push_back({s,x,y,(int)c});}
char overlayBuf[16]={};int overlayColor=0;
void drawCenteredOverlayLabel(const char *s,CRGB c){snprintf(overlayBuf,sizeof(overlayBuf),"%s",s);overlayColor=c;}
int successReports=0,failureReports=0;
bool captureSaveProgress=false;std::vector<unsigned> saveProgress;
void storageTransferBegin(bool,bool){}void storageTransferProgress(unsigned value){if(captureSaveProgress)saveProgress.push_back(value);}
void storageTransferFinish(bool success,bool){if(success)successReports++;else failureReports++;}
bool storageTransferIs(bool,bool){return captureSaveProgress;}
void storageTransferDismiss(){}void drawStorageResultFrame(bool,bool,uint32_t){}
void showSaveSuccessAnimation(bool){successReports++;}
void showSaveFailureAnimation(bool){failureReports++;}
int cancellations=0;void showCanceledAnimation(bool back){cancellations++;if(back)currentMode=&draw;}
void switchMode(Mode *mode){currentMode=mode;}void sdIoYield(){}void sdIoYieldWithMidi(){}void sdIoBeginAudioSafe(){}void sdIoEndAudioSafe(){}
std::string capturedSample;
bool captureSelectedSampleForDelete(char *out,size_t size){if(capturedSample.empty())return false;snprintf(out,size,"%s",capturedSample.c_str());return true;}
void sampleBrowserInvalidate(){}
bool appPerformanceActive(){return false;}void appStopPerformance(){}
int getBpmClockPos(){return 0;}
int savedKit=-1,kitSaveCalls=0;void saveSamplePack(int pack){savedKit=pack;++kitSaveCalls;switchMode(&draw);}
void restoreSampleBrowserSelection(unsigned selection){set_Wav.pos[3]=selection;}
void stopSdPreviewIfPlaying(){}
void showPageSelectionOverlay(){}void applyDrawSingleYEncoderLimits(){}void refreshCtrlEncoderConfig(){}
int effectivePageCount(){return 16;}int encoderPageMax(){return 16;}
PAGE_ENCODERS
bool SMP_LOAD_SETTINGS=false;
unsigned samplePackID=1,loadedSampleLen[9]={};uint8_t sampled[9][8]={};
uint32_t micros(){return now*1000;}
void queueKitIdentityPersist(){}
int clockMode=1,soundLoads=0;double playNoteInterval=0;Mode bpmMode;
struct Timer {void update(double){}} playTimer,fillTimer;
using std::isfinite;
void unmuteAllChannels(){}void applyMutesAfterPMODSwitch(){}void delay(int){}
void showNewFileScreen(){}void syncBpmEncoderPositions(){}
void subpatternSyncActiveMetadata();
uint16_t appControllerSubpatternPageMask(uint8_t slot);
bool lpKeysViewFlag=false;unsigned lpNotifyCount=0;
bool appControllerKeysViewActive(){return lpKeysViewFlag;}
void appControllerStateChanged(){++lpNotifyCount;}
unsigned copiedSourcePage=0,copiedTargetPage=0;uint8_t copiedSourceSlot=255,copiedTargetSlot=255;
void appControllerPageCopied(uint8_t s,unsigned sp,uint8_t t,unsigned tp){copiedSourceSlot=s;copiedSourcePage=sp;copiedTargetSlot=t;copiedTargetPage=tp;}
unsigned appControllerPlayheadPage(){return isNowPlaying&&maxX>0?((beatForUI>0?beatForUI:1u)-1u)/maxX+1u:(unsigned)(editpage>=1?editpage:1);}
void updateLastPage(){
 memset(hasNotes,0,sizeof(hasNotes));
 unsigned newLast=1;
 for(unsigned x=1;x<maxlen;++x)for(unsigned y=1;y<=maxY;++y)
  if(note[x][y].channel){unsigned p=(x-1)/maxX+1;hasNotes[p]=true;if(p>newLast)newLast=p;}
 lastPage=newLast;
 subpatternSyncActiveMetadata();
 appControllerStateChanged();
}
void loadSMPSettings(){soundLoads++;}
void syncVoiceLoadedPathsFromStored(){}
const char *getVoiceLoadedPathRel(unsigned){return "";}
void appControllerSetEditPage(unsigned page){
 unsigned maxPg=(unsigned)effectivePageCount();
 unsigned p=page<1?1u:(page>maxPg?maxPg:page);
 editpage=(int)p;GLOB.edit=p;
 if(isNowPlaying)pendingPage=(p!=GLOB.page)?p:0;
 else{GLOB.page=p;beat=beatForUI=(p-1)*maxX+1;pendingPage=0;}
 appControllerStateChanged();
}
STATE
const int O_WRITE=1,O_CREAT=2,O_TRUNC=4,FILE_READ=0,FILE_WRITE_BEGIN=2;
extern bool enforceBudget;extern unsigned stepReads,stepWrites,stepEntries,maxRead,maxWrite;
unsigned sdWrites=0; size_t writeLimit=512;
struct File {
 std::shared_ptr<std::vector<uint8_t>> data;size_t pos=0;bool fail=false;
 std::shared_ptr<std::vector<std::string>> entries;size_t dirpos=0;std::string filename;
 explicit operator bool()const{return !!data||!!entries;}
 bool isDirectory(){return !!entries;}const char *name(){return filename.c_str();}
 File openNextFile();
 size_t size(){return data?data->size():0;}
 int available(){return size()-pos;}
 bool seek(size_t n){pos=n;return n<=size();}
 int read(){return available()?(*data)[pos++]:-1;}
 int read(uint8_t *out,size_t n){if(enforceBudget){++stepReads;maxRead=std::max(maxRead,(unsigned)n);assert(n<=512);}if(!data)return -1;n=min(n,size()-pos);memcpy(out,data->data()+pos,n);pos+=n;return n;}
 size_t write(const uint8_t *in,size_t n){if(enforceBudget){++stepWrites;maxWrite=std::max(maxWrite,(unsigned)n);assert(n<=512);}sdWrites++;if(fail)return 0;n=std::min(n,writeLimit);if(pos+n>size())data->resize(pos+n);memcpy(data->data()+pos,in,n);pos+=n;return n;}
 bool truncate(uint64_t size=0){if(fail||!data)return false;data->resize(size);pos=std::min(pos,(size_t)size);return true;}
 void close(){data.reset();entries.reset();}
};
struct FS {
 std::map<std::string,std::shared_ptr<std::vector<uint8_t>>> files;bool failWrite=false;std::string failRemove,failWritePath,failRenameOnceTo;
 std::set<std::string> dirs;
 unsigned existsCalls=0,rootScans=0;
 bool exists(const char *p){existsCalls++;return files.count(p)||dirs.count(p);}
 bool mkdir(const char *p){dirs.insert(p);return true;}
 bool remove(const char *p){if(failRemove==p)return false;return files.erase(p)>0;}
 bool rmdir(const char *p){std::string prefix=std::string(p)+"/";for(auto &v:files)if(v.first.find(prefix)==0)return false;return dirs.erase(p)>0;}
 bool rename(const char*a,const char*b){if(failRenameOnceTo==b){failRenameOnceTo.clear();return false;}if(!exists(a)||exists(b))return false;files[b]=files[a];files.erase(a);return true;}
 File open(const char*p,int mode=0){
  if(!strcmp(p,"/")){rootScans++;File f;f.entries=std::make_shared<std::vector<std::string>>();for(auto &pair:files)f.entries->push_back(pair.first);return f;}
  if(!strcmp(p,"patterns")||!strcmp(p,"patterns/")){
   File f;f.entries=std::make_shared<std::vector<std::string>>();std::set<std::string> seen;
   for(auto &pair:files){
    if(pair.first.rfind("patterns/",0)!=0)continue;
    std::string rest=pair.first.substr(9);auto slash=rest.find('/');
    if(slash==std::string::npos)f.entries->push_back(pair.first); // flat leftover
    else{std::string leaf=rest.substr(0,slash);if(seen.insert(leaf).second)f.entries->push_back(std::string("patterns/")+leaf);}
   }
   return f;
  }
  {unsigned n=0;const char *q=p;if(!strncmp(q,"patterns/",9)){q+=9;if(*q>='1'&&*q<='9'){while(*q>='0'&&*q<='9')n=n*10+(*q++-'0');if((!*q||!strcmp(q,"/"))&&n>=1&&n<=999){
   File f;f.entries=std::make_shared<std::vector<std::string>>();char prefix[24];snprintf(prefix,sizeof(prefix),"patterns/%u/",n);
   for(auto &pair:files)if(pair.first.rfind(prefix,0)==0)f.entries->push_back(pair.first);return f;}}}}
  if(dirs.count(p)){File f;f.entries=std::make_shared<std::vector<std::string>>();return f;}
  if(mode&O_CREAT){if(!exists(p)||mode&O_TRUNC)files[p]=std::make_shared<std::vector<uint8_t>>();}
  if(!exists(p))return {};return {files[p],0,failWrite||failWritePath==p};}
} SD;
File File::openNextFile(){if(enforceBudget)++stepEntries;if(!entries||dirpos==entries->size())return {};auto n=(*entries)[dirpos++];File f;auto slash=n.rfind('/');f.filename=slash==std::string::npos?n:n.substr(slash+1);
 if(SD.files.count(n))f.data=SD.files[n];
 else{f.entries=std::make_shared<std::vector<std::string>>();} // directory placeholder
 return f;}
static void cancelPlaybackAutosave();
bool pendingStartFastRecord=false;
bool sdSerialServerClientConnected(){return false;}
struct {bool isPlaying(){return false;}} playSdWav1;
HELPERS
VALIDATOR
SLOTS
NoteBank tmpBank; NoteGridView tmp=&tmpBank;
bool appViewingPerformance(){return false;}
bool ctrlVolumeActive(){return false;}
CLIPBOARD
LOADER
RENDERER
bool match_buttons(const uint8_t *b,int a,int c,int d,int e){return b[0]==a&&b[1]==c&&b[2]==d&&b[3]==e;}
void dispatchConfirmButtons(const uint8_t currentButtonStates[4]) {
CONFIRMBUTTONS
}
void dispatchFnDelete(const uint8_t fnEvents[4]) {
FNDELETE
}
void selectSlot(int delta) {fnHeld=true;subpatternTurn(delta);fnHeld=false;subpatternFnRelease();}
void drainSlots(){for(int i=0;i<8;++i)serviceSubpatterns();}


unsigned pollCount=0;bool enforceBudget=false;unsigned stepReads=0,stepWrites=0,stepEntries=0,maxRead=0,maxWrite=0;
void tick(){stepReads=stepWrites=stepEntries=0;enforceBudget=true;serviceSubpatterns();enforceBudget=false;
 assert(stepReads<=1&&stepWrites<=1&&stepEntries<=1);++pollCount;++now;}
void pump(unsigned n=1000){for(unsigned i=0;i<n;++i)tick();}
void ready(){for(unsigned i=0;i<10000&&(!subpatternGridReady||!subpatternViewOn)&&!subpatternErrorUntil;++i)tick();assert(subpatternGridReady);}
void family(){for(unsigned i=0;i<30000&&patternFamilyBusy();++i)tick();assert(!patternFamilyBusy());}
void flush(){for(unsigned i=0;i<30000&&(subpatternWriteJob.busy()||subpatternDirtyMask);++i)tick();assert(!subpatternWriteJob.busy()&&!subpatternDirtyMask);}
void choose(int delta){fnHeld=true;subpatternTurn(delta);ready();fnHeld=false;subpatternFnRelease();
 for(unsigned i=0;i<1000&&!subpatternReady&&!subpatternApplied;++i)tick();
 if(isNowPlaying){subpatternBoundary=true;assert(subpatternCommitAtStepStart());}else if(subpatternReady)assert(subpatternCommitAtStepStart());
 tick();}
void reload(unsigned file){currentMode=&draw;resetFileSubpattern();SMP.file=file;loadPattern(false,file);subpatternErrorUntil=0;}
int main(){
 static_assert(sizeof(Device)==4292,"Keep on-card settings layout compatible");
 for(auto &bank:noteBanks)memset(&bank,0xA5,sizeof(bank));
 clearPatternNotes();SMP.file=1;SMP.bpm=120;GLOB.x=3;
 assert(!subpatternsEnabled);fnHeld=true;subpatternTurn(1);fnHeld=false;assert(!subpatternSelector);
 subpatternsEnabled=true;subpatternFile=1;subpatternCache[0]=note.bank;note[1][2]={3,127,100,1,60};
 updateLastPage();savePattern(false);assert(lastPatternSaveOk&&validPatternFile("patterns/1/1.txt",true));
 SD.files["patterns/1/1-B.txt"]=std::make_shared<std::vector<uint8_t>>(*SD.files["patterns/1/1.txt"]);
 (*SD.files["patterns/1/1-B.txt"])[4]=7;
 // Live autosave owns a snapshot. Later edits must wait until the next generation.
 isNowPlaying=true;now+=30000;
 auto checkpoint=[](){
   stepReads=stepWrites=0;enforceBudget=true;servicePlaybackAutosave();enforceBudget=false;
   assert(stepReads+stepWrites<=1);
 };
 auto finishCheckpoint=[&](){
   for(int i=0;i<1000&&playbackWriter.busy();++i)checkpoint();
   assert(!playbackWriter.busy());
 };
 fastRecordActive=true;checkpoint();assert(!playbackWriter.busy());fastRecordActive=false;
 checkpoint();assert(playbackWriter.busy());note[1][2].channel=8;
 finishCheckpoint();assert(playbackSnapshotSaved&&(*SD.files[AUTOSAVE_PATH])[4]==3);
 now+=30000;checkpoint();finishCheckpoint();assert((*SD.files[AUTOSAVE_PATH])[4]==8);
 now+=30000;checkpoint();assert(!playbackWriter.busy());
 note[1][2].channel=3;now+=30000;checkpoint();SD.failWrite=true;finishCheckpoint();
 assert(!playbackSnapshotSaved&&(*SD.files[AUTOSAVE_PATH])[4]==8);SD.failWrite=false;
 now+=30000;checkpoint();assert(playbackWriter.busy());isNowPlaying=false;checkpoint();
 assert(!playbackWriter.busy()&&(*SD.files[AUTOSAVE_PATH])[4]==8);
 deleteAutosaveFile();
 // Cold preview/staging never finishes a whole file in a single loop pass.
 isNowPlaying=true;auto oldGrid=note;const unsigned writesBefore=sdWrites;
 fnHeld=true;subpatternTurn(1);tick();assert(!subpatternGridReady&&note==oldGrid);
 assert(subpatternLoadPhase!=SubLoadIdle&&subpatternClearCell<=subpatternWorkBudget);
 ready();assert(pollCount>30&&sdWrites==writesBefore&&note==oldGrid);
 assert(subpatternViewedNote(1,2).channel==7);
 fnHeld=false;subpatternFnRelease();tick();assert(subpatternReady&&note==oldGrid);
 // Tick boundary publishes a pointer and small precomputed metadata only.
 stepReads=stepWrites=0;enforceBudget=true;subpatternBoundary=true;
 assert(subpatternCommitAtStepStart());enforceBudget=false;
 assert(!stepReads&&!stepWrites&&note!=oldGrid&&note[1][2].channel==7&&subpatternSlot==1);
 tick();note[1][2].velocity=88;
 choose(-1);assert(note==oldGrid&&note[1][2].channel==3);
 choose(1);assert(note[1][2].velocity==88&&sdWrites==writesBefore);
 // Stopped new-slot switching and all automatic writes remain cooperative.
 isNowPlaying=false;choose(1);assert(subpatternSlot==2&&note[1][2].channel==0);
 flush();assert(SD.exists("patterns/1/1-C.txt")&&validPatternFile("patterns/1/1-C.txt",true));
 // Missing primary must recover a valid backup, never install a new blank.
 SD.files["patterns/1/1-B.txt.bak"]=std::make_shared<std::vector<uint8_t>>(*SD.files["patterns/1/1-B.txt"]);
 SD.files.erase("patterns/1/1-B.txt");reload(1);isNowPlaying=true;
 choose(1);assert(subpatternSlot==1&&note[1][2].channel==7&&note[1][2].velocity==88);
 assert(!(subpatternEmptyMask&2)&&!SD.exists("patterns/1/1-B.txt"));
 isNowPlaying=false;flush();assert(validPatternFile("patterns/1/1-B.txt",true));
 // A malformed marker is rejected by both the normal and staged loaders.
 SD.files["patterns/1/1-D.txt"]=std::make_shared<std::vector<uint8_t>>(*SD.files["patterns/1/1-B.txt"]);
 (*SD.files["patterns/1/1-D.txt"])[MAX_STEPS*maxY*4]=0;
 assert(!validPatternFile("patterns/1/1-D.txt",false));oldGrid=note;fnHeld=true;subpatternTurn(1);subpatternTurn(1);
 for(unsigned i=0;i<10000&&!subpatternErrorUntil;++i)tick();
 fnHeld=false;assert(subpatternErrorUntil&&note==oldGrid&&subpatternSlot==1&&!subpatternReady);
 SD.files.erase("patterns/1/1-D.txt");subpatternErrorUntil=0;
 // VMOD uses the actual selected bank, not live per-voice ownership mapping.
 voiceMode=true;isNowPlaying=true;fnHeld=true;subpatternTurn(1);ready();
 assert(subpatternPreviewVisible()&&subpatternViewedNote(1,2).channel==0);
 fnHeld=false;subpatternFnRelease();tick();subpatternBoundary=true;assert(subpatternCommitAtStepStart());tick();
 voiceMode=false;isNowPlaying=false;flush();
 // A failed first save must remain retryable even if temporary cleanup also failed.
 SubpatternWriter freshWriter;Device freshSettings=SMP;freshSettings.file=99;
 SD.failWritePath="patterns/99/99.txt.tmp";SD.failRemove="patterns/99/99.txt.tmp";
 freshWriter.begin("patterns/99/99.txt",note.bank,freshSettings,0,0,FILE_WRITE_BEGIN);
 for(unsigned i=0;i<10000&&freshWriter.busy();++i){stepReads=stepWrites=0;enforceBudget=true;freshWriter.tick(SD);enforceBudget=false;assert(stepReads<=1&&stepWrites<=1);}
 assert(freshWriter.result()==SubpatternIoResult::Failed&&!SD.exists("patterns/99/99.txt")&&SD.exists("patterns/99/99.txt.tmp"));
 SD.failWritePath.clear();SD.failRemove.clear();freshWriter.begin("patterns/99/99.txt",note.bank,freshSettings,0,0,FILE_WRITE_BEGIN);
 for(unsigned i=0;i<10000&&freshWriter.busy();++i){stepReads=stepWrites=0;enforceBudget=true;freshWriter.tick(SD);enforceBudget=false;assert(stepReads<=1&&stepWrites<=1);}
 assert(freshWriter.result()==SubpatternIoResult::Valid&&validPatternFile("patterns/99/99.txt",true));
 // Existing temporary content is truncated rather than appended or left trailing.
 SD.files["patterns/99/99.txt.tmp"]=std::make_shared<std::vector<uint8_t>>(SubpatternWriter::totalBytes*2,42);
 freshWriter.begin("patterns/99/99.txt",note.bank,freshSettings,0,0,FILE_WRITE_BEGIN);
 for(unsigned i=0;i<10000&&freshWriter.busy();++i){stepReads=stepWrites=0;enforceBudget=true;freshWriter.tick(SD);enforceBudget=false;assert(stepReads<=1&&stepWrites<=1);}
 assert(freshWriter.result()==SubpatternIoResult::Valid&&SD.files["patterns/99/99.txt"]->size()==SubpatternWriter::totalBytes);
 // Shared-cell notes keep the legacy prefix and append a TNOT tail.
 {
  NoteBank shared{};
  assert(noteBankPut(shared,1,2,Note{3,100,100,1,255}));
  assert(noteBankPut(shared,1,2,Note{5,80,90,1,64}));
  SubpatternWriter sharedWriter;Device sharedSettings=SMP;sharedSettings.file=88;
  sharedWriter.begin("patterns/88/88.txt",&shared,sharedSettings,0,0,FILE_WRITE_BEGIN);
  const NoteBank savedShared = shared;
  noteBankClear(shared);
  writeLimit=17;
  for(unsigned i=0;i<10000&&sharedWriter.busy();++i){stepReads=stepWrites=0;enforceBudget=true;sharedWriter.tick(SD);enforceBudget=false;assert(stepReads<=1&&stepWrites<=1);}
  writeLimit=512;
  assert(sharedWriter.result()==SubpatternIoResult::Valid&&SD.files["patterns/88/88.txt"]->size()==SubpatternWriter::totalBytes+16);
  NoteBank loaded{};
  SubpatternReader sharedReader;
  sharedReader.begin("patterns/88/88.txt",true,&loaded,maxX);
  for(unsigned i=0;i<20000&&sharedReader.busy();++i)sharedReader.tick(SD);
  assert(sharedReader.result()==SubpatternIoResult::Valid&&noteBankCount(loaded)==2);
  assert(noteBankHasVoice(loaded,1,2,3)&&noteBankHasVoice(loaded,1,2,5));
  assert(noteBankEqual(savedShared,loaded));
  const auto good = *SD.files["patterns/88/88.txt"];
  auto damaged = [&](std::vector<uint8_t> bytes) {
    SD.files["patterns/bad"]=std::make_shared<std::vector<uint8_t>>(bytes);
    assert(!validPatternFile("patterns/bad",false));
    sharedReader.begin("patterns/bad",false,&loaded,maxX);
    while(sharedReader.busy())sharedReader.tick(SD);
    assert(sharedReader.result()==SubpatternIoResult::Invalid);
  };
  auto bad=good;bad.pop_back();damaged(bad);
  bad=good;bad.push_back(0);damaged(bad);
  bad=good;bad[bad.size()-12]=2;damaged(bad);   // unsupported TNOT version
  bad=good;bad[bad.size()-5]=3;damaged(bad);    // extra repeats the primary
  bad=good;bad[bad.size()-5]=17;damaged(bad);   // unsupported channel
  bad=good;bad[bad.size()-6]=16;damaged(bad);   // no primary on this row
  bad=good;bad.insert(bad.end(),good.end()-8,good.end());bad[good.size()-10]=2;damaged(bad);
  // A truncated TNOT primary must lose to its complete backup at recovery.
  SD.files["patterns/bad.bak"]=std::make_shared<std::vector<uint8_t>>(good);
  assert(recoverPatternTransaction(SD,"patterns/bad","patterns/bad.tmp","patterns/bad.bak",validPatternFile));
  assert(*SD.files["patterns/bad"]==good);
  auto cut=*SD.files["patterns/88/88.txt"];cut.pop_back();
  SD.files["patterns/88/88-cut.txt"]=std::make_shared<std::vector<uint8_t>>(cut);
  sharedReader.begin("patterns/88/88-cut.txt",true,&loaded,maxX);
  for(unsigned i=0;i<20000&&sharedReader.busy();++i)sharedReader.tick(SD);
  assert(sharedReader.result()==SubpatternIoResult::Invalid);
  NoteBank crowded{};
  for(uint16_t i=0;i<NOTE_STORE_CAP;++i)assert(noteBankPut(crowded,(uint16_t)(1+i/16),(uint8_t)(1+i%16),Note{1,100,100,1,255}));
  SubpatternWriter crowdWriter;crowdWriter.begin("patterns/88/88-full.txt",&crowded,sharedSettings,0,0,FILE_WRITE_BEGIN);
  for(unsigned i=0;i<10000&&crowdWriter.busy();++i)crowdWriter.tick(SD);
  assert(crowdWriter.result()==SubpatternIoResult::Valid&&SD.files["patterns/88/88-full.txt"]->size()==SubpatternWriter::totalBytes);
  auto overflow=*SD.files["patterns/88/88-full.txt"];
  const uint8_t extra[16]={'T','N','O','T',1,0,1,0, 40,0,2,2,100,100,1,255};
  overflow.insert(overflow.end(),extra,extra+16);
  SD.files["patterns/88/88-over.txt"]=std::make_shared<std::vector<uint8_t>>(overflow);
  sharedReader.begin("patterns/88/88-over.txt",true,&loaded,maxX);
  for(unsigned i=0;i<20000&&sharedReader.busy();++i)sharedReader.tick(SD);
  assert(sharedReader.result()==SubpatternIoResult::Invalid);
 }
 // Save As carries the latest resident grids and adopts identity only at commit.
 saveSelectedPatternFamily(2,false);assert(patternFamilyBusy());
 while(patternFamilyBusy()){assert(SMP.file==1);tick();}
 assert(lastPatternSaveOk&&SMP.file==2&&subpatternFile==2);
 assert(validPatternFile("patterns/2/2.txt",true)&&validPatternFile("patterns/2/2-B.txt",true)&&validPatternFile("patterns/2/2-C.txt",true));
 assert((*SD.files["patterns/2/2-B.txt"])[5]==88);
 // Rollback restores every target primary after a late rename failure.
 for(const char *path:{"patterns/3/3.txt","patterns/3/3-B.txt","patterns/3/3-C.txt"})SD.files[path]=std::make_shared<std::vector<uint8_t>>(*SD.files["patterns/1/1.txt"]);
 const auto oldA=*SD.files["patterns/3/3.txt"],oldB=*SD.files["patterns/3/3-B.txt"],oldC=*SD.files["patterns/3/3-C.txt"];
 SD.failRenameOnceTo="patterns/3/3-B.txt";saveSelectedPatternFamily(3,true);family();
 assert(!lastPatternSaveOk&&SMP.file==2&&*SD.files["patterns/3/3.txt"]==oldA&&*SD.files["patterns/3/3-B.txt"]==oldB&&*SD.files["patterns/3/3-C.txt"]==oldC);
 // Failed quiet writes retain RAM and retry without blocking input polling.
 subpatternDirtyMask=2;SD.failWritePath="patterns/2/2-B.txt.tmp";const unsigned pollsBefore=pollCount;
 for(unsigned i=0;i<10000&&subpatternWritingSlot!=1;++i)tick();
 while(subpatternWriteJob.busy())tick();
 assert(subpatternDirtyMask&2);assert(cellOf(subpatternCache[1],1,2).velocity==88&&pollCount>pollsBefore);
 SD.failWritePath.clear();subpatternErrorUntil=0;now+=1501;flush();
 // Restarting transport abandons an incomplete automatic temp safely and unlocks switching.
 subpatternDirtyMask=2;const unsigned beforeResume=sdWrites;
 for(unsigned i=0;i<10000&&sdWrites==beforeResume;++i)tick();
 assert(subpatternWriteJob.busy());isNowPlaying=true;tick();
 assert(!subpatternWriteJob.busy()&&(subpatternDirtyMask&2));
 choose(-2);isNowPlaying=false;flush();
 // Family deletion preserves A if companion cleanup fails and preserves other live families.
 deleteSelectedPatternFamily(3);family();assert(!SD.exists("patterns/3/3.txt")&&SMP.file==2);
 SD.failRemove="patterns/2/2-B.txt";deleteSelectedPatternFamily(2);family();
 assert(!lastPatternSaveOk&&SD.exists("patterns/2/2.txt")&&SMP.file==2);
 SD.failRemove.clear();deleteSelectedPatternFamily(2);family();
 assert(lastPatternSaveOk&&!SD.exists("patterns/2/2.txt")&&!SD.exists("patterns/2/2-B.txt")&&deletedSubpatternSlots==255);
 for(unsigned x=1;x<maxlen;++x)for(unsigned y=1;y<=maxY;++y)assert(!note[x][y].channel);
 savePattern(true);SMP.file=0xA5A5A5A5;resetFileSubpattern();loadPattern(true);
 assert(SMP.file==2&&subpatternFile==2&&deletedSubpatternSlots==255);
 // NO/YES confirmation and browser selection remain independent from job execution.
 currentMode=&loadSaveTrack;loadSaveTrack.pos[3]=2;openPatternConfirmation(1,false);
 const unsigned beforeNo=sdWrites;finishPatternConfirmation(false);
 assert(!patternFamilyBusy()&&sdWrites==beforeNo&&currentMode==&loadSaveTrack&&loadSaveTrack.pos[3]==2);
 // Snapshot-selected WAV deletion and partial-kit overwrite guards are preserved.
 SD.files["samples/a.wav"]=std::make_shared<std::vector<uint8_t>>(8,1);
 SD.files["samples/b.wav"]=std::make_shared<std::vector<uint8_t>>(8,2);
 currentMode=&set_Wav;set_Wav.pos[3]=7;capturedSample="samples/a.wav";requestBrowserDelete();
 capturedSample="samples/b.wav";patternConfirmMode.pos[3]=1;finishPatternConfirmation(true);
 assert(!SD.exists("samples/a.wav")&&SD.exists("samples/b.wav")&&set_Wav.pos[3]==7);
 SD.files["kits/8/7.wav"]=std::make_shared<std::vector<uint8_t>>(8,3);currentMode=&set_SamplePack;set_SamplePack.pos[3]=8;
 requestKitSave(8);for(unsigned i=0;i<20&&kitSavePending();++i){now++;serviceKitSave();}
 assert(currentMode==&patternConfirmMode&&kitSaveCalls==0);finishPatternConfirmation(false);
 assert(currentMode==&set_SamplePack&&set_SamplePack.pos[3]==8&&kitSaveCalls==0);
 requestKitSave(8);for(unsigned i=0;i<20&&kitSavePending();++i){now++;serviceKitSave();}
 patternConfirmMode.pos[3]=1;finishPatternConfirmation(true);assert(savedKit==8&&kitSaveCalls==1);
 // Uncached siblings copy in bounded blocks as part of Save As.
 SD.files["patterns/1/1-E.txt"]=std::make_shared<std::vector<uint8_t>>(*SD.files["patterns/1/1.txt"]);
 reload(1);saveSelectedPatternFamily(4,false);family();assert(lastPatternSaveOk&&SMP.file==4);
 assert(*SD.files["patterns/4/4-E.txt"]==*SD.files["patterns/1/1-E.txt"]);
 // Save As also recovers an uncached sibling that only has a valid backup.
 SD.files["patterns/1/1-E.txt.bak"]=std::make_shared<std::vector<uint8_t>>(*SD.files["patterns/1/1-E.txt"]);SD.files.erase("patterns/1/1-E.txt");
 reload(1);saveSelectedPatternFamily(5,false);family();assert(lastPatternSaveOk&&SMP.file==5);
 assert(*SD.files["patterns/5/5-E.txt"]==*SD.files["patterns/1/1-E.txt.bak"]);
 // Raw sibling copying truncates stale target temporaries too.
 SD.files["patterns/7/7-E.txt"]=std::make_shared<std::vector<uint8_t>>(*SD.files["patterns/1/1-E.txt.bak"]);
 SD.files["patterns/7/7-E.txt.tmp"]=std::make_shared<std::vector<uint8_t>>(60000,42);
 reload(1);saveSelectedPatternFamily(7,true);family();assert(lastPatternSaveOk&&*SD.files["patterns/7/7-E.txt"]==*SD.files["patterns/1/1-E.txt.bak"]);
 // A recovery-only destination still requires overwrite confirmation, before any write.
 SD.files["patterns/6/6-D.txt.bak"]=std::make_shared<std::vector<uint8_t>>(*SD.files["patterns/1/1.txt"]);
 currentMode=&loadSaveTrack;loadSaveTrack.pos[3]=7;const unsigned recoveryPromptWrites=sdWrites;
 requestPatternSave(6);family();assert(currentMode==&patternConfirmMode&&patternConfirmTarget==6&&sdWrites==recoveryPromptWrites);
 finishPatternConfirmation(false);assert(currentMode==&loadSaveTrack&&loadSaveTrack.pos[3]==7);
 // Browser indexing is incremental; render never rescans the directory.
 currentMode=&loadSaveTrack;++patternBrowserRevision;const unsigned rootBefore=SD.rootScans;
 loadSaveTrack.pos[3]=5;showLoadSave();assert(SD.rootScans==rootBefore);tick();
 for(unsigned i=0;i<1000&&!subpatternIndexValid;++i)tick();
 assert(subpatternIndexValid&&savedSubpatternMask(4)==23&&savedSubpatternMask(6)==8);
 const unsigned scanned=SD.rootScans;for(unsigned i=0;i<20;++i){showLoadSave();tick();}assert(SD.rootScans==scanned);
 for(unsigned width:{16u,32u}){maxX=width;pixelCalls.clear();drawPatternSlotDots(0x05,UI_GREEN);assert(pixelCalls.size()==3);assert(pixelCalls[0].x==(width==32?10:5));}maxX=16;
 // Content-aware dots trim trailing empty files but retain internal empty letters.
 const auto blank=*SD.files["patterns/1/1-C.txt"],filled=*SD.files["patterns/1/1.txt"];
 for(unsigned familyNumber:{20u,21u})for(uint8_t slot=0;slot<toern_pattern_slots::count;++slot){
  char path[24];toern_pattern_slots::path(path,sizeof(path),familyNumber,slot);
  SD.files[path]=std::make_shared<std::vector<uint8_t>>(familyNumber==20&&slot==2?filled:blank);
 }
 // An old nonempty backup must not override a valid, intentionally emptied E.
 SD.files["patterns/20/20-E.txt.bak"]=std::make_shared<std::vector<uint8_t>>(filled);
 ++patternStorageRevision;currentMode=&loadSaveTrack;loadSaveTrack.pos[3]=21;
 for(unsigned i=0;i<5000&&(subpatternContentRevision!=patternStorageRevision||subpatternContentKnown[20]!=255);++i)tick();
 assert(subpatternContentKnown[20]==255&&subpatternContentMask(20)==4);
 pixelCalls.clear();drawPatternSlotDots(subpatternContentMask(20),UI_GREEN);assert(pixelCalls.size()==3);
 assert(SD.exists("patterns/20/20-D.txt")&&SD.exists("patterns/20/20-E.txt"));
 loadSaveTrack.pos[3]=22;
 for(unsigned i=0;i<5000&&subpatternContentKnown[21]!=255;++i)tick();
 assert(subpatternContentKnown[21]==255&&subpatternContentMask(21)==0);
 pixelCalls.clear();drawPatternSlotDots(subpatternContentMask(21),UI_GREEN);assert(pixelCalls.size()==1);
 // The latest RAM contents override saved data, including an empty active E.
 loadSaveTrack.pos[3]=SMP.file+1;
 note=&noteBanks[4];subpatternSlot=4;subpatternResidentMask|=16;subpatternCache[4]=note.bank;
 clearLive();updateLastPage();
 for(unsigned i=0;i<5000&&subpatternContentKnown[SMP.file]!=255;++i)tick();
 const uint8_t latestMask=subpatternContentMask(SMP.file);
 assert(!(latestMask&16)&&toern_pattern_slots::displayCount(latestMask)==2);
 // Rendering only consults RAM/cache; it never reads pattern files for counting.
 stepReads=stepWrites=0;enforceBudget=true;showLoadSave();enforceBudget=false;assert(!stepReads&&!stepWrites);
 // USB song transfers retain five separate resident banks and use normal persistence.
 resetFileSubpattern();subpatternsEnabled=true;SMP.file=22;subpatternFile=22;isNowPlaying=false;
 const auto soundBefore=SMP;
 for(unsigned slot: {1u,2u,3u,4u,0u}) {
  assert(!subpatternTransferError()&&beginTransferredSubpattern(slot));
  clearLive();
  note[slot==4?256:1][2]={(uint8_t)(slot+1),89,100,1,(uint8_t)(60+slot)};
  finishTransferredSubpattern();
  assert(subpatternSlot==slot&&subpatternCache[slot]==note&&beat==1&&GLOB.edit==1);
  // Starting another transfer preempts an in-progress bank writer safely.
  tick();
 }
 for(unsigned slot=0;slot<5;++slot) {
  const auto bank=subpatternCache[slot];assert(bank);
  assert(cellOf(bank,slot==4?256:1,2).midiPitch==60+slot);
  for(unsigned other=slot+1;other<5;++other)assert(bank!=subpatternCache[other]);
 }
 assert(subpatternMetadata[4].last==16&&memcmp(&soundBefore,&SMP,sizeof(soundBefore))==0);
 flush();reload(22);for(int i=0;i<4;++i)choose(1);assert(note[256][2].channel==5&&note[256][2].midiPitch==64);
 assert(beginTransferredSubpattern(4));clearLive();finishTransferredSubpattern();flush();
 reload(22);for(int i=0;i<4;++i)choose(1);assert(!subpatternRamHasNotes(note.bank)); // Clearing a trailing letter persists.
 maxX=32;assert(beginTransferredSubpattern(4));note[256][2]={11,100,100,1,72};finishTransferredSubpattern();
 assert(subpatternMetadata[4].last==8&&subpatternMetadata[4].mask==128);
 auto bankBefore=note;subpatternsEnabled=false;
 assert(!strcmp(subpatternTransferError(),"ERR SUBP_OFF")&&!beginTransferredSubpattern(0)&&note==bankBefore);
 subpatternsEnabled=true;isNowPlaying=true;assert(!beginTransferredSubpattern(0)&&note==bankBefore);
 isNowPlaying=false;assert(!beginTransferredSubpattern(toern_pattern_slots::count)&&note==bankBefore);
 // PATT marks only the loaded numbered family, always blue, on both layouts.
 currentMode=&loadSaveTrack;const unsigned loaded=loadedPatternFile();
 for(unsigned width:{16u,32u}) {
  maxX=width;loadSaveTrack.pos[3]=loaded+1;++patternBrowserRevision;textCalls.clear();showLoadSave();
  bool blueMark=false;
  for(const auto &call:textCalls)if(call.text==">"){assert(call.color==UI_BLUE&&call.x==1&&call.y==11);blueMark=true;}
  assert(blueMark);
  note[1][1]={11,73,100,1,60};++patternBrowserRevision;textCalls.clear();showLoadSave();
  blueMark=false;for(const auto &call:textCalls)if(call.text==">"){assert(call.color==UI_BLUE);blueMark=true;}
  assert(blueMark); // Edits do not change the marker's color.
  for(unsigned ui:{0u,1u,loaded+2}) {
   loadSaveTrack.pos[3]=ui;++patternBrowserRevision;textCalls.clear();showLoadSave();
   for(const auto &call:textCalls)assert(call.text!=">");
  }
 }
 // Clean unsaved pattern (loadedPatternFile()==0) can be saved into patterns/<n>/<n>.txt
 // and immediately activates the family for subpatterns (plus clean overwrite of an existing slot).
 resetFileSubpattern();SMP.file=0;subpatternFile=0;subpatternsEnabled=true;isNowPlaying=false;
 note=&noteBanks[0];clearLive();
 note[1][1]={2,99,100,1,64};updateLastPage();
 currentMode=&loadSaveTrack;loadSaveTrack.pos[3]=34;
 queuePatternFamilySave(33);family();
 assert(lastPatternSaveOk&&loadedPatternFile()==33&&SMP.file==33&&subpatternFile==33);
 assert(SD.exists("patterns/33/33.txt")&&subpatternCache[0]==note);
 // Subpattern selector opens immediately on the newly saved family and can switch to B.
 choose(1);assert(subpatternSlot==1);
 note[2][2]={3,88,100,1,67};subpatternDirtyMask|=1u<<1;flush();
 assert(SD.exists("patterns/33/33-B.txt"));
 // Overwriting an existing family from a clean unsaved pattern replaces A and removes stale B.
 resetFileSubpattern();SMP.file=0;subpatternFile=0;
 note=&noteBanks[0];clearLive();
 note[1][1]={5,77,100,1,70};updateLastPage();
 beginPatternFamilySave(33,true);family();
 assert(lastPatternSaveOk&&loadedPatternFile()==33&&SD.exists("patterns/33/33.txt")&&!SD.exists("patterns/33/33-B.txt"));
 reload(33);assert(note[1][1].channel==5&&note[1][1].midiPitch==70);
 // Subpattern selector allows all (A..H, 1..effectivePageCount) combinations, green if notes / blue if empty.
 maxX=16;currentMode=&draw;isNowPlaying=false;
 note[17][2]={4,90,100,1,62};updateLastPage(); // A has notes on p1 and p2
 appControllerSelectKeysCell(1,1);pump(40);assert(subpatternSlot==1);
 note[1][2]={6,90,100,1,65};note[33][2]={6,90,100,1,69};updateLastPage(); // B has notes on p1 and p3
 appControllerSelectKeysCell(2,1);pump(40);assert(subpatternSlot==2);
 note[1][3]={7,90,100,1,71};updateLastPage(); // C has notes on p1
 appControllerSelectKeysCell(0,1);pump(40);assert(subpatternSlot==0);flush();
 // Emptying B removes only B's notes; A and C stay intact both in RAM and on Launchpad masks.
 appControllerSelectKeysCell(1,1);pump(40);assert(subpatternSlot==1);
 clearLive();updateLastPage();
 for(unsigned i=0;i<400&&(appControllerSubpatternPageMask(0)!=3||appControllerSubpatternPageMask(2)!=1);++i)tick();
 assert(appControllerSubpatternPageMask(1)==0);
 assert(appControllerSubpatternPageMask(0)==3); // A still has p1+p2
 assert(appControllerSubpatternPageMask(2)==1); // C still has p1
 appControllerSelectKeysCell(0,1);pump(40);flush();
 // FN+enc selector traverses empty pages too and colors green (notes) vs blue (empty).
 fnHeld=true;subpatternTurn(0);ready(); // A1 (has notes)
 drawSubpatternOverlay();assert(!strcmp(overlayBuf,"A1")&&overlayColor==UI_GREEN);
 subpatternPageTurn(1);drawSubpatternOverlay();assert(!strcmp(overlayBuf,"A2")&&overlayColor==UI_GREEN);
 subpatternPageTurn(1);drawSubpatternOverlay();assert(!strcmp(overlayBuf,"A3")&&overlayColor==UI_BLUE);
 subpatternTurn(1);ready(); // B3 (empty)
 drawSubpatternOverlay();assert(!strcmp(overlayBuf,"B3")&&overlayColor==UI_BLUE);
 fnHeld=false;subpatternFnRelease();pump(40);
 assert(subpatternSlot==1&&GLOB.edit==3&&editpage==3);
 // Launchpad SESSION cueing while playing: subpattern cue, re-cue, cancel, and NEXT page cue.
 appControllerSelectKeysCell(0,1);pump(40);assert(subpatternSlot==0&&GLOB.page==1&&beatForUI==1);
 isNowPlaying=true;GLOB.page=1;GLOB.edit=1;beat=beatForUI=1;pendingPage=0;
 uint8_t cSlot=255;unsigned cPage=0;
 assert(!appControllerCuedKeysCell(cSlot,cPage));
 appControllerSelectKeysCell(0,2); // same-slot NEXT page cue
 assert(appControllerCuedKeysCell(cSlot,cPage)&&cSlot==0&&cPage==2);
 appControllerSelectKeysCell(2,1); // cue subpattern C1 (replaces same-slot page cue)
 assert(appControllerCuedKeysCell(cSlot,cPage)&&cSlot==2&&cPage==1);
 appControllerSelectKeysCell(1,4); // re-cue to B4 before boundary
 assert(appControllerCuedKeysCell(cSlot,cPage)&&cSlot==1&&cPage==4);
 appControllerSelectKeysCell(0,1); // tap current slot cancels subpattern cue
 assert(!appControllerCuedKeysCell(cSlot,cPage)&&!subpatternSwitchArmed&&!subpatternReady);
 // Cue C1, let it stage, and commit at boundary -> clears cue and lands on C1.
 appControllerSelectKeysCell(2,1);
 for(unsigned i=0;i<500&&!subpatternReady;++i)tick();
 assert(subpatternReady&&appControllerCuedKeysCell(cSlot,cPage)&&cSlot==2&&cPage==1);
 subpatternBoundary=true;assert(subpatternCommitAtStepStart());
 assert(subpatternSlot==2&&GLOB.page==1&&!appControllerCuedKeysCell(cSlot,cPage));
 // Inject the exact race: old B4 cue commits immediately before input is locked.
 auto stageCue=[&](){for(unsigned i=0;i<1000&&!subpatternReady;i++)tick();assert(subpatternReady);};
 auto commitCue=[&](){stageCue();subpatternBoundary=true;assert(subpatternCommitAtStepStart());applyCommittedSubpatternUi();};
 appControllerSelectKeysCell(0,1);commitCue();assert(subpatternSlot==0&&GLOB.edit==1);
 appControllerSelectKeysCell(1,4);stageCue();
 beforeStateGuard=[](){subpatternBoundary=true;assert(subpatternCommitAtStepStart());};
 appControllerSelectKeysCell(0,1); // Must now queue A1, not edit B after stale A comparison.
 assert(subpatternSlot==1&&appControllerCuedKeysCell(cSlot,cPage)&&cSlot==0&&cPage==1);
 commitCue();assert(subpatternSlot==0&&GLOB.page==1&&GLOB.edit==1);
 // The inverse: B becomes current just as B1 is pressed. B1 must remain a page cue.
 appControllerSelectKeysCell(1,4);stageCue();
 beforeStateGuard=[](){subpatternBoundary=true;assert(subpatternCommitAtStepStart());};
 appControllerSelectKeysCell(1,1);
 assert(subpatternSlot==1&&!subpatternSwitchArmed&&!subpatternReady&&GLOB.edit==1&&pendingPage==1);
 assert(appControllerCuedKeysCell(cSlot,cPage)&&cSlot==1&&cPage==1);
 GLOB.page=GLOB.edit=1;beat=beatForUI=1;pendingPage=0;
 // A published cue is immutable, even if a preview page changes before PIT runs.
 appControllerSelectKeysCell(0,1);stageCue();subpatternSelectedPage=4;
 overlayBuf[0]=0;drawSubpatternOverlay();assert(!overlayBuf[0]&&!subpatternOverlayVisible());
 assert(appControllerCuedKeysCell(cSlot,cPage)&&cSlot==0&&cPage==1);
 subpatternBoundary=true;assert(subpatternCommitAtStepStart());
 assert(subpatternSlot==0&&GLOB.page==1);
 const unsigned committedX=GLOB.x;
 GLOB.edit=4;editpage=4;GLOB.x=49; // stale hardware-counter read after commit
 applyCommittedSubpatternUi();assert(GLOB.edit==1&&editpage==1&&GLOB.x==committedX);
 // Cold reload + cooperative Launchpad slot page-mask scan discovers C1 on SD without exceeding 1-read budget.
 isNowPlaying=false;reload(33);
 lpKeysViewFlag=true;
 for(unsigned i=0;i<2000&&appControllerSubpatternPageMask(2)==0;++i)tick();
 assert(appControllerSubpatternPageMask(0)==3&&appControllerSubpatternPageMask(1)==0&&appControllerSubpatternPageMask(2)==1);
 lpKeysViewFlag=false;
 // UI occupancy follows RAM through the background scan, not a foreground walk.
 note[65][1]={4,99,100,1,60};
 const unsigned scanBefore=residentScanCell;
 drawSubpatternOverlay();
 assert(residentScanCell==scanBefore); // Overlay paint does not scan the grid.
 for(unsigned i=0;i<400&&!(appControllerSubpatternPageMask(0)&(1u<<4));++i) {
  const unsigned before=residentScanCell;tick();
  assert(residentScanCell==0||residentScanCell-before<=subpatternWorkBudget||before==0);
 }
 assert((appControllerSubpatternPageMask(0)&(1u<<4)) && subpatternCellHasNotes(0,5));
 note[65][1].channel=0;
 for(unsigned i=0;i<400&&(appControllerSubpatternPageMask(0)&(1u<<4));++i)tick();
 assert(!(appControllerSubpatternPageMask(0)&(1u<<4)));
 // An empty H16 is selectable, including during playback; explicit Save must
 // include its edits when we have already returned to A (without idle flush).
 appControllerSelectKeysCell(7,16);pump(40);assert(subpatternSlot==7&&GLOB.edit==16);
 assert(appControllerSubpatternPageMask(7)==0);
 note[256][16]={16,87,100,1,60};updateLastPage();
 appControllerSelectKeysCell(0,1);pump(40);assert(subpatternSlot==0);
 maxX=32;
 for(unsigned i=0;i<400&&appControllerSubpatternPageMask(7)!=128;++i)tick();
 assert(appControllerSubpatternPageMask(7)==128 && subpatternCellHasNotes(7,8));
 maxX=16;
 for(unsigned i=0;i<400&&appControllerSubpatternPageMask(7)!=32768;++i)tick();
 assert(appControllerSubpatternPageMask(7)==32768);
 captureSaveProgress=true;saveProgress.clear();
 beginPatternFamilySave(33,true);family();assert(lastPatternSaveOk);
 captureSaveProgress=false;
 assert(!saveProgress.empty());for(unsigned i=1;i<saveProgress.size();++i)assert(saveProgress[i]>=saveProgress[i-1]);
 assert(saveProgress.back()>=98);
 assert((*SD.files["patterns/33/33-H.txt"])[(MAX_STEPS*maxY-1)*4]==16);
 reload(33);appControllerSelectKeysCell(7,16);pump(100);
 assert(subpatternSlot==7&&note[256][16].channel==16);
 // Same-file multi-letter save failure restores the entire original family.
 auto oldSameA=*SD.files["patterns/33/33.txt"],oldSameH=*SD.files["patterns/33/33-H.txt"];
 note[256][16].velocity=53;updateLastPage();
 appControllerSelectKeysCell(0,1);pump(40);note[1][1].velocity=42;updateLastPage();
 SD.failRenameOnceTo="patterns/33/33-H.txt";
 beginPatternFamilySave(33,true);family();assert(!lastPatternSaveOk);
 assert(*SD.files["patterns/33/33.txt"]==oldSameA && *SD.files["patterns/33/33-H.txt"]==oldSameH);
 beginPatternFamilySave(33,true);family();assert(lastPatternSaveOk);
 reload(33);assert(note[1][1].velocity==42);
 appControllerSelectKeysCell(7,16);pump(100);assert(note[256][16].velocity==53);
 // Device overview: left label, right A-H grid; no Launchpad required.
 maxX=32;updateLastPage();GLOB.edit=1;editpage=1;isNowPlaying=false;fnHeld=true;subpatternTurn(0);ready();
 subpatternSelected=0;subpatternSelectedPage=1;now=200;
 pixelCalls.clear();textCalls.clear();drawSubpatternOverlay();
 assert(textCalls.back().text=="A1" && textCalls.back().x==2);
 auto pixelAt=[&](int x,int y){uint32_t value=0;for(auto p:pixelCalls)if(p.x==x&&p.y==y)value=p.rgb;return value;};
 assert(pixelAt(17,15)==0x00ff00); // Preview A1 returns to A's letter color on the off phase.
 assert(pixelAt(17,13)==0x000023); // Empty B1 stays a dark blue dot.
 assert(pixelAt(31,1)==0x88ff00); // H8 contains step 256 after switching width.
 assert(pixelAt(20,16)==0x787878); // Selected A row keeps a dim white frame away from the cursor.
 assert(pixelAt(32,15)==0x787878); // The A-row frame closes on the right edge.
 assert(pixelAt(17,16)==0xff0000&&pixelAt(16,15)==0xff0000); // Cursor A1 is a red square.
 now=0;pixelCalls.clear();drawSubpatternOverlay();
 assert(pixelAt(17,1)==0xffffff); // Active H1 flashes white.
 assert(pixelAt(17,15)==0x0000ff); // Preview A1 flashes blue on the same phase.
 assert(pixelAt(17,16)==0xff0000); // Cursor square stays red while the cell blinks.
 now=200;pixelCalls.clear();drawSubpatternOverlay();
 assert(pixelAt(17,1)==0x000023); // Empty current H1 returns to the dark empty dot.
 subpatternSelected=7;subpatternSelectedPage=8;pixelCalls.clear();drawSubpatternOverlay();
 assert(pixelAt(31,1)==0x88ff00); // Cursor H8 stays on its lime dot.
 assert(pixelAt(20,2)==0x787878); // Selected H row keeps its dim white frame.
 assert(pixelAt(31,2)==0xff0000&&pixelAt(32,1)==0xff0000); // Cursor H8 is a red square on the panel edge.
 subpatternSelected=0;subpatternSelectedPage=1;
 // Cold siblings are scanned for the device even without SESSION/Launchpad.
 fnHeld=false;subpatternCancelPreview();reload(33);maxX=32;updateLastPage();
 lpKeysViewFlag=false;fnHeld=true;subpatternTurn(0);ready();
 for(unsigned i=0;i<2000&&appControllerSubpatternPageMask(7)==0;++i)tick();
 assert(appControllerSubpatternPageMask(7)==128);
 fnHeld=false;subpatternFnRelease();
 // Page preview stays available while a cold letter is still loading.
 reload(33);maxX=32;updateLastPage();isNowPlaying=false;
 fnHeld=true;subpatternTurn(1);tick();assert(!subpatternGridReady);
 const unsigned pageBefore=subpatternSelectedPage?subpatternSelectedPage:1;
 subpatternPageTurn(1);assert(subpatternSelectedPage==pageBefore+1);
 fnHeld=false;subpatternSelector=false;subpatternCancelPreview();
 // A cached letter must not publish a zero mask that later looks empty.
 appControllerSelectKeysCell(1,1);pump(200);assert(subpatternSlot==1);
 fnHeld=true;subpatternTurn(0);ready();
 for(unsigned i=0;i<800;++i)tick();
 assert((residentPageMaskKnown&1)&&residentPageMasks[0]);
 const uint16_t keptA=subpatternOverviewMask(0);
 assert(keptA&&note==&noteBanks[subpatternSlot]);
 fnHeld=false;subpatternFnRelease();
 appControllerSelectKeysCell(0,1);pump(200);assert(subpatternSlot==0&&note==&noteBanks[0]);
 assert(subpatternOverviewMask(0)==keptA);
 // Letter G owns bank 6. A leftover pattern in that bank is cleared on load.
 for(unsigned x=1;x<=MAX_STEPS;++x)noteBankPut(noteBanks[6],x,1,Note{9,90,100,1,60});
 fnHeld=true;subpatternSelected=6;subpatternSelector=true;subpatternStartLoad(6);
 for(unsigned i=0;i<4000&&!subpatternGridReady;++i)tick();
 assert(subpatternGridReady&&subpatternCache[6]==&noteBanks[6]&&note==&noteBanks[0]);
 for(unsigned x=1;x<=MAX_STEPS;++x)assert(cellOf(&noteBanks[6],x,1).channel!=9);
 fnHeld=false;subpatternCancelPreview();
 maxX=32;updateLastPage();
 // Copy the PLAYING page (A2), not the edit page (A1), to a cold F4.
 isNowPlaying=true;GLOB.page=2;GLOB.edit=1;editpage=1;beat=beatForUI=33;
 note[33][2]={5,88,69,2,64};updateLastPage();
 SD.files["patterns/33/33-F.txt"]=std::make_shared<std::vector<uint8_t>>(*SD.files["patterns/33/33.txt"]);
 (*SD.files["patterns/33/33-F.txt"])[0]=9;subpatternCache[5]=nullptr;subpatternResidentMask&=(uint8_t)~(1u<<5);
 auto sourceGrid=note;const unsigned oldX=GLOB.x;
 noteBankPut(*note.bank,33,2,Note{7,55,80,2,63});
 assert(appControllerCopyKeysCell(5,4));assert(subpatternPageCopyBusy);
 assert(copiedSourceSlot==255&&copiedTargetSlot==255); // No success flash while loading.
 note[33][2].velocity=12; // Snapshot must retain 88 while the cold destination loads.
 for(unsigned i=0;i<1000&&subpatternPageCopyBusy;i++)tick();
 assert(!subpatternPageCopyBusy&&subpatternSlot==0&&note==sourceGrid);
 assert(copiedSourceSlot==0&&copiedSourcePage==2&&copiedTargetSlot==5&&copiedTargetPage==4);
 assert(GLOB.page==2&&GLOB.edit==1&&GLOB.x==oldX&&beat==33&&!subpatternReady&&!subpatternSwitchArmed&&pendingPage==0);
 assert(cellOf(subpatternCache[5],97,2).channel==5&&cellOf(subpatternCache[5],97,2).velocity==88);
 assert(cellOf(subpatternCache[5],97,2).probability==69&&cellOf(subpatternCache[5],97,2).condition==2&&cellOf(subpatternCache[5],97,2).midiPitch==64);
 assert(noteBankHasVoice(*subpatternCache[5],97,2,7));
 assert(subpatternMetadata[5].pages[7] & (1u<<3));
 assert(subpatternMetadata[5].rows[7] & (1u<<1));
 assert(cellOf(subpatternCache[5],1,1).channel==9); // Other destination pages survive.
 assert(subpatternDirtyMask&(1u<<5));
 // Same-letter page copy also leaves the running page/cursor unchanged.
 assert(appControllerCopyKeysCell(0,3));
 for(unsigned i=0;i<400&&subpatternPageCopyBusy;++i)tick();
 assert(!subpatternPageCopyBusy);
 assert(note[65][2].velocity==12&&GLOB.page==2&&GLOB.edit==1&&beat==33);
 // Copying an empty running page clears only the destination page.
 GLOB.page=7;beat=beatForUI=193;assert(appControllerCopyKeysCell(5,4));
 for(unsigned i=0;i<400&&subpatternPageCopyBusy;++i)tick();
 assert(!subpatternPageCopyBusy&&cellOf(subpatternCache[5],97,2).channel==0&&cellOf(subpatternCache[5],1,1).channel==9&&subpatternSlot==0);
 // Restore a nonempty copy, then save/reload its inactive destination.
 GLOB.page=2;beat=beatForUI=33;assert(appControllerCopyKeysCell(5,4));
 for(unsigned i=0;i<400&&subpatternPageCopyBusy;++i)tick();
 assert(!subpatternPageCopyBusy);
 isNowPlaying=false;beginPatternFamilySave(33,true);family();assert(lastPatternSaveOk);
 reload(33);appControllerSelectKeysCell(5,4);pump(100);
 assert(subpatternSlot==5&&note[97][2].channel==5&&note[97][2].velocity==12&&note[1][1].channel==9);
 // Copy in SINGLE and paste to another channel while the transport runs.
 {
   const auto backup = *note.bank;
   const auto savedGlob = GLOB;
   currentMode=&singleMode;GLOB.singleMode=true;isNowPlaying=true;
   subpatternErrorUntil=subpatternSuccessUntil=0;
   noteBankClear(*note.bank);
   noteBankPut(*note.bank,33,2,Note{5,71,82,3,64});
   noteBankPut(*note.bank,33,2,Note{6,92,100,1,55});
   noteBankPut(*note.bank,65,2,Note{6,85,100,1,60});
   noteBankPut(*note.bank,66,2,Note{7,55,100,1,60});
   GLOB.currentChannel=5;GLOB.edit=2;editPageClipboard(false);
   assert(GLOB.activeCopy && tmpBank.count==1 && tmpBank.notes[0].step==1);
   GLOB.currentChannel=7;GLOB.edit=3;editPageClipboard(true);
   Note pasted{};
   assert(!GLOB.activeCopy && noteBankVoice(*note.bank,65,2,7,pasted));
   assert(pasted.velocity==71 && pasted.probability==82 && pasted.condition==3 && pasted.midiPitch==64);
   assert(noteBankHasVoice(*note.bank,65,2,6) && !noteBankHasVoice(*note.bank,66,2,7));
   assert(isNowPlaying && (voicePageMask[7] & 4));
   noteBankCopy(*note.bank,backup);GLOB=savedGlob;currentMode=&draw;isNowPlaying=false;
   updateLastPage();
 }
 // Full active bank: a refused paste preserves all records and masks.
 {
   const auto backup = *note.bank;
   noteBankClear(*note.bank);
   for (unsigned i=0;i<512;++i) noteBankPut(*note.bank,33+i/16,1+i%16,Note{2,88,100,1,255});
   const auto full = *note.bank;
   const auto mask = subpatternMetadata[subpatternSlot].mask;
   StoredNote clip = storedFromNote(1,2,Note{5,57,90,2,63});
   assert(!replacePatternPage(*note.bank,1,32,&clip,1,1,0,0,subpatternSlot,nullptr));
   assert(fullNotices>0);
   assert(noteBankEqual(full,*note.bank) && subpatternMetadata[subpatternSlot].mask==mask);
   noteBankEraseAt(*note.bank,511);
   assert(replacePatternPage(*note.bank,33,32,&clip,1,1,5,7,subpatternSlot,nullptr));
   assert(noteBankHasVoice(*note.bank,33,2,7) && noteBankHasVoice(*note.bank,33,2,2));
   noteBankCopy(*note.bank,backup);
   updateLastPage();
 }
 // Per-letter page mutes restore independently; channel volume stays live.
 SMP_PATTERN_MODE=true;isNowPlaying=false;
 memset(pageMutes,0,sizeof(pageMutes));pageMutes[0][1]=true;pageMutes[3][2]=true;
 SMP.channelVol[1]=7;updateLastPage(); // F's own page mute map
 const unsigned familyFile=loadedPatternFile();
 uint8_t originalSlot=subpatternSlot;
 appControllerSelectKeysCell(1,1);pump(100);assert(subpatternSlot==1);
 memset(pageMutes,0,sizeof(pageMutes));pageMutes[0][2]=true;pageMutes[3][1]=true;
 updateLastPage();
 appControllerSelectKeysCell(originalSlot,1);pump(100);
 assert(pageMutes[0][1]&&!pageMutes[0][2]&&pageMutes[3][2]&&!pageMutes[3][1]);
 assert(SMP.channelVol[1]==7);
 beginPatternFamilySave(familyFile,true);family();assert(lastPatternSaveOk);
 reload(familyFile);SMP.channelVol[1]=13;appControllerSelectKeysCell(1,1);pump(100);
 assert(SMP.channelVol[1]==13);
 assert(!pageMutes[0][1]&&pageMutes[0][2]&&pageMutes[3][1]&&!pageMutes[3][2]);
 appControllerSelectKeysCell(originalSlot,1);pump(100);
 assert(pageMutes[0][1]&&!pageMutes[0][2]&&pageMutes[3][2]);
 // GLOB keeps the shared gate across a bank switch while loading its dormant PAGE map.
 patternGlobalMix=true;globalMutes[1]=true;globalMutes[2]=false;
 appControllerSelectKeysCell(1,1);pump(100);
 assert(SMP.mute[1]&&!SMP.mute[2]&&!pageMutes[0][1]&&pageMutes[0][2]);
 patternGlobalMix=false;globalMutes[1]=false;
 appControllerSelectKeysCell(originalSlot,1);pump(100);
 assert(SMP.mute[1]&&!SMP.mute[2]);
 // A late mute edit while another bank is ready must stay with its source.
 isNowPlaying=true;GLOB.page=GLOB.edit=2;editpage=2;beat=beatForUI=33;
 appControllerSelectKeysCell(1,1);stageCue();
 pageMutes[1][3]=true;subpatternRememberPageMute(2,3,true);
 subpatternBoundary=true;assert(subpatternCommitAtStepStart());applyCommittedSubpatternUi();
 isNowPlaying=false;appControllerSelectKeysCell(originalSlot,2);pump(100);
 assert(pageMutes[1][3]&&SMP.channelVol[1]==13);
 // Fixed banks: an empty letter stays empty, and selecting A1 while playing keeps A.
 reload(33);maxX=32;updateLastPage();isNowPlaying=true;
 auto liveA=note;const uint8_t liveChannel=note[1][1].channel?note[1][1].channel:note[1][2].channel;
 assert(liveA==&noteBanks[0]&&liveChannel);
 appControllerSelectKeysCell(1,1);
 for(unsigned i=0;i<2000&&!subpatternReady;++i)tick();
 assert(subpatternReady);subpatternBoundary=true;assert(subpatternCommitAtStepStart());applyCommittedSubpatternUi();
 assert(subpatternSlot==1&&note==&noteBanks[1]&&note!=liveA);
 for(unsigned x=1;x<=MAX_STEPS;++x)for(unsigned y=1;y<=maxY;++y)assert(note[x][y].channel==0);
 assert(liveA[1][1].channel==liveChannel||liveA[1][2].channel==liveChannel);
 // playNote redirects `note` through ToernNoteScope. A boundary commit must survive that scope.
 {
   auto committed=note;
   {ToernNoteScope<decltype(note)> playback(note,note);note=&noteBanks[1];}
   assert(note==committed&&note==&noteBanks[1]);
   note=&noteBanks[0];
   {ToernNoteScope<decltype(note)> outer(note,&noteBanks[0]);
    {ToernNoteScope<decltype(note)> inner(note,&noteBanks[2]);assert(note==&noteBanks[2]);}
    assert(note==&noteBanks[0]);}
   assert(note==&noteBanks[0]);
   note=committed;
 }
 // A stray pointer at the previous letter must not copy that letter into the empty bank.
 note=&noteBanks[0];subpatternSyncActiveMetadata();
 assert(note==&noteBanks[1]&&subpatternSlot==1);
 assert(noteBanks[1].count==0);
 assert(cellOf(&noteBanks[0],1,1).channel==liveChannel||cellOf(&noteBanks[0],1,2).channel==liveChannel);
 // Releasing FN onto another letter hides the live source until that bank is shown.
 isNowPlaying=true;fnHeld=true;subpatternTurn(-1);
 assert(subpatternForeignGrid());
 fnHeld=false;subpatternFnRelease();
 assert(subpatternForeignGrid()&&subpatternSwitchArmed);
 for(unsigned i=0;i<2000&&!subpatternReady;++i)tick();
 assert(subpatternReady&&subpatternForeignGrid());
 subpatternBoundary=true;assert(subpatternCommitAtStepStart());applyCommittedSubpatternUi();
 assert(!subpatternForeignGrid()&&subpatternSlot==0&&note==&noteBanks[0]);
 appControllerSelectKeysCell(1,1);
 for(unsigned i=0;i<2000&&!subpatternReady;++i)tick();
 assert(subpatternReady);subpatternBoundary=true;assert(subpatternCommitAtStepStart());applyCommittedSubpatternUi();
 assert(subpatternSlot==1&&note==&noteBanks[1]);
 fnHeld=true;subpatternTurn(-1);ready();
 assert(subpatternViewedNote(1,1).channel||subpatternViewedNote(1,2).channel);
 assert(cellOf(&noteBanks[0],1,1).channel==liveA[1][1].channel&&cellOf(&noteBanks[0],1,2).channel==liveA[1][2].channel);
 fnHeld=false;subpatternFnRelease();
 for(unsigned i=0;i<2000&&!subpatternReady;++i)tick();
 assert(subpatternReady);subpatternBoundary=true;assert(subpatternCommitAtStepStart());applyCommittedSubpatternUi();
 assert(subpatternSlot==0&&note==&noteBanks[0]&&(note[1][1].channel||note[1][2].channel));
 // F3 notes stay on page 3 even when F1 is empty, and a playing switch does not recenter the label.
 isNowPlaying=false;appControllerSelectKeysCell(5,3);pump(200);
 assert(subpatternSlot==5);
 for(unsigned x=1;x<=MAX_STEPS;++x)for(unsigned y=1;y<=maxY;++y)note[x][y]={0,100,100,1,255};
 note[1][1]={0,100,100,1,255};note[(3-1)*maxX+1][2]={4,90,100,1,60};updateLastPage();
 assert(!note[1][2].channel&&note[(3-1)*maxX+1][2].channel==4);
 appControllerSelectKeysCell(0,1);pump(200);assert(subpatternSlot==0);
 isNowPlaying=true;GLOB.page=GLOB.edit=1;editpage=1;beat=beatForUI=1;GLOB.x=1;
 fnHeld=true;subpatternTurn(1); // toward F from A, five steps if needed
 for(int i=0;i<5&&subpatternSelected!=5;++i)subpatternTurn(1);
 ready();
 while(subpatternSelectedPage<3)subpatternPageTurn(1);
 fnHeld=false;subpatternFnRelease();
 for(unsigned i=0;i<2000&&!subpatternReady;++i)tick();
 assert(subpatternReady&&subpatternForeignGrid());
 overlayBuf[0]=0;drawSubpatternOverlay();assert(!overlayBuf[0]&&!subpatternOverlayVisible());
 unsigned pinned=0;assert(subpatternPinnedEditPage(pinned)&&pinned==3&&subpatternCursorPage()==3);
 // A later FN+encoder 2 turn retargets the waiting switch instead of being ignored.
 fnHeld=true;subpatternTurn(-1);assert(subpatternSelector&&!subpatternReady&&!subpatternSwitchArmed);
 fnHeld=false;subpatternCancelPreview();
 isNowPlaying=true;appControllerSelectKeysCell(5,3);
 for(unsigned i=0;i<2000&&!subpatternReady;++i)tick();
 assert(subpatternReady);subpatternBoundary=true;assert(subpatternCommitAtStepStart());
 assert(subpatternSlot==5&&GLOB.edit==3&&GLOB.page==3&&beatForUI==(3-1)*maxX+1&&lastPage>=3);
 assert(!note[1][2].channel&&note[(3-1)*maxX+1][2].channel==4);
 GLOB.edit=1;editpage=1;GLOB.x=1; // stale page-1 cursor after the boundary commit
 assert(subpatternCursorPage()==3);
 applyCommittedSubpatternUi();
 assert(GLOB.edit==3&&editpage==3&&GLOB.x==(3-1)*maxX+1);
 assert(!cellOf(&noteBanks[5],1,2).channel&&cellOf(&noteBanks[5],(3-1)*maxX+1,2).channel==4);
 isNowPlaying=false;appControllerSelectKeysCell(0,1);pump(200);assert(subpatternSlot==0);
 // Unsaved notes blink red until save writes the RAM helper.
 unsigned unsavedStep=0;
 for(unsigned page=1;page<=16&&!unsavedStep;++page)if(!(subpatternOverviewMask(0)&(1u<<(page-1))))unsavedStep=(page-1)*maxX+1;
 assert(unsavedStep);
 note[unsavedStep][3]={4,90,100,1,60};updateLastPage();
 assert(subpatternUnsavedMask(0)&(1u<<((unsavedStep-1)/maxX)));
 assert(toern_subpattern_visual::cellRgb(0,true,false,false,0,true)==0xff0000);
 assert(toern_subpattern_visual::cellRgb(7,true,true,false,0,false)==0xffffff);
 assert(toern_subpattern_visual::cellRgb(0,true,false,false,0,true)==toern_subpattern_visual::cellRgb(0,true,false,false,199,true));
 assert(toern_subpattern_visual::cellRgb(7,true,true,false,200,false)==0x88ff00); // Active H returns to lime.
 assert(toern_subpattern_visual::cellRgb(0,true,false,true,200,false)==0x00ff00); // Cursor A returns to green.
 assert(toern_subpattern_visual::cellRgb(0,true,false,false,200,true)==0x00ff00);
 assert(toern_subpattern_visual::cellRgb(0,true,true,true,0,false)==0xffffff);
 assert(toern_subpattern_visual::cellRgb(0,true,true,true,200,false)==0x0000ff);
 assert(toern_subpattern_visual::cellRgb(0,true,true,true,400,false)==0x00ff00);
 assert(toern_subpattern_visual::cellRgb(0,true,true,true,0,true)==0xffffff);
 assert(toern_subpattern_visual::cellRgb(0,true,true,true,200,true)==0x0000ff);
 assert(toern_subpattern_visual::cellRgb(0,true,true,true,400,true)==0xff0000);
 assert(toern_subpattern_visual::cellRgb(0,true,true,false,200,true)==0xff0000);
 assert(toern_subpattern_visual::cellRgb(1,true,false,true,0,true)==0x0000ff);
 assert(toern_subpattern_visual::cellRgb(1,true,false,true,200,true)==0xff0000);
 assert(toern_subpattern_visual::cellRgb(3,true,true,false,200,false)==0xff0000); // Saved active D returns to red.
 assert(toern_subpattern_visual::cellRgb(3,true,true,true,400,true)==0x400000); // Unsaved D keeps a dark-red rest.
 assert(toern_subpattern_visual::cellRgb(3,true,false,false,0,true)==0xff0000);
 assert(toern_subpattern_visual::cellRgb(3,true,false,false,200,true)==0x400000);
 assert(toern_subpattern_visual::cellRgb(7,false,true,false,200,false)==0x000023);
 assert(toern_subpattern_visual::cellRgb(1,false,false,false,0,false)==0x000023);
 assert(toern_subpattern_visual::cellRgb(1,false,false,false,200,false)==0x000023);
 beginPatternFamilySave(33,true);family();assert(lastPatternSaveOk&&SD.exists("patterns/33/33.sub"));
 assert(!subpatternUnsavedMask(0));
 // Reload trusts the helper and does not need sibling pattern files for occupancy.
 SD.files.erase("patterns/33/33-C.txt");
 reload(33);assert(SD.exists("patterns/33/33.sub"));
 assert(appControllerSubpatternPageMask(2)==1);
 // A pending background save finishes instead of rejecting the pattern load.
 note[3][3]={5,80,100,1,61};updateLastPage();subpatternDirtyMask|=1u;
 tick();assert(subpatternWriteJob.busy()||subpatternDirtyMask);
 const int failuresBefore=failureReports;currentMode=&loadSaveTrack;
 loadPattern(false,33);assert(!subpatternErrorUntil&&failureReports==failuresBefore&&note==&noteBanks[subpatternSlot]);
 puts("PASS: bounded jobs, subpattern transfers, storage/recovery, confirmation, live edits and a blue loaded-PATT marker on both layouts.");
}
'''

page_encoders = """
struct PageTurnBinding { int page; };
PageTurnBinding gridTurnsForMode() { return {2}; }
bool ctrlPageActive() { return gridTurnsForMode().page >= 0; }
bool gridGainOwnsPage(PageTurnBinding) { return false; }
"""
page_encoders += main[main.index('int ctrlPageEncoder() {'):].split('}',1)[0] + '}\n'
page_encoders += main[main.index('void syncCtrlPageEncoder(unsigned page) {'):main.index('\n}',main.index('void syncCtrlPageEncoderMax() {'))+2]
gate = main[main.index('static bool canEditPageClipboard() {'):].split('}',1)[0] + '}\n'
clipboard = main[main.index('FLASHMEM static void editPageClipboard(bool paste) {'):main.index('FLASHMEM void toggleCopyPaste() {')]
harness = harness.replace('CLIPBOARD', gate + clipboard)
harness = harness.replace('PAGE_ENCODERS',page_encoders)
harness = harness.replace('PAGE_MIX_ACTIVE',main[main.index('static inline bool pageMixActive() {'):main.index('static bool pageVolumesActive() {')])
harness = harness.replace('SAMPLE', sample).replace('DEVICE', device)
harness = harness.replace('NoteGridView note=&noteBanks[0];', 'NoteGridView note=&noteBanks[0];\n#define SAMPLE_POLY 3').replace('STATE', state).replace('HELPERS', helpers).replace('VALIDATOR', validator).replace('SLOTS', slots).replace('LOADER', loader).replace('RENDERER', renderer).replace('FNDELETE', fn_delete).replace('CONFIRMBUTTONS', confirm_buttons)
with tempfile.TemporaryDirectory(prefix='toern-subpatterns-') as tmp:
 p=Path(tmp);(p/'test.cpp').write_text(harness)
 flags=['c++','-std=c++17','-O1','-Wno-deprecated-declarations','-fsanitize=address,undefined','-I',str(root/'src'),'-I',str(root)]
 if sys.platform=='darwin':flags+=['-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
 subprocess.run(flags+[str(p/'test.cpp'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
