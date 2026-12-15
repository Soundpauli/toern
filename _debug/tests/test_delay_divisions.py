"""Check real tempo divisions, triplets, saved slider bounds and buffer limits."""
from pathlib import Path
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[2]
code = r'''
#include "src/toern_delay_division.h"
#include <cassert>
#include <cmath>
#include <cstring>
using namespace toern_delay;
int main(){
  assert(select(0,120,1300)==0&&select(-1,120,1300)==0);
  assert(!strcmp(divisions[select(32,120,1300)].label,"1/4"));
  assert(fabs(milliseconds(select(32,120,1300),120)-500)<.001f);
  assert(!strcmp(divisions[select(26,120,1300)].label,"1/8"));
  assert(!strcmp(divisions[select(16,120,1300)].label,"1/24"));
  assert(fabs(milliseconds(select(16,120,1300),120)-1000.0f/12)<.001f);
  for(float bpm:{30.f,60.f,100.f,120.f,300.f}){
    float previous=0;
    for(int slider=1;slider<=32;++slider){
      unsigned index=select(slider,bpm,1300);
      float ms=milliseconds(index,bpm);
      assert(ms>=previous&&ms<=1300);previous=ms;
      assert(fabs(milliseconds(index,bpm*2)*2-ms)<.002f);
    }
  }
  assert(!strcmp(divisions[select(32,30,1300)].label,"1/8"));
  assert(select(255,120,1300)==select(32,120,1300));
  assert(milliseconds(16,0)==milliseconds(16,100));
}
'''
code = '#include <initializer_list>\n' + code
with tempfile.TemporaryDirectory() as tmp:
    tmp = Path(tmp)
    (tmp / 'test.cpp').write_text(code)
    flags = ['-isystem', '/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1'] if sys.platform == 'darwin' else []
    subprocess.run(['c++', '-std=c++17', '-fsanitize=address,undefined', *flags,
                    '-I', str(root / 'platformio'), str(tmp / 'test.cpp'), '-o', str(tmp / 'test')], check=True)
    subprocess.run([str(tmp / 'test')], check=True)
print('PASS: delay OFF, quarter/eighth/triplet labels and times, BPM scaling, slider bounds and capacity fallback.')
