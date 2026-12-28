"""Run real reload/trigger functions: fade first, stop before PCM writes."""
from pathlib import Path
import subprocess
import tempfile

root=(Path(__file__).resolve().parents[2] / 'platformio')
sample=(root/'toern_sample.ino').read_text()
main=(root/'toern.ino').read_text()
def function(text,signature):
    start=text.index(signature);end=text.index('{',start)+1;depth=1
    while depth:
        depth+=(text[end]=='{')-(text[end]=='}');end+=1
    return text[start:end]
harness=r'''
#include <cassert>
#include <cstdint>
#include <set>
constexpr unsigned maxFiles=9;
unsigned now=0;int guardDepth=0;bool irq=true;
constexpr int IRQ_SOFTWARE=0;
#define NVIC_IS_ENABLED(irqNumber) irq
namespace toern_audio {struct StateGuard {StateGuard(){++guardDepth;}~StateGuard(){--guardDepth;}};}
struct elapsedMicros {unsigned start=now;operator unsigned()const{return now-start;}};
volatile bool channelSampleReloadBusy[maxFiles]={};
uint16_t g_pendingSp0CopyMask=0;
void invalidateVoiceSave(unsigned){}
unsigned kitSaveCancellations=0;
void cancelKitSaveForSampleChange(unsigned ch){assert(guardDepth==0&&ch<maxFiles);++kitSaveCancellations;}
struct Voice {
 bool playing=true;float amp=1,target=1;unsigned fadeStart=0;int stops=0;
 bool isPlaying(){return playing;}
 bool hasRecentOutput(){return recent;}
 bool recent=true;
 void setAmplitude(float v){target=v;fadeStart=now;if(!playing)amp=v;}
 bool releasePending=false;
 void prepareRelease(){assert(guardDepth>0);if(playing) releasePending=true;}
 void stop(){assert(guardDepth>0);if(playing)assert(releasePending);playing=false;++stops;}
} voice[9];
Voice *voices[9]={};
struct Env {
 float forcedRelease=-1;
 void noteOff(){assert(guardDepth>0);}
 void releaseNoteOn(float ms){assert(guardDepth>0);forcedRelease=ms;}
} env[15];
Env *envelopes[15]={};
constexpr int SAMPLE_POLY=3;
Voice *samplePolyVoices[9][3]={};Env *samplePolyEnvelopes[9][3]={};
unsigned samplePolyNoteOnMs[9][3]={},samplePolyClaimMs[9][3]={};
int16_t *samplePolyData[9]={};unsigned samplePolyFrames[9]={},samplePolyChannels[9]={};
struct Sampler {
 int ons=0,offs=0;std::set<int> keys;
 void noteEvent(uint8_t pitch,uint8_t velocity,bool on,bool){
  assert(guardDepth>0);if(on&&velocity){++ons;keys.insert(pitch);}else{++offs;keys.erase(pitch);}
 }
 void removeAllSamples(){assert(guardDepth>0);keys.clear();}
} _samplers[9];
struct Fade {
 unsigned start=0;int outs=0;
 void fadeOut(unsigned ms){assert(ms==3);start=now;++outs;}
} sdPreviewFade;
struct AudioPlaySdWavPreview {
 bool playing=true;int stops=0;
 bool isPlaying(){return playing;}
 void stop(){assert(now==sdPreviewFade.start);playing=false;++stops;}
} playSdWav1;
struct AudioEffectEnvelope {void noteOff(){}} envelope0;
float playAmpForVoice(int){return .5f;}
void yield();
void delayMicroseconds(unsigned us){
 assert(guardDepth==0);now+=us;
 for(auto &v:voice)if(v.target==0&&now-v.fadeStart>=6000)v.amp=0;
}
'''
harness+='\n'.join([
    function(sample,'bool isChannelSampleReloadBusy('),
    function(main,'void samplePolyStopAll(int ch) {'),
    function(main,'void samplePolyNoteOffAll(int ch) {'),
    function(main,'bool samplePolyAnyPlaying(int ch) {'),
    function(main,'static void applyPlayAmplitude(int ch, float amp) {'),
    function(main,'void samplerNoteEvent('),
    function(main,'void samplerRemoveSamples('),
    function(sample,'void beginChannelSampleReload('),
    function(sample,'void endChannelSampleReload('),
    function(sample,'void stopSdPreviewIfPlaying()'),
])
harness+=r'''
void yield(){
 assert(guardDepth==0);
 for(unsigned ch=0;ch<9;++ch)if(channelSampleReloadBusy[ch])
   samplerNoteEvent(ch,60,127,true,true); // Sequencer trigger during fade.
}
int main(){
 for(unsigned ch=0;ch<9;++ch){
  voices[ch]=&voice[ch];envelopes[ch]=&env[ch];
  samplePolyVoices[ch][0]=voices[ch];samplePolyEnvelopes[ch][0]=envelopes[ch];
  samplePolyFrames[ch]=128;samplePolyChannels[ch]=2;
  _samplers[ch].keys={0,35,60,97,127};
  const unsigned start=now;
  g_pendingSp0CopyMask = 0x1fe;
  beginChannelSampleReload(ch);
  assert(g_pendingSp0CopyMask == (0x1fe & ~(1u << ch)));
  assert(kitSaveCancellations==ch*2+1);
  assert(now==start&&voice[ch].releasePending&&channelSampleReloadBusy[ch]);
  assert(voice[ch].stops==1&&!voice[ch].playing);
  assert(_samplers[ch].keys.empty()&&!samplePolyFrames[ch]&&samplePolyChannels[ch]==1&&_samplers[ch].ons==0);
  samplerNoteEvent(ch,60,127,true,true);assert(_samplers[ch].ons==0);
  samplerNoteEvent(ch,60,0,false,false);assert(_samplers[ch].offs==(ch==0));
  endChannelSampleReload(ch);
  assert(!channelSampleReloadBusy[ch]&&voice[ch].amp==.5f);
  samplerNoteEvent(ch,60,127,true,true);assert(_samplers[ch].ons==(ch==0));
  if(ch==0)assert(env[ch].forcedRelease==0); // Finished reader: fresh attack.
  voice[ch].playing=true;
  samplerNoteEvent(ch,60,127,true,true);
  if(ch==0)assert(env[ch].forcedRelease==5); // Still playing: preserve de-click.
  voice[ch].recent=false;samplerNoteEvent(ch,60,127,true,true);
  if(ch==0)assert(env[ch].forcedRelease==0); // Silent WAV tail: fresh attack.
  voice[ch].recent=true;
  voice[ch].playing=false;
  const unsigned idleStart=now;beginChannelSampleReload(ch);assert(now==idleStart);
  endChannelSampleReload(ch);
 }
 // A caller which already masked audio must never wait for that IRQ.
 irq=false;voice[1].playing=true;const unsigned start=now;
 beginChannelSampleReload(1);assert(now==start);endChannelSampleReload(1);
 beginChannelSampleReload(99);endChannelSampleReload(99);
 irq=true;unsigned previewStart=now;stopSdPreviewIfPlaying();
 assert(now==previewStart&&sdPreviewFade.outs==1&&playSdWav1.stops==1);
 previewStart=now;stopSdPreviewIfPlaying();assert(now==previewStart);
}
'''
# Both RAM-preview fill paths and sampler registration must stop the old reader.
preview=function(sample,'FLASHMEM void previewSample(bool setMaxSampleLength, bool playAudio) {')
load=function(sample,'bool loadPreviewToChannel(')
reader=function(sample,'FLASHMEM static bool preparePreviewWindow(')
assert 'preparePreviewWindow(' in preview and 'preparePreviewWindow(' in load
assert 'startWholeFilePreview(' in preview and 'playSdWav1.playPcm(' in preview
assert 'samplerAddSample(' not in preview
assert reader.index('beginChannelSampleReload(0)') < reader.index('previewFile.read(&sampled[0]') < reader.index('endChannelSampleReload(0)')
assert 'min(chunk, bytes - plen)' in reader
assert 'sdPreviewFade.fadeIn(2);' in function(sample,'static void startSdPreviewNow(')
assert 'g_previewPeakCapture = g_previewPeakCaptureArm;' in function(sample,'static void startSdPreviewNow(')
assert 'playPcmLive(' in function(sample,'static void startWholeFilePreview(')
assert 'kWholePreviewPrimeBytes' in function(sample,'static void startWholeFilePreview(')
assert 'publishWholePreviewCache(' in function(sample,'static void serviceWholeFilePreview(')
assert 'restoreWholePeaks(' in preview
assert 'rememberWholePeaks(' in function(sample,'static void serviceWholeFilePreview(')
assert 'stopSdPreviewForSdAccess();' in function((root/'toern_browser.ino').read_text(),'FLASHMEM void sampleBrowserRefreshList(')
player=(root/'src'/'play_sd_wav_preview.cpp').read_text()
open_body=player[player.index('bool AudioPlaySdWavPreview::play(const char *filename, bool native16Only)'):player.index('void AudioPlaySdWavPreview::stop(void)')]
assert open_body.index('SD.open(filename)') < open_body.index('NVIC_DISABLE_IRQ')
assert 'wavfile = static_cast<File&&>(opened);' in open_body
assert 'patchCord216(playSdWav1, 0, sdPreviewFade, 0)' in (root/'audioinit.h').read_text()
with tempfile.TemporaryDirectory() as directory:
    cpp=Path(directory)/'reload.cpp';binary=Path(directory)/'reload'
    cpp.write_text(harness)
    flags=['c++','-std=c++17','-fsanitize=address,undefined']
    sdk=Path('/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1')
    if sdk.exists():flags+=['-isystem',str(sdk)]
    subprocess.run(flags+[str(cpp),'-o',str(binary)],check=True)
    subprocess.run([str(binary)],check=True)
print('PASS: reload preserves a release tail without waiting, blocks retriggers, clears every MIDI key and protects RAM preview writes')
