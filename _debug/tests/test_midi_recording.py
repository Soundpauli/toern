"""Exercise live grid writes and held synth continuation in the actual firmware."""
from pathlib import Path
import re
import subprocess
import tempfile
import sys

root = (Path(__file__).resolve().parents[2] / 'platformio')
def function(file, name):
    source = (root / file).read_text()
    # Preserve offsets while ignoring comments/strings when balancing braces.
    clean = re.sub(r'//[^\n]*|/\*[\s\S]*?\*/|"(?:\\.|[^"\\])*"',
                   lambda m: ''.join('\n' if c == '\n' else ' ' for c in m[0]), source)
    match = re.search(r'(?m)^(?:static )?(?:void|bool|int|uint8_t) '+name+r'\([^;{}]*\)\s*\{', clean)
    assert match, name
    end = clean.index('{', match.start()) + 1
    depth = 1
    while depth:
        depth += (clean[end] == '{') - (clean[end] == '}')
        end += 1
    return source[match.start():end]

harness = '#include "toern_midi_pitch.h"\n' + r'''
using uint8_t=unsigned char; using uint16_t=unsigned short; using int16_t=short;
namespace toern_audio {struct StateGuard{};}
#define assert(x) do {if(!(x))__builtin_trap();} while(false)
const int maxY=16,maxlen=257,defaultVelocity=100;
const uint8_t NOTE_MIDI_PITCH_NONE=255,NOTE_CONDITION_GLIDE=22;
struct Note {uint8_t channel=0,velocity=100,probability=100,condition=1,midiPitch=255;};
#include "toern_note_store.h"
uint8_t noteDisplayFocus=0;
int fullNotices=0;void noteFullNotice(){++fullNotices;}
NoteBank noteStorage;
NoteGridView note=&noteStorage;
NoteGridView appEditableGrid(){return note;}
float octave[2]={4,0};int transpose=0;
struct {int currentChannel=13; bool singleMode=true;} GLOB;
bool MIDI_NOTE_RECEIVE=true,MIDI_NOTE_CLAMP=true,MIDI_VOICE_SELECT=false,MIDI_WRITE_OVERWRITE=false,isNowPlaying=true;
int voiceSelect=0,auditions=0,releases=0; unsigned int beat=3;
bool activeNotes[128]={},midiHeldNote[17][128]={},persistentNoteOn[17]={},childDisabled=false;
uint8_t midiHeldVelocity[17][128]={};
int16_t pressedKeyCount[17]={};
bool synthMidiArpEnabled(int){return false;}
void midiArpOnHeldNote(int){}
volatile uint16_t liveRecordSkipBeat=0;
volatile uint8_t liveRecordSkipCount=0;
volatile uint8_t liveRecordSkipRow[8]={},liveRecordSkipChannel[8]={};
void noInterrupts(){} void interrupts(){}
bool isChildVoiceDisabled(int){return childDisabled;}
bool agenRecordEnabled=false;
unsigned appRecordStep(unsigned step){return agenRecordEnabled&&step?32+(step-1)%16+1:step;}
uint16_t quantizedMidiRecordBeat(){return beat;}
void extendLastPageForLiveNote(uint8_t, uint8_t, unsigned int){}
void logMidiRxNoteOn(uint8_t,uint8_t,uint8_t){}
void playIncomingMidiNote(int,uint8_t,uint8_t,uint8_t){auditions++;}
void handleNoteOff(uint8_t,uint8_t pitch,uint8_t){releases++;midiHeldNote[GLOB.currentChannel][pitch]=false;}
'''
for name in ['putLiveNote','notePlaceVoice','clearLiveRecordSkip','markLiveRecordSkip','consumeLiveRecordSkip','placeLiveGridNote']:
    harness += function('toern.ino', name)+'\n'
for name in ['mapMidiToLogicalChannel','midiPitchToGridRow','preserveIncomingMidiPitch','handleNoteOn','midiRecordCellMatches','onBeatTick']:
    harness += function('toern_midi.ino', name)+'\n'
harness += r'''
int main(){
  handleNoteOn(1,60,88);
  assert(note[3][14].channel==13 && note[3][14].velocity==88 && note[3][14].midiPitch==255 && auditions==1);
  assert(consumeLiveRecordSkip(3,14,13) && !consumeLiveRecordSkip(3,14,13));
  onBeatTick(4,3); assert(note[4][14].condition==NOTE_CONDITION_GLIDE && note[4][14].velocity==88);
  note[5][14].channel=2; onBeatTick(5,4);
  assert(noteBankHasVoice(noteStorage,5,14,2) && noteBankHasVoice(noteStorage,5,14,13));
  Note shared{}; assert(noteBankVoice(noteStorage,5,14,13,shared) && shared.condition==NOTE_CONDITION_GLIDE);
  noteDisplayFocus=2; assert(note[5][14].channel==2);
  MIDI_WRITE_OVERWRITE=true; onBeatTick(5,4);
  assert(noteBankHasVoice(noteStorage,5,14,2) && noteBankVoice(noteStorage,5,14,13,shared) && shared.condition==NOTE_CONDITION_GLIDE);
  noteDisplayFocus=13; assert(note[5][14].channel==13 && note[5][14].condition==NOTE_CONDITION_GLIDE);
  handleNoteOn(1,60,0); assert(releases==1 && auditions==1);
  onBeatTick(6,5); assert(note[6][14].channel==0);
  MIDI_NOTE_CLAMP=false; beat=7; handleNoteOn(1,72,99);
  assert(note[7][14].midiPitch==72 && note[7][14].velocity==99);
  clearLiveRecordSkip(); assert(liveRecordSkipBeat==0 && liveRecordSkipCount==0);
  childDisabled=true; beat=8; handleNoteOn(1,60,99); assert(note[8][14].channel==0 && auditions==2);
  childDisabled=false; GLOB.singleMode=false; handleNoteOn(1,60,99); assert(note[8][14].channel==0 && auditions==3);
  GLOB.singleMode=true;agenRecordEnabled=true;beat=19;MIDI_NOTE_CLAMP=false;
  handleNoteOn(1,72,91);assert(note[35][14].channel==13&&note[35][14].midiPitch==72);
  assert(note[19][14].channel==0&&consumeLiveRecordSkip(19,14,13));
  onBeatTick(20,19);assert(note[36][14].condition==NOTE_CONDITION_GLIDE&&note[20][14].channel==0);
  handleNoteOn(1,72,0);agenRecordEnabled=false;
  isNowPlaying=false; handleNoteOn(1,60,99); assert(note[8][14].channel==0 && auditions==5);
  noteBankClear(noteStorage);
  for(unsigned i=0;i<512;++i)assert(notePlaceVoice(1+i/16,1+i%16,1));
  assert(notePlaceVoice(1,1,1) && fullNotices==0);
  assert(!notePlaceVoice(33,1,2) && fullNotices==1);
  isNowPlaying=true;beat=33;handleNoteOn(1,72,91);
  assert(isNowPlaying && fullNotices==2 && auditions==6 && noteStorage.count==512);
}
'''
with tempfile.TemporaryDirectory(prefix='toern-midi-recording-') as directory:
    cpp=Path(directory)/'recording.cpp'; binary=Path(directory)/'recording'
    cpp.write_text(harness)
    flags=['-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1'] if sys.platform=='darwin' else []
    subprocess.run(['c++','-std=c++17',*flags,'-I',str(root/'src'),str(cpp),'-o',str(binary)],check=True)
    subprocess.run([str(binary)],check=True)
print('PASS: live MIDI recording, preserved pitch, OVWR, held synth continuation and duplicate-hit skip marks.')
