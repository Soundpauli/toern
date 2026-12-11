"""Exercise the firmware's actual Launchpad cell renderer and empty-pad input."""
from pathlib import Path
import re, subprocess, sys, tempfile
root=Path(__file__).resolve().parents[2]/'platformio'
lp=(root/'apps/launchpad/toern_launchpad.cpp').read_text()
main=(root/'toern.ino').read_text()
constants='\n'.join(re.findall(r'static constexpr uint8_t LP_COL_\w+ = \d+;',lp))
a=lp.index('static constexpr uint8_t LP_KEYS_SLOT_COL');b=lp.index('\n};',a)+3
constants+= '\n'+lp[a:b]
a=lp.index('static bool lpKeysBlinkOn()');b=lp.index('\nstatic void lpPaint()',a)
paint=lp[a:b]
a=lp.index('static void lpLightSubpattern(');b=lp.index('\nstatic void lpLightVoice',a)
rgb_sender=lp[a:b]
a=lp.index('static bool lpHandleCopyModifier(');b=lp.index('\nstatic void lpHandleControl',a)
modifier=lp[a:b]
a=lp.index('static void lpHandlePad(');b=lp.index('  if (lpSessionOn)',a)
input_handler=lp[a:b]+'}\n'
a=main.index('static inline int encoderPageMax()');b=main.index('\nstatic inline void clampGridCursor',a)
page_limits=main[a:b]
a=lp.index('  auto drain = []');b=lp.index('  drain(lpMidiA);',a)
dispatcher=lp[a:b]
code=r'''
#include <cassert>
#include <cstdint>
#include <initializer_list>
#include <vector>
#include "toern_subpattern_visual.h"
unsigned long now=0;unsigned long millis(){return now;}
bool playing=true,hasCue=true,lpPaintDirty=true,lpKeysOn=true,lpCopyHeld=false,lpCopyUsed=false;
constexpr uint8_t LP_CC_RIGHT=94,LP_CC_STOP_SOLO_MUTE=19;int nudges=0,copies=0,muteToggles=0;
toern_subpattern_visual::CopyFlash lpCopyFeedback;
void appControllerToggleMuteAll(){muteToggles++;}
void lpNudgeKeys(int,int){nudges++;}
bool appControllerCopyKeysCell(uint8_t s,unsigned p){assert(s==1&&p==4);copies++;return true;}
unsigned edit=1,play=1,lpKeysPageBase=1,pages=8;
uint8_t current=0,cued=7;unsigned cuePage=8;
uint16_t masks[8]={1,0,0,4};uint32_t colors[100]={};
void *lpMidi=(void*)1;
uint8_t lpModelFor(void*){return 13;}
void lpSendSysEx(void*,const uint8_t *msg,unsigned len){
 assert(len==13&&msg[6]==3&&msg[7]==3&&msg[12]==0xf7);
 for(unsigned i=1;i<12;i++)assert(msg[i]<128);
 colors[msg[8]]=(uint32_t(msg[9])<<16)|(uint32_t(msg[10])<<8)|msg[11];
}
constexpr uint32_t LP_KEYS_BLINK_MS=250;
void lpKeysEnsurePageBase(){}
bool appControllerIsPlaying(){return playing;}
unsigned appControllerPlayheadPage(){return play;}
unsigned appControllerEditPage(){return edit;}
uint8_t appControllerCurrentSubpatternSlot(){return current;}
bool appControllerCuedKeysCell(uint8_t &s,unsigned &p){s=cued;p=cuePage;return hasCue;}
unsigned appControllerKeysPageCount(){return pages;}
uint16_t appControllerSubpatternPageMask(uint8_t s){return masks[s];}
uint8_t lpCellToNote(uint8_t row,uint8_t col){return row*10+col;}
void lpLight(uint8_t note,uint8_t color){colors[note]=color;}
unsigned selectedPage=0;uint8_t selectedSlot=255;
void appControllerSelectKeysCell(uint8_t s,unsigned p){selectedSlot=s;selectedPage=p;}
bool childLockEnabled=false,subpatternsEnabled=false,SMP_PATTERN_MODE=true;
int patternMode=1,lastPage=1;bool appPerformanceActive(){return false;}
int effectivePageCount(){return 16;}
CONSTANTS
RGB_SENDER
PAINT
MODIFIER
void lpHandleControl(uint8_t cc,uint8_t v){lpHandleCopyModifier(cc,v);}
INPUT
LIMITS
struct MIDIDeviceBase {
 enum {NoteOn=9,ControlChange=11};
 struct Message {uint8_t type,n,v;};std::vector<Message> events;unsigned next=0;
 explicit operator bool()const{return true;}
 bool read(){if(next>=events.size())return false;++next;return true;}
 uint8_t getCable(){return 1;}uint8_t getType(){return events[next-1].type;}
 uint8_t getData1(){return events[next-1].n;}uint8_t getData2(){return events[next-1].v;}
};
constexpr uint8_t LP_MIDI_CABLE=1;
bool lpNoteToCell(uint8_t n,uint8_t &r,uint8_t &c){r=n/10;c=n%10;return r>=1&&r<=8&&c>=1&&c<=8;}
int main(){
 for(unsigned i=0;i<8;i++)assert(toern_subpattern_visual::palette[i]==LP_KEYS_SLOT_COL[i]);
 for(unsigned slot=0;slot<8;slot++){
   auto bright=toern_subpattern_visual::cellRgb7(slot,true,false,false,250);
   auto dark=toern_subpattern_visual::cellRgb7(slot,false,false,false,250);
   for(int shift:{0,8,16})if((bright>>shift)&127)assert(((bright>>shift)&127)>=42*((dark>>shift)&127));
 }
 lpPaintKeys();
 assert(colors[81]==0x7f7f7f); // Active A1.
 assert(colors[18]==0x00007f); // Cued, empty H8.
 assert(colors[53]==0x7f0000); // D3 has notes.
 assert(colors[72]==0x010100); // Empty B2 keeps a dim yellow background.
 for(int row=1;row<=8;row++)for(int col=1;col<=8;col++)assert(colors[row*10+col]!=LP_COL_OFF);
 now=250;lpPaintKeys();
 assert(colors[81]==0x007f00); // Active flash returns to A's full background.
 assert(colors[18]==0x010200); // Cue returns to H's dim background.
 playing=false;hasCue=false;current=1;edit=2;
 now=500;lpPaintKeys();assert(colors[72]==0x7f7f7f);
 now=750;lpPaintKeys();assert(colors[72]==0x010100);
 for(int row=1;row<=8;row++)for(int col=1;col<=8;col++){
   lpHandlePad(row,col);assert(selectedSlot==8-row && selectedPage==unsigned(col));
 }
 assert(!lpHandleCopyModifier(94,127)); // > remains navigation, never copy.
 lpCopyFeedback.begin(0,1,1,4,0);
 lpLightSubpattern(11,0,true,true,false,0,1);assert(colors[11]==0x7f7f00);
 lpLightSubpattern(74,1,true,false,true,0,4);assert(colors[74]==0x7f7f00);
 lpLightSubpattern(75,0,true,false,false,0,5);assert(colors[75]!=0x7f7f00);
 lpLightSubpattern(11,0,true,true,false,250,1);assert(colors[11]!=0x7f7f00);
 lpLightSubpattern(74,1,true,false,false,250,4);assert(colors[74]==0x010100); // Yellow letters must blink too.
 assert(!lpCopyFeedback.active(1000));
 lpCopyFeedback.valid=false;
 selectedSlot=255;assert(lpHandleCopyModifier(19,127));assert(lpCopyHeld&&nudges==0);
 lpHandlePad(7,4);assert(copies==1&&selectedSlot==255&&lpCopyUsed);
 assert(lpHandleCopyModifier(19,0));assert(!lpCopyHeld&&nudges==0);
 lpHandleCopyModifier(19,127);lpHandleCopyModifier(19,0);assert(nudges==0&&muteToggles==1);
 lpKeysPageBase=9;pages=8;lpPaintKeys();
 for(int row=1;row<=8;row++)for(int col=1;col<=8;col++)assert(colors[row*10+col]==LP_COL_OFF);
 selectedSlot=255;lpHandlePad(1,1);assert(selectedSlot==255);
 assert(encoderPageMax()==1);
 subpatternsEnabled=true;assert(encoderPageMax()==16); // Empty pages must not snap back to lastPage.
 childLockEnabled=true;assert(encoderPageMax()==1);
 // The real USB dispatcher must deliver zero-valued CC releases too.
 DISPATCHER
 lpKeysPageBase=1;pages=8;lpKeysOn=true;lpCopyHeld=lpCopyUsed=false;
 MIDIDeviceBase midi;midi.events={{11,19,127},{9,74,127},{11,19,0}};lpMidi=&midi;
 int previousCopies=copies,previousNudges=nudges;drain(&midi);
 assert(copies==previousCopies+1&&!lpCopyHeld&&nudges==previousNudges);
}
'''.replace('CONSTANTS',constants).replace('RGB_SENDER',rgb_sender).replace('PAINT',paint).replace('MODIFIER',modifier).replace('INPUT',input_handler).replace('LIMITS',page_limits).replace('DISPATCHER',dispatcher)
with tempfile.TemporaryDirectory(prefix='toern-lp-subpatterns-') as tmp:
    cpp=Path(tmp)/'test.cpp';exe=Path(tmp)/'test';cpp.write_text(code)
    cmd=['c++','-std=c++17','-fsanitize=address,undefined','-I',str(root/'src')]
    if sys.platform=='darwin':cmd+=['-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
    subprocess.run(cmd+[str(cpp),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
print('PASS: all empty cells selectable/dimmed, white/blue blink returns to letter color, empty pages remain reachable.')
