#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

namespace toern_panel {
enum Command:uint8_t {Hello=1,State=2,Ack=3,Bye=4};
constexpr unsigned headerSize=11,shortSize=12,stateSize=23;
constexpr uint32_t leaseMs=750;
struct Frame {
  Command command=Hello;
  uint16_t session=0,counters[4]={};
  uint8_t sequence=0,buttons=0,touches=0;
};
inline unsigned encode(const Frame &f,uint8_t *out){
  const uint8_t header[]={0xf0,0x7d,'T','O','E','R','N',1,uint8_t(f.command),uint8_t(f.session&127),uint8_t((f.session>>7)&127)};
  memcpy(out,header,sizeof header);
  unsigned n=headerSize;
  if(f.command==State){
    out[n++]=f.sequence&127;out[n++]=f.buttons&15;out[n++]=f.touches&31;
    for(unsigned i=0;i<4;++i){out[n++]=f.counters[i]&127;out[n++]=(f.counters[i]>>7)&127;}
  }
  out[n++]=0xf7;return n;
}
inline bool decode(const uint8_t *data,unsigned length,Frame &f){
  if(!data||(length!=shortSize&&length!=stateSize))return false;
  const uint8_t magic[]={0xf0,0x7d,'T','O','E','R','N',1};
  if(memcmp(data,magic,sizeof magic)||data[length-1]!=0xf7)return false;
  for(unsigned i=1;i<length-1;++i)if(data[i]>127)return false;
  if(data[8]<Hello||data[8]>Bye)return false;
  f.command=Command(data[8]);f.session=data[9]|(uint16_t(data[10])<<7);
  if(length!=(f.command==State?stateSize:shortSize))return false;
  if(f.command==State){
    f.sequence=data[11];f.buttons=data[12];f.touches=data[13];
    if(f.buttons>15||f.touches>31)return false;
    for(unsigned i=0;i<4;++i)f.counters[i]=data[14+i*2]|(uint16_t(data[15+i*2])<<7);
  }
  return true;
}
// Cumulative turns tolerate a missed snapshot; sequence numbers reject repeats.
struct Receiver {
  uint16_t session=0,counters[4]={};
  uint8_t sequence=0;
  uint32_t lastSeen=0;
  bool live=false,haveState=false,armed=false;
  void reset(){live=haveState=armed=false;}
  bool expired(uint32_t now)const{return live&&uint32_t(now-lastSeen)>=leaseMs;}
  bool hello(uint16_t token,uint32_t now){
    if(live&&session==token)return false;
    reset();live=true;session=token;lastSeen=now;return true;
  }
  bool state(const Frame &f,uint32_t now,int delta[4]){
    if(!live||f.session!=session||f.command!=State)return false;
    const uint8_t distance=(f.sequence-sequence)&127;
    if(haveState&&(!distance||distance>=64))return false;
    for(unsigned i=0;i<4;++i){
      int step=(f.counters[i]-counters[i])&16383;
      if(step>=8192)step-=16384;
      // Rebase corrupt/implausible jumps without turning a control wildly.
      delta[i]=haveState&&armed&&step>=-512&&step<=512?step:0;
      counters[i]=f.counters[i];
    }
    sequence=f.sequence;haveState=true;lastSeen=now;
    if(!f.buttons&&!f.touches)armed=true;
    return true;
  }
};
}
