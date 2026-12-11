"""Exercise production app storage, bounds, profile retention and EEPROM cuts."""
from pathlib import Path
import subprocess,sys,tempfile
root=Path(__file__).resolve().parents[2]
code=r'''
#include "src/toern_app_preferences.h"
#include <cassert>
#include <cstring>
using namespace toern_app_preferences;
struct Cut{};
struct EEPROM {
  uint8_t bytes[2048];int cut=-1,writes=0;
  EEPROM(){memset(bytes,255,sizeof(bytes));}
  uint8_t read(unsigned p){assert(p<sizeof(bytes));return bytes[p];}
  void update(unsigned p,uint8_t v){assert(p<sizeof(bytes));if(writes++==cut)throw Cut{};bytes[p]=v;}
};
int main(){
  Store value;const uint8_t on[]={1},pong[]={1,123,0};
  assert(value.valid()&&!value.get("4DEM",1,1));
  assert(value.put("4DEM",1,on,1)&&value.put("PONG",1,pong,3));
  assert(!value.put("PONG",1,pong,3)&&value.get("PONG",1,3)[1]==123);
  assert(!value.get("PONG",2,3)&&!value.get("PONG",1,2));
  assert(!value.put("BAD ID",1,on,1)&&!value.put("BAD ",1,on,1));
  uint8_t large[512]={};assert(!value.put("TEST",1,large,513));
  assert(value.put("PONG",2,large,512)&&value.get("4DEM",1,1)[0]==1);
  assert(value.put("PONG",1,pong,3)&&value.valid());
  Store packed;for(unsigned i=0;i<16;++i){char id[5]={'A',char('A'+i),0,0,0};assert(packed.put(id,1,on,1));}
  assert(!packed.put("FULL",1,on,1)&&packed.valid());
  Store bad=value;bad.bytes[5]=255;bad.bytes[6]=255;assert(!bad.valid());
  bad=value;bad.bytes[0]=1;assert(!bad.valid());
  EEPROM memory;Store restored;assert(!read(memory,restored));
  assert(write(memory,value)&&read(memory,restored)&&!memcmp(value.bytes,restored.bytes,capacity));
  auto initial=memory;Store next=value;uint8_t off[]={0};next.put("4DEM",1,off,1);
  // Every interrupted EEPROM update either leaves a verified old/new record,
  // or is rejected so the settings snapshot can recover it. No partial payload.
  for(int cut=0;cut<int(capacity+13);++cut){
    auto e=initial;e.cut=cut;e.writes=0;
    try{write(e,next);}catch(Cut&){}
    if(read(e,restored))assert(!memcmp(restored.bytes,value.bytes,capacity)||!memcmp(restored.bytes,next.bytes,capacity));
  }
  memory=initial;memory.bytes[eepromAddress+20]^=1;assert(!read(memory,restored));
  // Stable IDs preserve apps omitted from a different firmware profile.
  Store profile=value;assert(profile.put("NEW",1,on,1)&&profile.get("PONG",1,3)[1]==123);
}
'''
with tempfile.TemporaryDirectory() as folder:
    p=Path(folder);(p/'test.cpp').write_text(code)
    flags=['-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1'] if sys.platform=='darwin' else []
    subprocess.run(['c++','-std=c++17','-fsanitize=address,undefined',*flags,'-I',str(root/'platformio'),str(p/'test.cpp'),'-o',str(p/'test')],check=True)
    subprocess.run([str(p/'test')],check=True)
print('PASS: versioned app records, profile retention, size/count bounds, CRC and every interrupted EEPROM update.')
