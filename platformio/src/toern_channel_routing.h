#pragma once
#include <stdint.h>
namespace toern_routing {
constexpr uint8_t channels[]={1,2,3,4,5,6,7,8,11,13,14};
constexpr unsigned count=sizeof(channels);
enum Side:uint8_t {Left,Right,Both,SidechainOnly};
inline Side side(uint32_t packed,unsigned channel) {
  if(channel<1||channel>14)return Both;
  const unsigned value=(packed>>((channel-1)*2))&3u;
  return value==3 ? (channel<=3?Left:Right) : Side(value);
}
inline uint32_t assign(uint32_t packed,unsigned channel,Side value) {
  if(channel<1||channel>14||value>Both)return packed;
  const unsigned shift=(channel-1)*2;
  return (packed&~(3u<<shift))|(uint32_t(value)<<shift);
}
// The spare top nibble stores one silent TRIG voice. 0/F means none, so old
// route data (including erased 0xFFFFFFFF) retains its original meaning.
inline Side outputSide(uint32_t packed,unsigned channel,unsigned trigger) {
  return trigger&&channel==trigger&&(packed>>28)==channel?SidechainOnly:side(packed,channel);
}
inline uint32_t assignOutput(uint32_t packed,unsigned channel,Side value,unsigned trigger) {
  if(channel<1||channel>14||value>SidechainOnly)return packed;
  if(value==SidechainOnly)return channel==trigger?(packed&0x0fffffffu)|(uint32_t(channel)<<28):packed;
  packed=assign(packed,channel,value);
  if((packed>>28)==channel)packed&=0x0fffffffu;
  return packed;
}
inline bool left(Side side){return side==Left||side==Both;}
inline bool right(Side side){return side==Right||side==Both;}
}
