"""Run the Looper firmware's audio/transport state machine with deterministic PCM."""
import pathlib
import subprocess
import sys
import tempfile

root=pathlib.Path(__file__).resolve().parents[2]/'platformio'
source=r'''
#include "apps/looper/engine.h"
#include <cassert>
float ToernWsola::weights[ToernWsola::Hop];
using namespace looper;
static int16_t pcm[Pages][Page];
int main(){
 Engine e(pcm);
 assert(e.countIn && e.tracks[0].stretch);
 e.countIn=false;
 for(auto &track:e.tracks)track.stretch=false;
 int16_t input[128],output[128];
 std::fill_n(input,128,1000);
 // Pre-arm with stopped transport; no wall-clock recording. At 120 BPM each
 // sixteenth contains 5512.5 frames. Vary block boundaries to model the ADC.
 assert(e.arm(0,32,120));e.capture(input,128);assert(!e.recording);
 auto feed=[&](int n){while(n){int k=std::min(n,128);e.capture(input,k);n-=k;}};
 for(int tick=0;tick<32;tick++){
   e.step(1+tick%16,120);assert(e.recording);feed(5512+(tick&1));
 }
 e.step(1,120);
 auto &t=e.tracks[0];int first=t.current;
 assert(!e.recording && e.clips[first].frames==176400 && t.sounding);
 assert(e.sample(first,10)==1000);
 // One quantized replacement. The old audio is available for playback and undo.
 assert(e.arm(0,32,120));
 for(int i=1;i<=16;i++)e.step(1+i%16,120);
 assert(e.recording);
 for(int i=0;i<32;i++){feed(5512+(i&1));e.step(1+(i+1)%16,120);}
 int dub=t.current;assert(dub!=first && t.previous==first && e.sample(dub,200)==1000);
 e.render(0,output,128);assert(output[40]==1000);
 e.undo(0);assert(t.current==dub);
 for(int i=1;i<=32;i++)e.step(1+i%16,120);
 assert(t.current==first && e.sample(t.current,200)==1000);
 e.stop();e.undo(0);assert(t.current==dub && !t.sounding);
 // Undo during capture cancels only the open pass. Clock loss/Stop discards it.
 assert(e.arm(1,16,120));e.step(1,120);feed(128);e.undo(1);
 assert(e.owner<0 && e.tracks[1].current<0 && t.current==dub);
 assert(e.arm(1,16,120));e.stop();assert(e.owner<0);
 // First take undo gives an empty track; redo restores the exact samples.
 assert(e.arm(1,16,120));e.step(1,120);
 for(int i=0;i<16;i++){feed(5512+(i&1));e.step(1+(i+1)%16,120);}
 e.stop();int recorded=e.tracks[1].current;e.undo(1);assert(e.tracks[1].current<0);
 e.undo(1);assert(e.tracks[1].current==recorded);
 // Capacity, lost input and stopped transport must never publish partial PCM.
 assert(!e.arm(2,128,24));
 assert(e.arm(2,16,120));e.step(1,120);e.capture(nullptr,128);
 assert(e.noInput && e.tracks[2].current<0 && e.owner<0);
 e.capture(nullptr,128);assert(e.noInput);
 e.capture(input,128);assert(!e.noInput);
 // Replacement keeps undo audio and records only the new input.
 e.stop();e.tracks[0].muted=false;
 assert(e.arm(0,16,120));e.step(1,120);
 for(int i=0;i<16;++i){feed(5512+(i&1));e.step(1+(i+1)%16,120);}
 assert(e.sample(e.tracks[0].current,200)==1000);
 assert(e.tracks[0].previous==dub);
 // Count-in waits four whole beats even before transport start. Open ends on
 // the next chosen beat after the second tap, including mid-bar launches.
 e.stop();e.quantum=4;e.countIn=1;
 assert(e.arm(2,0,120));
 for(int i=0;i<16;++i){e.step(1+i%16,120);assert(!e.recording);}
 e.step(1,120);assert(e.recording);
 for(int i=0;i<5;++i){feed(5512);e.step(2+i,120);}
 assert(e.arm(2,0,120));assert(e.recording);
 for(int i=0;i<3;++i){feed(5512);e.step(7+i,120);}
 assert(!e.recording && e.clips[e.tracks[2].current].steps==8);
 // Free capture works with stopped transport, closes immediately and loops.
 e.stop();assert(e.arm(3,0,120,true));assert(e.recording);
 feed(22050);assert(e.arm(3,0,120));auto& free=e.tracks[3];
 assert(free.sounding && e.clips[free.current].frames==22050);
 free.position=22049;e.render(3,output,128);assert(free.sounding && output[80]==1000);
 // An eight-bar recording at a common live tempo spans 128 clock steps.
 static int16_t longPcm[Pages][Page];
 Engine longLoop(longPcm);longLoop.countIn=false;
 assert(longLoop.arm(0,128,120));longLoop.step(1,120);
 for(int i=0;i<128;i++){
   for(int n=5512+(i&1);n>0;n-=128)longLoop.capture(input,std::min(n,128));
   longLoop.step(1+(i+1)%16,120);
 }
 assert(!longLoop.recording && longLoop.tracks[0].current>=0);
 auto &eight=longLoop.clips[longLoop.tracks[0].current];
 assert(eight.steps==128 && eight.frames==705600);
 // The first step is dot 1. Beats 1–4 in a one-bar take land on 1,5,9,13.
 for(unsigned steps : {16u,32u,64u,128u}){
   for(unsigned origin : {0u,37u,UINT32_MAX-7}){
     for(unsigned n=0;n<steps;++n)
       assert(Engine::playheadDot(origin+n,origin,steps)==1+n/(steps/16));
     assert(Engine::playheadDot(origin+steps,origin,steps)==1);
   }
 }
 // A transport pickup or page jump must quantize to the played grid column.
 Engine pickup(longPcm);pickup.countIn=false;pickup.tracks[0].stretch=false;
 pickup.step(0,120);assert(!pickup.running);
 pickup.step(10,120);assert(pickup.arm(0,16,120));
 pickup.step(13,120);assert(!pickup.recording);
 pickup.step(17,120);assert(pickup.recording && pickup.stepInBar==1);
 for(unsigned n=0;n<16;n++){
   assert(Engine::playheadDot(pickup.tick,pickup.beginAt,16)==n+1);
   pickup.capture(input,128);pickup.step(18+n,120);
 }
 assert(!pickup.recording && pickup.stepInBar==1);
 assert(Engine::playheadDot(pickup.tick,pickup.tracks[0].origin,16)==1);
 pickup.quantum=4;assert(pickup.arm(1,16,120));
 pickup.step(3,120);assert(!pickup.recording);
 pickup.step(5,120);assert(pickup.recording && pickup.stepInBar==5);
 // The red beat count uses the same launch target as capture, including count-in.
 for(unsigned quantum:{4u,16u})for(unsigned count:{0u,1u}){
   Engine clock(longPcm);clock.quantum=quantum;clock.countIn=count;
   assert(clock.arm(0,16,120));assert(clock.beatsUntilRecording()==(count?4:1));
   for(unsigned step=0;step<16*count;++step){
     clock.step(step+1,120);
     assert(!clock.recording && clock.beatsUntilRecording()==(16*count-step+3)/4);
   }
   clock.step(1,120);assert(clock.recording);clock.stop();
   clock.step(6,120);assert(clock.arm(0,16,120));
   unsigned remaining=(quantum-5%quantum)+count*16;
   for(unsigned step=0;step<remaining;++step){
     assert(!clock.recording && clock.beatsUntilRecording()==(remaining-step+3)/4);
     clock.step(7+step,120);
   }
   assert(clock.recording);
 }
 // Rotation wraps in both directions while readout and clock position continue.
 auto &rot=pickup.tracks[0];auto &clip=pickup.clips[rot.current];
 for(unsigned n=0;n<clip.frames;n++)pickup.sample(rot.current,n)=int(n);
 rot.position=96;rot.sounding=true;
 assert(pickup.shiftTake(0,-1) && clip.startStep==15 && clip.shiftOffset==-1 && rot.position==96);
 pickup.render(0,output,128);
 assert(output[0]==2016 && output[32]==0 && rot.position==224);
 int16_t exported[128];
 pickup.copyTake(rot.current,96,exported,128);
 assert(exported[0]==2016 && exported[31]==2047 && exported[32]==0 && exported[127]==95);
 assert(pickup.shiftTake(0,1) && clip.startStep==0 && clip.shiftOffset==0);
 assert(pickup.shiftTake(0,32) && clip.shiftOffset==15 && clip.startStep==15);
 assert(!pickup.shiftTake(0,1));
 assert(pickup.shiftTake(0,-32) && clip.shiftOffset==-15 && clip.startStep==1);
 assert(!pickup.shiftTake(0,-1) && !pickup.shiftTake(2,1));
 assert(pickup.shiftTake(0,15) && clip.shiftOffset==0 && clip.startStep==0);
 int keep=free.current;
 e.clearVoice(3);assert(free.current<0 && !free.sounding && free.previous==keep);
 e.undo(3);assert(free.current==keep);
 assert(e.arm(3,16,120));e.clearVoice(3);
 assert(e.owner<0 && free.current<0 && e.tracks[0].current>=0);
 e.undo(3);
 // WSOLA runs at audible output level and follows the musical duration rate.
 ToernWsola::init();free.stretch=true;free.rate=1.189207f;free.durationRate=.9f;
 e.restart(free);e.render(3,output,128);
 assert(output[100]>900 && std::abs(free.position-115.2f)<.1f);
 // Compare a live volume edit with uninterrupted playback of the same changing waveform.
 for(unsigned n=0;n<e.clips[free.current].frames;n++)e.sample(free.current,n)=(n*31)%12000-6000;
 for(bool stretch : {false,true}){
   free.stretch=stretch;free.setMix(100,3);e.restart(free);
   for(int block=0;block<10;block++)e.render(3,output,128);
   e.tracks[0]=free;
   int16_t reference[128];
   for(int level : {96,52,0,84,100}){
     free.setMix(level,3);
     e.render(0,reference,128);e.render(3,output,128);
     assert(free.position==e.tracks[0].position);
     for(int n=0;n<128;n++)assert(std::abs(output[n]-reference[n]*level/100.f)<2.f);
   }
 }
}
'''
with tempfile.TemporaryDirectory() as d:
    p=pathlib.Path(d)
    (p/'test.cpp').write_text(source)
    flags=['-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1'] if sys.platform=='darwin' else []
    subprocess.run(['c++','-std=c++17',*flags,'-I',root,p/'test.cpp','-o',p/'test'],check=True)
    subprocess.run([p/'test'],check=True)
    storage_source = pathlib.Path(__file__).with_name('test_looper_storage.cpp')
    subprocess.run(['c++','-std=c++17',*flags,'-I',root,storage_source,'-o',p/'storage'],check=True)
    (p/'card').mkdir()
    subprocess.run([p/'storage'],cwd=p/'card',check=True)
print('Passed quantized capture, fresh-take replacement, undo/redo and SD save/recovery checks.')
