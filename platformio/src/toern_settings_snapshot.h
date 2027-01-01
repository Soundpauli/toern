#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "toern_settings_config.h"
#include "toern_app_preferences.h"

// One versioned format for automatic recovery and user presets. No EEPROM dump:
// migration markers and board layout can be handled explicitly on application.
namespace toern_settings {
constexpr size_t legacySize=81, v3Size=legacySize+toern_app_preferences::capacity, size=v3Size+1;
struct Snapshot {
  uint32_t pack=1;
  uint8_t menu[60]{};
  uint8_t sp0[8]{};
  uint32_t routes=0xffffffffu;
  uint8_t light[3]={6,0,1};
  uint8_t drive=0, audioMigration=0;
  toern_app_preferences::Store apps;
  uint8_t bass=0;
};
inline Snapshot defaults() {
  Snapshot s;
  const uint8_t menu[60]={
    1,1,2,255,255,2,0,70,1,10,24,1,0,4,2,13,8,70,0,0,
    0,0,0,0,2,0,64,1,1,0,12,0,0,5,6,0,0,1,10,10,
    10,10,0,0,8,1,0,8,0,1,0xA5,1,0,2,0,0xA5,1,0,0xA5,0
  };
  memcpy(s.menu,menu,60);return s;
}
inline void keepDeviceLayout(Snapshot& s,uint8_t current,uint8_t fallback=4) {
  s.menu[13]=current>=1&&current<=4?current:fallback;
}
inline bool valid(const Snapshot& s) {
  if(!s.apps.valid()||s.pack>999||!toern_config::valid(s.menu)||s.drive>6||s.audioMigration!=0||
     !s.light[0]||s.light[0]>32||s.light[1]>64||s.light[2]>5||s.bass>1)return false;
  for(uint8_t v:s.sp0)if(v>1)return false;
  return true;
}
inline void put32(uint8_t *p,uint32_t v){for(unsigned i=0;i<4;++i)p[i]=v>>(8*i);}
inline uint32_t get32(const uint8_t *p){uint32_t v=0;for(unsigned i=0;i<4;++i)v|=uint32_t(p[i])<<(8*i);return v;}
inline void encode(const Snapshot& s,uint8_t *b){
  put32(b,s.pack);memcpy(b+4,s.menu,60);memcpy(b+64,s.sp0,8);
  put32(b+72,s.routes);memcpy(b+76,s.light,3);b[79]=s.drive;b[80]=s.audioMigration;
  memcpy(b+legacySize,s.apps.bytes,toern_app_preferences::capacity);
  b[v3Size]=s.bass?1:0;
}
inline bool decode(const uint8_t *b,Snapshot& s,size_t count=size){
  if(count!=size&&count!=v3Size&&count!=legacySize)return false;
  s.pack=get32(b);memcpy(s.menu,b+4,60);memcpy(s.sp0,b+64,8);
  s.routes=get32(b+72);memcpy(s.light,b+76,3);s.drive=b[79];s.audioMigration=b[80];
  s.apps={};s.bass=0;
  if(count==v3Size||count==size)memcpy(s.apps.bytes,b+legacySize,toern_app_preferences::capacity);
  if(count==size)s.bass=b[v3Size]?1:0;
  return valid(s);
}
inline uint32_t crc32(const uint8_t *b,size_t n){uint32_t crc=0xffffffffu;while(n--){crc^=*b++;for(unsigned i=0;i<8;++i)crc=(crc&1)?(crc>>1)^0xedb88320u:crc>>1;}return ~crc;}
inline int nibble(char c){return c>='0'&&c<='9'?c-'0':c>='A'&&c<='F'?c-'A'+10:c>='a'&&c<='f'?c-'a'+10:-1;}
template<class File> bool line(File& f,char *out,size_t cap){
  size_t n=0;bool any=false,overflow=false;
  while(f.available()){int c=f.read();if(c<0)break;any=true;if(c=='\n')break;if(c=='\r')continue;if(n+1<cap)out[n++]=char(c);else overflow=true;}
  out[n]=0;return any&&!overflow;
}
template<class FS> bool read(FS& fs,const char *path,Snapshot& out){
  auto f=fs.open(path,FILE_READ);if(!f)return false;
  char text[size*2+8];uint8_t bytes[size];bool ok=false;
  do{
    if(!line(f,text,sizeof(text)))break;
    const bool legacy=!strcmp(text,"TOERN_SETTINGS_V2");
    const bool v3=!strcmp(text,"TOERN_SETTINGS_V3");
    if(!legacy&&!v3&&strcmp(text,"TOERN_SETTINGS_V4"))break;
    const size_t count=legacy?legacySize:v3?v3Size:size;
    char expected[24];snprintf(expected,sizeof(expected),"LEN=%u",unsigned(count));
    if(!line(f,text,sizeof(text))||strcmp(text,expected))break;
    if(!line(f,text,sizeof(text))||strncmp(text,"CRC=",4)||strlen(text+4)!=8)break;
    bool hex=true;for(unsigned i=4;i<12;++i)hex&=nibble(text[i])>=0;if(!hex)break;
    const uint32_t crc=strtoul(text+4,nullptr,16);
    if(!line(f,text,sizeof(text))||strncmp(text,"DATA=",5)||strlen(text+5)!=count*2)break;
    for(size_t i=0;i<count;++i){int a=nibble(text[5+i*2]),b=nibble(text[6+i*2]);if(a<0||b<0){hex=false;break;}bytes[i]=(a<<4)|b;}
    if(!hex||crc32(bytes,count)!=crc)break;
    Snapshot candidate;if(!decode(bytes,candidate,count))break;out=candidate;ok=true;
  }while(false);
  f.close();return ok;
}
inline bool paths(const char *path,char *tmp,char *bak,size_t cap){
  size_t n=strlen(path);if(n>=4&&!strcmp(path+n-4,".txt"))n-=4;
  return snprintf(tmp,cap,"%.*s.tmp",int(n),path)<int(cap)&&snprintf(bak,cap,"%.*s.bak",int(n),path)<int(cap);
}
template<class FS,class Reader> bool recover(FS& fs,const char *path,Snapshot& out,Reader reader){
  char tmp[80],bak[80];if(!paths(path,tmp,bak,sizeof(tmp)))return false;
  return reader(fs,path,out)||reader(fs,tmp,out)||reader(fs,bak,out);
}
template<class FS,class Reader> bool save(FS& fs,const char *path,const Snapshot& value,Reader reader){
  if(!valid(value))return false;
  char tmp[80],bak[80];if(!paths(path,tmp,bak,sizeof(tmp)))return false;
  // Preserve a recovered temporary snapshot before reusing its filename.
  Snapshot old;
  const bool mainValid=reader(fs,path,old);
  if(!mainValid&&reader(fs,tmp,old)){
    Snapshot previous;
    if(!reader(fs,bak,previous)){
      if(fs.exists(bak)&&!fs.remove(bak))return false;
      if(!fs.rename(tmp,bak))return false;
    }
  }
  uint8_t bytes[size];encode(value,bytes);
  char text[size*2+80];int n=snprintf(text,sizeof(text),"TOERN_SETTINGS_V4\nLEN=%u\nCRC=%08lX\nDATA=",unsigned(size),(unsigned long)crc32(bytes,size));
  const char *hex="0123456789ABCDEF";
  for(uint8_t b:bytes){text[n++]=hex[b>>4];text[n++]=hex[b&15];}text[n++]='\n';
  auto f=fs.open(tmp,O_WRITE|O_CREAT|O_TRUNC);if(!f)return false;
  bool written=f.write((const uint8_t*)text,n)==size_t(n);f.flush();f.close();
  Snapshot check;uint8_t verify[size];
  if(!written||!read(fs,tmp,check))return false;
  encode(check,verify);if(memcmp(bytes,verify,size))return false;
  // At every step at least one CRC-verified current/tmp/previous file survives.
  if(mainValid){
    if(fs.exists(bak)&&!fs.remove(bak))return false;
    if(!fs.rename(path,bak))return false;
  }else if(fs.exists(path)&&!fs.remove(path))return false;
  if(!fs.rename(tmp,path))return false;
  return read(fs,path,check);
}
}
