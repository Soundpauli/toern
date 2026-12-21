#pragma once
#include <cstdint>

namespace toern_music_scales {
enum Scale : uint8_t {ScaleMajor=0,ScaleMinor,ScaleHarmonic,ScaleDorian,ScalePenta,ScaleBlues,ScaleCount};
inline unsigned scaleCount(Scale sc){
  static const uint8_t n[]={7,7,7,7,5,6};
  return n[(unsigned)sc%6];
}
inline int scalePc(int tonic,Scale sc,unsigned d){
  static const uint8_t major[]={0,2,4,5,7,9,11};
  static const uint8_t naturalMinor[]={0,2,3,5,7,8,10};
  static const uint8_t harmonic[]={0,2,3,5,7,8,11};
  static const uint8_t dorian[]={0,2,3,5,7,9,10};
  static const uint8_t penta[]={0,3,5,7,10};
  static const uint8_t blues[]={0,3,5,6,7,10};
  const uint8_t *table=major;
  if(sc==ScaleMinor)table=naturalMinor;
  else if(sc==ScaleHarmonic)table=harmonic;
  else if(sc==ScaleDorian)table=dorian;
  else if(sc==ScalePenta)table=penta;
  else if(sc==ScaleBlues)table=blues;
  const unsigned n=scaleCount(sc);
  return (tonic+table[d%n])%12;
}
}
