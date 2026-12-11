#pragma once
#include <cstdint>
struct CHSV { int h,s,v; CHSV(int h,int s,int v):h(h),s(s),v(v){} };
struct CRGB {
  int r,g,b,value;
  CRGB(int r=0,int g=0,int b=0):r(r),g(g),b(b),value((r<<16)|(g<<8)|b){}
  CRGB(CHSV hsv):CRGB(hsv.h,hsv.s,hsv.v){}
  static const CRGB Black;
};
inline const CRGB CRGB::Black{};
