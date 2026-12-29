"""Feed editor-generated rows through the firmware parser, SD transaction and MIDI decoder."""
from pathlib import Path
import tempfile, subprocess, sys
root = Path(__file__).resolve().parents[2]
app = (root/'platformio/apps/midimap/app.cpp').read_text()
editor = (root/'tools/map/map.js').as_uri()
text = subprocess.check_output(['node','--input-type=module','-e',f'''
import {{example,csv,parse,midi,crc32}} from "{editor}"
import assert from 'node:assert/strict'
const data=csv(example())
assert.deepEqual(parse(data),example())
assert.throws(()=>csv([...example(),example()[0]]))
assert.deepEqual(midi([0x92,64,127]),{{source:['note',3,64],value:127}})
assert.equal(midi([0x82,64,64]).value,0)
assert.equal(midi([0xef,127,127]).value,16383)
assert.equal(midi([0xf8]),undefined)
console.log(crc32(data))
process.stdout.write(data)
'''],text=True)
crc, csv = text.split('\n',1)
code=r'''
#include "apps/midimap/mapping.h"
#include <cassert>
#include <string>
#include <map>
#include <algorithm>
using std::string; using std::map; using std::min;
#define FLASHMEM
#define DMAMEM
enum {FILE_READ,FILE_WRITE};
map<string,string> files;
bool failRename, busy;
struct File {
 string *data;
 unsigned pos=0;
 operator bool(){return data;}
 size_t size(){return data->size();}
 size_t read(void *out,size_t len){
    len=min(len,size()-pos); memcpy(out,data->data()+pos,len); pos+=len; return len;
 }
 size_t write(char *in,size_t len){data->append(in,len);return len;}
 void close(){}
};
struct {
 File open(const char *p,int mode){return {mode || files.count(p)?&files[p]:nullptr};}
 bool remove(const char *p){return files.erase(p);}
 bool exists(const char *p){return files.count(p);}
 bool rename(const char *p,const char *q){
    if(failRename && string(p)=="/midimap.tmp") return false;
    files[q]=files.at(p); return remove(p);
 }
} SD;
struct {string reply;void println(const char *s){reply=s;}} Serial;
bool enabled;
bool appIsPlaying(){return busy;}
bool appMixerRecording(){return false;}
bool appMixerRecHeld(){return false;}
bool midiMapWritable(){return true;}
''' + app[app.index('midimap::Map active;'):app.index('Mode mixerMode')] + app[app.index('FLASHMEM bool parse'):app.index('FLASHMEM void resetMixer')] + app[app.index('FLASHMEM void midiMapLoad'):app.rindex('#endif')] + r'''
using smcmix::Action;
const string data=R"(CSV_TEXT)";
void submit(const char *crc){
 midiMapCommand("BEGIN");
 size_t start=data.find('\n')+1;
 while(start<data.size()){
   auto end=data.find('\n',start);
   midiMapCommand(("ROW "+data.substr(start,end-start)).c_str());
   start=end+1;
 }
 midiMapCommand(crc);
}
int main(){
 files[path]="old";
 busy=true; submit("SAVE CHECKSUM");assert(Serial.reply=="ERR MAP busy");
 busy=false;submit("SAVE 00000000");assert(files[path]=="old" && Serial.reply=="ERR MAP checksum");
 failRename=true;submit("SAVE CHECKSUM");assert(files[path]=="old" && active.count==0);
 failRename=false;submit("SAVE CHECKSUM");assert(files[path]==data && files[backup]=="old");
 assert(Serial.reply=="OK MAP SAVE");active.count=0;midiMapLoad();assert(active.count==51);
 for(int c=1;c<=8;c++){
  for(int n=0;n<16384;n++){
   auto e=active.decode(0xe0,c,n&127,n>>7);
   assert(e.action==Action::Volume && e.voice==c && e.value==smcmix::decode(0,0xe0,c,n&127,n>>7).value);
  }
  for(int n:{c-1,c+7,c+15}){
   auto e=active.decode(0x90,1,n,127);
   assert(e.voice==c && e.action==smcmix::decode(0,0x90,1,n,127).action);
   assert(active.decode(0x90,1,n,127).action==Action::None);
   assert(active.decode(0x80,1,n,99).action==Action::None);
  }
 }
 assert(active.decode(0x90,1,70,1).value==1);
 assert(active.decode(0x90,1,91,127).action==Action::None);
 assert(active.decode(0x90,1,70,0).action==Action::None);
 assert(active.decode(0x80,1,91,1).action==Action::FnHold);
 assert(active.decode(0xb0,1,16,65).value==-1);
 auto add=[](string s){return active.add(s.data());};
 assert(!add("cc,1,16,turn,8,twos,0"));
 assert(!add("cc,1,7,volume,9,absolute,0"));
 assert(!add("program,1,1,record,0,button,0"));
 assert(add("cc,16,7,turn,3,twos,0") && active.decode(0xb0,16,7,127).value==-1);
 assert(add("cc,16,8,turn,3,offset,0") && active.decode(0xb0,16,8,65).value==1);
 assert(add("cc,16,9,turn,3,absolute,0") && active.decode(0xb0,16,9,12).action==Action::None);
 assert(active.decode(0xb0,16,9,10).value==-2);
 assert(add("cc,1,7,volume,1,absolute,0"));
 for(int n=0;n<128;n++) assert((active.decode(0xb0,1,7,n).value>0)==(n>0));
 assert(add("program,16,2,play,0,button,0"));
 for(int i=0;i<2;i++)assert(active.decode(0xc0,16,2,0).action==Action::Play);
}
'''.replace('CSV_TEXT',csv).replace('CHECKSUM',crc)
with tempfile.TemporaryDirectory() as d:
    src=Path(d)/'map.cpp'
    src.write_text(code)
    cmd=['c++','-std=c++17','-Wall','-Wextra','-I',str(root/'platformio')]
    if sys.platform=='darwin':
        sdk=subprocess.check_output(['xcrun','--show-sdk-path'],text=True).strip()
        cmd+=['-isystem',str(Path(sdk)/'usr/include/c++/v1')]
    subprocess.run(cmd+[str(src),'-o',d+'/test'],check=True)
    subprocess.run([d+'/test'],check=True)
