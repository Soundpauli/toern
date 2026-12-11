#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

namespace toern_app_preferences {
constexpr size_t capacity = 1024, maxPayload = 512;
constexpr unsigned eepromAddress = 256;
inline uint32_t crc32(const uint8_t *p,size_t n) {
  uint32_t crc=0xffffffffu;
  while(n--){crc^=*p++;for(unsigned i=0;i<8;++i)crc=(crc&1)?(crc>>1)^0xedb88320u:crc>>1;}
  return ~crc;
}
struct Store {
  // Records: zero-padded app ID (4), version (1), LE length (2), payload.
  // Zero padding terminates the list. IDs survive app removal/build changes.
  uint8_t bytes[capacity]{};
  static unsigned length(const uint8_t *p){return unsigned(p[5])|(unsigned(p[6])<<8);}
  static bool key(const char *id,uint8_t out[4]) {
    if(!id)return false;
    const size_t n=strlen(id);if(!n||n>4)return false;
    for(size_t i=0;i<n;++i)if(uint8_t(id[i])<33||uint8_t(id[i])>126)return false;
    memset(out,0,4);memcpy(out,id,n);return true;
  }
  bool valid() const {
    size_t p=0;unsigned count=0;
    while(p<capacity&&bytes[p]){
      if(++count>16||capacity-p<7||!bytes[p+4])return false;
      bool ended=false;
      for(unsigned i=0;i<4;++i){const uint8_t c=bytes[p+i];if(!c)ended=true;else if(ended||c<33||c>126)return false;}
      const unsigned n=length(bytes+p);if(!n||n>maxPayload||n>capacity-p-7)return false;
      for(size_t q=0;q<p;q+=7+length(bytes+q))if(!memcmp(bytes+q,bytes+p,4))return false;
      p+=7+n;
    }
    for(;p<capacity;++p)if(bytes[p])return false;
    return true;
  }
  const uint8_t *get(const char *id,uint8_t version,unsigned n) const {
    uint8_t k[4];if(!key(id,k)||!valid())return nullptr;
    for(size_t p=0;p<capacity&&bytes[p];p+=7+length(bytes+p))
      if(!memcmp(bytes+p,k,4))return bytes[p+4]==version&&length(bytes+p)==n?bytes+p+7:nullptr;
    return nullptr;
  }
  bool put(const char *id,uint8_t version,const uint8_t *data,unsigned n) {
    uint8_t k[4];if(!key(id,k)||!version||!n||n>maxPayload||!data||!valid())return false;
    size_t used=0,at=capacity;unsigned old=0,count=0;
    while(used<capacity&&bytes[used]){
      const unsigned len=length(bytes+used);++count;
      if(!memcmp(bytes+used,k,4)){at=used;old=7+len;}
      used+=7+len;
    }
    if(at==capacity){if(count==16)return false;at=used;}
    if(used-old+7+n>capacity)return false;
    if(old==7+n&&bytes[at+4]==version&&!memcmp(bytes+at+7,data,n))return false;
    memmove(bytes+at+7+n,bytes+at+old,used-at-old);
    memcpy(bytes+at,k,4);bytes[at+4]=version;bytes[at+5]=n&255;bytes[at+6]=n>>8;
    memcpy(bytes+at+7,data,n);memset(bytes+used-old+7+n,0,capacity-(used-old+7+n));return true;
  }
};
template<class EEPROM> bool read(EEPROM& e,Store& out) {
  const char *magic="TAP1";
  for(unsigned i=0;i<4;++i)if(e.read(eepromAddress+i)!=uint8_t(magic[i]))return false;
  uint32_t crc=0;for(unsigned i=0;i<4;++i)crc|=uint32_t(e.read(eepromAddress+4+i))<<(8*i);
  Store value;for(unsigned i=0;i<capacity;++i)value.bytes[i]=e.read(eepromAddress+8+i);
  if(!value.valid()||crc32(value.bytes,capacity)!=crc)return false;
  out=value;return true;
}
template<class EEPROM> bool write(EEPROM& e,const Store& value) {
  if(!value.valid())return false;
  e.update(eepromAddress,0);
  for(unsigned i=0;i<capacity;++i)e.update(eepromAddress+8+i,value.bytes[i]);
  const uint32_t crc=crc32(value.bytes,capacity);
  for(unsigned i=0;i<4;++i)e.update(eepromAddress+4+i,(crc>>(8*i))&255);
  const char *magic="TAP1";for(int i=3;i>=0;--i)e.update(eepromAddress+i,magic[i]);
  Store check;return read(e,check)&&!memcmp(value.bytes,check.bytes,capacity);
}
}
