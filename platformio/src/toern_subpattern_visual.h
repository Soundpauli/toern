#pragma once
#include <stdint.h>

namespace toern_subpattern_visual {
struct CopyFlash {
  uint8_t sourceSlot=0,targetSlot=0;
  unsigned sourcePage=0,targetPage=0;
  uint32_t started=0;
  bool valid=false;
  void begin(uint8_t src,unsigned sp,uint8_t dst,unsigned dp,uint32_t now) {
    sourceSlot=src;sourcePage=sp;targetSlot=dst;targetPage=dp;started=now;valid=true;
  }
  bool active(uint32_t now) const {return valid&&uint32_t(now-started)<1000u;}
  bool matches(uint8_t slot,unsigned page,uint32_t now) const {
    return active(now)&&
      ((slot==sourceSlot&&page==sourcePage)||(slot==targetSlot&&page==targetPage));
  }
  bool yellow(uint8_t slot,unsigned page,uint32_t now) const {
    return matches(slot,page,now)&&((now/250u)&1u)==0;
  }
};
// Same A-H hues as LP_KEYS_SLOT_COL: green, yellow, orange, red,
// magenta, purple, cyan, lime. RGB LEDs use quarter intensity for empty cells.
constexpr uint8_t palette[8] = {21,13,9,5,53,49,37,17};
constexpr uint32_t colors[8] = {
  0x00ff00,0xffff00,0xff5500,0xff0000,
  0xff00ff,0x8800ff,0x00ffff,0x88ff00
};
// MIDI RGB channels are 7-bit. Empty cells use the smallest visible values
// that preserve each hue (orange 3:1, violet/lime 1:2), versus full-scale notes.
constexpr uint32_t dark7[8] = {
  0x000100,0x010100,0x030100,0x010000,
  0x010001,0x010002,0x000101,0x010200
};
inline uint32_t cellRgb7(uint8_t slot,bool notes,bool current,bool selected,uint32_t now) {
  if(((now/250u)&1u)==0){
    if(current)return 0x7f7f7f;
    if(selected)return 0x00007f;
  }
  if(!notes)return dark7[slot&7];
  const uint32_t rgb=colors[slot&7];
  return ((((rgb>>16)&255)*127u/255u)<<16)|((((rgb>>8)&255)*127u/255u)<<8)|((rgb&255)*127u/255u);
}
inline uint32_t cellRgb(uint8_t slot,bool notes,bool current,bool selected,uint32_t now) {
  const bool blink=((now/250u)&1u)==0;
  if(blink&&current)return 0xffffff;
  if(blink&&selected)return 0x0000ff;
  const uint32_t rgb=colors[slot&7];
  return notes?rgb:(rgb&0xfcfcfc)>>2;
}
}
