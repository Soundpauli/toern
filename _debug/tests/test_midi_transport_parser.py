"""Exercise the firmware MIDI declaration and pump with the real MIDI library."""
from pathlib import Path
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[2] / 'platformio'
sketch = (root / 'toern.ino').read_text()
source = (root / 'toern_midi.ino').read_text()
declaration = sketch[sketch.index('struct MidiSettings :'):sketch.index('static uint8_t midiTxExtra')]
start = source.index('  static const uint8_t MAX_MIDI_MESSAGES_PER_LOOP')
pump = source[start:source.index('\n  serviceMidiTransportStart();', start)]
library = root / '.pio/libdeps/teensy41/MIDI Library/src'
assert (library / 'MIDI.h').exists(), 'Install the firmware PlatformIO dependencies first'

arduino = r'''
#pragma once
#include <cstdint>
#include <cstddef>
#include <deque>
#define DMAMEM
#define IRQ_LPUART5 5
#define NVIC_SET_PRIORITY(irq, priority) ((void)0)
inline uint32_t now = 1000000;
inline uint32_t micros(){return now;}
inline void (*_VectorsRam[32])() = {};
inline void attachInterruptVector(int irq,void(*fn)()){_VectorsRam[irq+16]=fn;}
inline void coreHandler(){}
struct SerialMock {
 std::deque<int> rx;
 void begin(long){_VectorsRam[21]=coreHandler;}
 int available(){return rx.size();}
 int read(){int v=rx.front();rx.pop_front();return v;}
 size_t write(uint8_t){return 1;}
};
inline SerialMock Serial8;
'''
harness = r'''
#include <MIDI.h>
#include "src/toern_midi_serial.h"
#include <cassert>
#include <iostream>
#include <initializer_list>
DECLARATION
unsigned starts=0,continues=0,clocks=0,stops=0;
uint32_t startReceivedUs=0;
void handleStart(){++starts;startReceivedUs=toern_midi::parsedByteUs;}
void handleContinue(){++continues;}
void handleClock(){++clocks;}
void handleNoteOn(midi::Channel,midi::DataByte,midi::DataByte){}
void handleNoteOff(int,int,int){}
void handleStop(){++stops;}
void logMidiRxNoteOff(int,int,int){}
void logMidiRxSimple(const char*){}
void logMidiRxPitchBend(int,int){}
void logMidiRxSongPosition(int){}
void applyExternalFastFilter(int){}
void handleSongPosition(int){}
void handleTimeCodeQuarterFrame(int){}
void serviceMidiTransportStart(){}
void pump(){PUMP}
void receive(std::initializer_list<uint8_t> bytes){
 for(uint8_t byte:bytes){Serial8.rx.push_back(byte);_VectorsRam[21]();}
}
int main(){
 MIDI.begin(MIDI_CHANNEL_OMNI);MIDI.turnThruOff();
 MIDI.setHandleStart(handleStart);MIDI.setHandleContinue(handleContinue);
 MIDI.setHandleClock(handleClock);MIDI.setHandleNoteOn(handleNoteOn);
 // Clock-only transport at 130 BPM is immediate even before acquisition.
 static unsigned edges = 0;
 toern_midi::onRealtimeRx=[](uint8_t b,uint32_t us){if(b==0xf8){++edges;assert(us==now);}};
 receive({0xfa,0xf8});assert(edges==1&&clocks==0);pump();assert(starts==1&&clocks==1);
 now+=19231;receive({0xf8});pump();assert(clocks==2);
 // Song position commonly precedes external Play. All bytes already arrived:
 // a partial parse must not make the foreground pump return with Start queued.
 now+=19231;const uint32_t arrived=now;
 receive({0xf2,0,0,0xfa,0xf8});now+=1000;pump();
 assert(starts==2&&clocks==3&&midiInputSerial.available()==0);
 assert(startReceivedUs==arrived);
 // A bounded ordinary-message budget still works under a queued CC burst.
 for(unsigned i=0;i<60;++i)receive({0xb0,1,uint8_t(i)});
 receive({0xfa,0xf8});
 unsigned calls=0;
 while(starts<3&&calls<200){++calls;pump();}
 assert(calls==4&&clocks==4&&midiInputSerial.available()==0);
 // Realtime Start/Continue/Stop can interrupt a partly received channel message.
 receive({0x90});pump();assert(starts==3);
 receive({0xfa,60,100,0xf8,0xfc});pump();
 assert(starts==4&&clocks==5&&stops==1);
 receive({0xf2,16,0,0xfb,0xf8});pump();
 assert(continues==1&&clocks==6&&toern_midi::continuesReceived==1);
 // An overflow after an incomplete Note On must not splice stale data into
 // the next message or swallow Stop. Restart only the parser, not Serial8.
 receive({0x90,60});pump();
 for(unsigned i=0;i<4100;++i)receive({1});
 receive({0xfc});bool stop=false;
 assert(toern_midi::recoverRx(stop)&&stop);
 MIDI.begin(MIDI_CHANNEL_OMNI);MIDI.turnThruOff();
 receive({0xfa,0xf8});pump();assert(starts==5&&clocks==7);
 // Check the actual parser settings, not just the serial-port settings.
 assert(!decltype(MIDI)::Settings::Use1ByteParsing);
 assert(decltype(MIDI)::Settings::SysExMaxSize==16);
 std::cout<<"PASS: real MIDI parser, 130 BPM clock, position+Start, CC budget, interleaved transport and receive timestamps\n";
}
'''.replace('DECLARATION', declaration).replace('PUMP', pump)
with tempfile.TemporaryDirectory(prefix='toern-midi-parser-') as tmp:
    tmp = Path(tmp)
    (tmp / 'Arduino.h').write_text(arduino)
    (tmp / 'parser.cpp').write_text(harness)
    flags = ['-isystem', '/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1'] if sys.platform == 'darwin' else []
    subprocess.run(['c++', '-std=c++17', *flags, '-I', str(root), '-I', str(library), '-I', str(tmp), str(tmp / 'parser.cpp'), '-o', str(tmp / 'parser')], check=True)
    subprocess.run([str(tmp / 'parser')], check=True)
