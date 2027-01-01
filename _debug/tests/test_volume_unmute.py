"""Encoder 2 must unmute a gated voice even when the level cannot rise."""
from pathlib import Path
import subprocess, sys, tempfile

root = Path(__file__).resolve().parents[2] / 'platformio'
main = (root / 'toern.ino').read_text()

def function(signature):
    start = main.index(signature)
    end = main.index('{', start) + 1
    depth = 1
    while depth:
        depth += (main[end] == '{') - (main[end] == '}')
        end += 1
    return main[start:end]

code = r'''
#include <cassert>
#define FLASHMEM
constexpr int maxY=16;
bool childLockEnabled=false;
bool muted[16]={};
struct {unsigned mute[16]={};} SMP;
bool appPerformanceActive(){return false;}
bool getMuteStateForUI(int ch){return muted[ch];}
bool getMuteState(int ch){return muted[ch];}
void setMuteState(int ch,bool value){muted[ch]=value;}
static inline bool isVolumeVoiceChannel(int ch){return (ch>=1&&ch<=8)||ch==11||ch==13||ch==14;}
''' + function('FLASHMEM static void unmuteOnManualVolumeTurn(') + r'''
int main(){
  muted[1]=true; SMP.mute[1]=1;
  unmuteOnManualVolumeTurn(1,16,true);
  assert(!muted[1]&&SMP.mute[1]==0);
  muted[1]=true; SMP.mute[1]=1;
  unmuteOnManualVolumeTurn(1,16,false);
  assert(muted[1]&&SMP.mute[1]==1);
  muted[2]=true;
  unmuteOnManualVolumeTurn(2,9,true);
  assert(!muted[2]);
  muted[2]=true;
  unmuteOnManualVolumeTurn(2,0,true);
  assert(muted[2]);
  muted[11]=true;
  childLockEnabled=true;
  unmuteOnManualVolumeTurn(11,12,true);
  assert(muted[11]);
}
'''
with tempfile.TemporaryDirectory() as tmp:
    src = Path(tmp) / 'unmute.cpp'
    src.write_text(code)
    cmd = ['c++', '-std=c++17', '-fsanitize=address,undefined']
    if sys.platform == 'darwin':
        cmd += ['-isystem', '/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
    subprocess.run(cmd + [str(src), '-o', str(src.with_suffix(''))], check=True)
    subprocess.run([str(src.with_suffix(''))], check=True)
print('PASS: manual encoder volume turn unmutes above zero, including level 16.')

# DRAW y==1 parks the volume encoder on input gain. Returning to y==2 must
# reload voice 1, including when monitoring is off and that encoder was rewritten.
volume_path = main[main.index('// Special handling for draw mode at y==1:'):
                   main.index('// y==16 is tools row')]
off_branch, on_branch = volume_path.split('} else {', 1)
assert 'ctrlLastChannel = -1;' in off_branch, 'monitoring OFF must resync voice volume after y==1'
assert 'ctrlLastChannel = -1;' in on_branch, 'monitoring ON must resync voice volume after y==1'
print('PASS: leaving DRAW y==1 reloads the voice volume encoder.')
