"""Run the production snapshot codec and storage transaction with injected power cuts."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[2]
code=r'''
#include <cassert>
#include <cstdint>
#include <cstring>
#include <string>
#include <map>
#include <algorithm>
#include <stdexcept>
#define FILE_READ 0
#define O_WRITE 1
#define O_CREAT 2
#define O_TRUNC 4
#include "src/toern_settings_snapshot.h"
using namespace toern_settings;
struct Cut{};
struct FS;
struct File {
 FS* fs=nullptr;std::string path;size_t pos=0;bool ok=false;
 operator bool()const{return ok;}
 bool available();int read();size_t write(const uint8_t*,size_t);void flush(){}void close(){}
};
struct FS {
 std::map<std::string,std::string> files;
 int cut=-1,events=0,partial=-1;bool failRename=false,failWrite=false;
 void mutation(){if(events++==cut)throw Cut{};}
 bool exists(const char *p){return files.count(p);}
 File open(const char *p,int flags){
  if(!flags&&!exists(p))return {};
  if(flags&O_TRUNC){files[p].clear();mutation();}
  return {this,p,0,true};
 }
 bool remove(const char *p){if(!files.erase(p))return false;mutation();return true;}
 bool rename(const char *a,const char *b){if(failRename||!exists(a)||exists(b))return false;files[b]=files[a];files.erase(a);mutation();return true;}
};
bool File::available(){return ok&&pos<fs->files[path].size();}
int File::read(){return available()?(uint8_t)fs->files[path][pos++]:-1;}
size_t File::write(const uint8_t *p,size_t n){
 if(fs->failWrite)return 0;
 size_t count=fs->partial<0?n:std::min(n,size_t(fs->partial));
 fs->files[path].append((const char*)p,count);fs->mutation();
 if(fs->partial>=0)throw Cut{};
 return count;
}
auto reader=[](FS& fs,const char* path,Snapshot& s){return read(fs,path,s);};
bool equal(const Snapshot&a,const Snapshot&b){uint8_t x[size],y[size];encode(a,x);encode(b,y);return !memcmp(x,y,size);}
int main(){
 auto old=defaults();assert(valid(old)&&old.bass==0);old.pack=7;old.drive=3;old.light[2]=5;old.sp0[3]=1;
 const uint8_t appBytes[]={1,123,0};assert(old.apps.put("PONG",1,appBytes,3));
 auto next=old;uint8_t on=1;assert(next.apps.put("4DEM",1,&on,1));next.pack=12;next.drive=6;next.bass=1;next.menu[13]=1;next.light[1]=31;next.routes=0x12345678;
 auto device=next;keepDeviceLayout(device,4);assert(device.menu[13]==4);keepDeviceLayout(device,255);assert(device.menu[13]==4);
 uint8_t bytes[size];encode(next,bytes);Snapshot decoded;assert(decode(bytes,decoded)&&equal(decoded,next));
 for(unsigned index:{0,1,2,3,5,7,9,13,24,25,27,28,30,33,36,37,42,44,45,46,47,48,49,50,51,52,54,55,56,57,58,59}){
  auto bad=old;bad.menu[index]=254;assert(!valid(bad));
 }
 auto bad=old;bad.drive=7;assert(!valid(bad));bad=old;bad.light[2]=6;assert(!valid(bad));bad=old;bad.sp0[1]=2;assert(!valid(bad));bad=old;bad.bass=2;assert(!valid(bad));
 // A V2 file remains readable and starts new app preferences at defaults.
 FS legacyFS;char prefix[100];snprintf(prefix,sizeof(prefix),"TOERN_SETTINGS_V2\nLEN=81\nCRC=%08lX\nDATA=",(unsigned long)crc32(bytes,81));
 std::string legacyText=prefix;const char *hex="0123456789ABCDEF";
 for(unsigned i=0;i<81;++i){legacyText+=hex[bytes[i]>>4];legacyText+=hex[bytes[i]&15];}legacyText+='\n';
 legacyFS.files["old.txt"]=legacyText;Snapshot migrated;assert(read(legacyFS,"old.txt",migrated));
 auto expected=next;expected.apps={};expected.bass=0;assert(equal(migrated,expected));
 // V3 kept app preferences and loads a missing BASS byte as OFF.
 FS v3FS;char v3Prefix[120];snprintf(v3Prefix,sizeof(v3Prefix),"TOERN_SETTINGS_V3\nLEN=%u\nCRC=%08lX\nDATA=",unsigned(v3Size),(unsigned long)crc32(bytes,v3Size));
 std::string v3Text=v3Prefix;
 for(unsigned i=0;i<v3Size;++i){v3Text+=hex[bytes[i]>>4];v3Text+=hex[bytes[i]&15];}v3Text+='\n';
 v3FS.files["v3.txt"]=v3Text;Snapshot v3Migrated;assert(read(v3FS,"v3.txt",v3Migrated));
 auto v3Expected=next;v3Expected.bass=0;assert(equal(v3Migrated,v3Expected));
 FS initial;assert(save(initial,"settings.txt",old,reader));
 assert(save(initial,"settings.txt",next,reader));
 Snapshot restored;assert(read(initial,"settings.txt",restored)&&equal(restored,next));
 assert(read(initial,"settings.bak",restored)&&equal(restored,old));
 // Each byte is protected by one CRC, including DRV, routes and every LGHT flag.
 const auto good=initial.files["settings.txt"];
 const size_t data=good.find("DATA=")+5;
 for(size_t i=0;i<size*2;++i){FS corrupt=initial;corrupt.files["settings.txt"][data+i]=good[data+i]=='0'?'1':'0';
  assert(!read(corrupt,"settings.txt",restored));assert(recover(corrupt,"settings.txt",restored,reader)&&equal(restored,old));}
 // Interrupt after every mutating step during a replacement: recover old or new.
 for(int event=0;event<12;++event){FS fs=initial;fs.cut=event;fs.events=0;
  try{save(fs,"settings.txt",old,reader);}catch(Cut&){}
  fs.cut=-1;assert(recover(fs,"settings.txt",restored,reader));assert(equal(restored,old)||equal(restored,next));}
 // Power loss part-way through every byte of the temporary file.
 for(int cut=0;cut<int(good.size());++cut){FS fs=initial;fs.partial=cut;
  try{save(fs,"settings.txt",old,reader);}catch(Cut&){}
  assert(recover(fs,"settings.txt",restored,reader)&&equal(restored,next));}
 // Recover a complete temporary file when final rename was interrupted.
 FS temp=initial;temp.files["settings.tmp"]=temp.files["settings.txt"];temp.files.erase("settings.txt");
 assert(recover(temp,"settings.txt",restored,reader)&&equal(restored,next));
 // A failed attempt cannot destroy the only valid temporary snapshot.
 temp.files.erase("settings.bak");temp.cut=1;temp.events=0;
 try{save(temp,"settings.txt",old,reader);}catch(Cut&){}
 temp.cut=-1;assert(recover(temp,"settings.txt",restored,reader)&&equal(restored,next));
 FS failed=initial;failed.failRename=true;assert(!save(failed,"settings.txt",old,reader));assert(recover(failed,"settings.txt",restored,reader));
 failed=initial;failed.failWrite=true;assert(!save(failed,"settings.txt",old,reader));assert(recover(failed,"settings.txt",restored,reader)&&equal(restored,next));
 // Numbered slots are independent; replacing one retains its own prior version.
 FS presets;assert(save(presets,"settings/preset-01.txt",old,reader));assert(save(presets,"settings/preset-99.txt",next,reader));
 assert(read(presets,"settings/preset-01.txt",restored)&&equal(restored,old));
 assert(save(presets,"settings/preset-01.txt",next,reader));
 assert(read(presets,"settings/preset-01.bak",restored)&&equal(restored,old));
 assert(read(presets,"settings/preset-99.txt",restored)&&equal(restored,next));
}
'''
with tempfile.TemporaryDirectory(prefix='toern-settings-snapshots-') as tmp:
 p=Path(tmp);(p/'snapshots.cpp').write_text(code)
 cmd=['c++','-std=c++17','-fsanitize=address,undefined']
 sdk=Path('/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1')
 if sdk.exists():cmd+=['-isystem',str(sdk)]
 subprocess.run(cmd+['-I',str(root/'platformio'),str(p/'snapshots.cpp'),'-o',str(p/'snapshots')],check=True)
 subprocess.run([str(p/'snapshots')],check=True)
print('PASS: complete snapshot/DRV/LGHT/BASS round-trip, V2/V3 migration, strict validation, CRC corruption, interrupted writes/renames, retained backup, temporary-file recovery and independent preset slots.')
