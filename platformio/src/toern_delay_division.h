#pragma once
#include <math.h>

namespace toern_delay {
struct Division { unsigned numerator, denominator; const char *label; };
// Whole-note fractions, ordered shortest to longest. Keep the existing 0..32
// saved control and feedback range; each pair of positions shares a time step.
static constexpr Division divisions[] = {
  {0,1,"OFF"}, {1,128,"1/128"}, {1,96,"1/96"}, {3,256,"3/256"},
  {1,64,"1/64"}, {1,48,"1/48"}, {3,128,"3/128"}, {1,32,"1/32"},
  {1,24,"1/24"}, {3,64,"3/64"}, {1,16,"1/16"}, {1,12,"1/12"},
  {3,32,"3/32"}, {1,8,"1/8"}, {1,6,"1/6"}, {3,16,"3/16"}, {1,4,"1/4"}
};
inline float milliseconds(unsigned index,float bpm) {
  if(!(bpm>0)||!isfinite(bpm))bpm=100;
  return 240000.0f/bpm*divisions[index].numerator/divisions[index].denominator;
}
inline unsigned select(int slider,float bpm,float capacityMs) {
  if(slider<=0)return 0;
  if(slider>32)slider=32;
  unsigned index=(slider+1)/2;
  // Select a real musical division that fits, rather than truncating a tap to
  // an unrelated millisecond duration while continuing to show its old label.
  while(index>0&&milliseconds(index,bpm)>capacityMs)--index;
  return index;
}
}
