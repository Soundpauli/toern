"""Run multi-voice generation around occupied channels and shared cells."""
from pathlib import Path
import subprocess,tempfile
root=(Path(__file__).resolve().parents[2] / 'platformio')
source=(root/'toern_generate.ino').read_text()
def function(signature, text=source):
    start=text.index(signature);end=text.index('{',start)+1;depth=1
    while depth:
        depth+=(text[end]=='{')-(text[end]=='}');end+=1
    return text[start:end]
code=r'''
#include <cassert>
#include <cstdint>
#include <cstring>
#include <algorithm>
using std::min;using std::max;
#define FLASHMEM
#define PROGMEM
#define constrain(v,a,b) std::clamp((v),(a),(b))
constexpr unsigned maxX=16,MAX_STEPS=64;
constexpr uint8_t NOTE_MIDI_PITCH_NONE=255;
struct Note {uint8_t channel=0,velocity=127,probability=100,condition=1,midiPitch=255;};
#include "src/toern_note_store.h"
uint8_t noteDisplayFocus=0;
#define MATRIX_WIDTH 16
#define maxY 16
NoteBank liveBank{};
NoteBank undoBank{};
NoteGridView note=&liveBank;
NoteGridView pageTmp=&undoBank;
struct {int edit=2,page=1;} GLOB;
bool SMP_PATTERN_MODE=false,patternGlobalMix=false,childLockEnabled=false;
bool globalMutes[16]={},pageMutes[4][16]={};
bool appControllerMuteAllActive(){return false;}
bool appPerformanceActive(){return false;}bool appPerformanceMuted(int){return false;}
bool isChildVoiceMuted(int ch){return ch==14;}
uint32_t seed=1;
int random(int high){seed=1664525u*seed+1013904223u;return (seed>>1)%high;}
int random(int low,int high){return low+random(high-low);}
int companionEffectivePages(){return 4;}int companionActivePages(){return 1;}
int updates=0,generated=0,contextsWithExisting=0;
void updateLastPage(){++updates;}
bool isChildVoiceDisabled(int ch){return ch==14;}
struct CompanionContext {int count=0;};struct CompanionHarmony{};struct CompanionGroove{};
CompanionContext analyzeCompanionContext(int first,int last,int focus,uint8_t excluded){
 assert(first==1&&last>=focus);int count=0;
 for(unsigned step=(focus-1)*16+1;step<=unsigned(focus)*16;++step)
  for(uint16_t i=0;i<liveBank.count;++i){
   const StoredNote &item=liveBank.notes[i];
   if(item.step==step&&item.channel&&item.channel!=excluded)++count;
  }
 if(count)++contextsWithExisting;return {count};
}
CompanionHarmony companionMakeHarmony(const CompanionContext&,int){return {};}
CompanionGroove companionMakeGroove(const CompanionContext&,int,int){return {};}
bool generationUndoValid=false;unsigned generationUndoPage=0;unsigned generationUndoWidth=0;
static Note makeNote(uint8_t ch,uint8_t vel,uint8_t prob,uint8_t cond,uint8_t pitch){
 return Note{ch,vel,prob,cond,pitch};
}
static bool sameNote(unsigned step,unsigned row,uint8_t ch,const Note &want){
 Note got{};
 return noteBankVoice(liveBank,(uint16_t)step,(uint8_t)row,ch,got)&&memcmp(&got,&want,sizeof(Note))==0;
}
static bool bankHasAll(const NoteBank &before){
 for(uint16_t i=0;i<before.count;++i){
  const StoredNote &item=before.notes[i];
  if(!sameNote(item.step,item.row,item.channel,noteFromStored(item)))return false;
 }
 return true;
}
static void clearLive(){noteBankClear(liveBank);noteBankClear(undoBank);generationUndoValid=false;}
'''
code+=function('static inline bool pageMixActive() {', (root/'toern.ino').read_text())+'\n'
code+=function('FLASHMEM bool getMuteStateForUI(', (root/'toern.ino').read_text())+'\n'
for signature in ['static inline uint8_t clampVel(', 'static inline bool genCellOccupied(',
                  'static inline bool genHasVoice(', 'static inline void placeGenNote(',
                  'FLASHMEM static int companionFreeRow(unsigned int step, int preferred, uint8_t channel) {',
                  'FLASHMEM static int companionChannelStepLimit(', 'FLASHMEM static bool companionPlaceLimited(',
                  'FLASHMEM static void captureGenerationUndo(', 'FLASHMEM bool undoLastGeneration()']:
    code+=function(signature)+'\n'
code+=r'''
void generateCompanionChannelPage(int page,uint8_t ch,const CompanionContext &ctx,const CompanionHarmony&,const CompanionGroove&,int){
 assert(ch!=14);++generated;
 // Place on the preferred row even when another voice already occupies it.
 for(unsigned step=(page-1)*16+1;step<=unsigned(page)*16;++step)
  companionPlaceLimited(step,6,ch,80+ctx.count%30);
}
'''+function('FLASHMEM void drawRandomsMultiPage()')+r'''
int main(){
 for(unsigned trial=1;trial<=200;++trial){
  clearLive();
  seed=trial;generated=contextsWithExisting=0;
  assert(noteBankPut(liveBank,17,6,makeNote(1,77,35,22,60)));
  assert(noteBankPut(liveBank,20,8,makeNote(6,81,62,7,41)));
  assert(noteBankPut(liveBank,22,5,makeNote(11,65,24,2,72)));
  assert(noteBankPut(liveBank,29,13,makeNote(13,99,88,3,127)));
  assert(noteBankPut(liveBank,2,4,makeNote(2,49,11,8,36))); // A different page is never changed.
  NoteBank before=liveBank;drawRandomsMultiPage();
  assert(contextsWithExisting>0&&generated>0);
  assert(bankHasAll(before));
  const unsigned protectedChannels=(1u<<1)|(1u<<6)|(1u<<11)|(1u<<13);
  for(uint16_t i=0;i<liveBank.count;++i){
   const StoredNote &item=liveBank.notes[i];
   if(item.step<17||item.step>32){
    Note kept{};assert(noteBankVoice(before,item.step,item.row,item.channel,kept));
    continue;
   }
   Note old{};
   if(noteBankVoice(before,item.step,item.row,item.channel,old))continue;
   assert(!(protectedChannels&(1u<<item.channel)));
   assert(item.row==6); // Foreign notes no longer move the generated row.
  }
  assert(noteBankHasVoice(liveBank,17,6,1));
  assert(undoLastGeneration());
  assert(noteBankEqual(before,liveBank));
  assert(!undoLastGeneration());
 }
 // A page filled with voice 1 keeps those notes. Other voices may share the cells.
 clearLive();
 for(unsigned step=17;step<=32;++step)for(unsigned row=1;row<=16;++row)
   assert(noteBankPut(liveBank,(uint16_t)step,(uint8_t)row,makeNote(1,60,40,3,64)));
 NoteBank filled=liveBank;
 bool added=false;
 for(unsigned trial=1;trial<=40&&!added;++trial){
  liveBank=filled;noteBankClear(undoBank);generationUndoValid=false;seed=trial;generated=0;
  drawRandomsMultiPage();
  assert(bankHasAll(filled));
  for(uint16_t i=0;i<liveBank.count;++i)if(liveBank.notes[i].channel!=1){added=true;assert(liveBank.notes[i].row==6);}
  assert(undoLastGeneration());
  assert(noteBankEqual(filled,liveBank));
 }
 assert(added);
 // Voice 11 may share a cell with another voice, and still keeps one of its own notes per cell.
 clearLive();
 assert(noteBankPut(liveBank,17,6,makeNote(1,70,100,1,60)));
 assert(companionPlaceLimited(17,6,11,80));
 assert(noteBankHasVoice(liveBank,17,6,1)&&noteBankHasVoice(liveBank,17,6,11));
 Note first{};assert(noteBankVoice(liveBank,17,6,11,first)&&first.velocity==80);
 assert(companionPlaceLimited(17,6,11,70));
 assert(noteBankVoice(liveBank,17,6,11,first)&&first.velocity==80);
 unsigned voice11=0;
 for(uint16_t i=0;i<liveBank.count;++i)if(liveBank.notes[i].step==17&&liveBank.notes[i].channel==11)++voice11;
 assert(voice11==2);
 // Each voice can be the sole unmuted candidate. Edited page differs from playback.
 const int channels[]={1,2,3,4,5,6,7,8,11,13,14};
 unsigned coverage=0;
 for(int mode=0;mode<3;++mode)for(int allowed:channels)for(int trial=1;trial<=80;++trial){
  clearLive();
  SMP_PATTERN_MODE=mode!=0;patternGlobalMix=mode==2;seed=trial;
  for(int ch=0;ch<16;++ch){
   globalMutes[ch]=mode==1?ch==allowed:ch!=allowed;
   pageMutes[1][ch]=mode==1?ch!=allowed:ch==allowed;
   pageMutes[0][ch]=ch==allowed;
  }
  drawRandomsMultiPage();
  for(uint16_t i=0;i<liveBank.count;++i){
   const int ch=liveBank.notes[i].channel;
   if(liveBank.notes[i].step>=17&&liveBank.notes[i].step<=32){assert(ch==allowed&&ch!=14);coverage|=1u<<ch;}
  }
 }
 assert(coverage==((1u<<1)|(1u<<2)|(1u<<3)|(1u<<4)|(1u<<5)|(1u<<6)|(1u<<7)|(1u<<8)|(1u<<11)|(1u<<13)));
 // All muted: existing muted notes and every empty slot remain unchanged.
 clearLive();
 assert(noteBankPut(liveBank,17,6,makeNote(6,91,35,7,42)));
 for(int ch=0;ch<16;++ch)globalMutes[ch]=true;
 SMP_PATTERN_MODE=false;
 NoteBank muted=liveBank;drawRandomsMultiPage();
 assert(noteBankEqual(muted,liveBank));
 assert(undoLastGeneration());assert(noteBankEqual(muted,liveBank));
}
'''
with tempfile.TemporaryDirectory() as directory:
    path=Path(directory);(path/'generate.cpp').write_text(code)
    flags=['c++','-std=c++17','-fsanitize=address,undefined','-I',str(root)]
    sdk=Path('/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1')
    if sdk.exists():flags+=['-isystem',str(sdk)]
    subprocess.run(flags+[str(path/'generate.cpp'),'-o',str(path/'generate')],check=True)
    subprocess.run([str(path/'generate')],check=True)
print('PASS: global/edit-page mutes, sole-unmuted voices, all-muted no-op and undo; generation preserves complete existing channels/metadata, uses their context, respects other pages and shares a cell with another voice')
