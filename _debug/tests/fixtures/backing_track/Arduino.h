#pragma once
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <cstdio>
#include <algorithm>
using std::min; using std::max;
#define DMAMEM
#define FLASHMEM
#define PROGMEM
#define IRQ_SOFTWARE 1
#define IRQ_PIT 2
inline bool audioIrq = true;
#define NVIC_IS_ENABLED(x) audioIrq
#define NVIC_DISABLE_IRQ(x) (audioIrq=false)
#define NVIC_ENABLE_IRQ(x) (audioIrq=true)
inline uint32_t clockMs=100;
inline unsigned long millis() { return clockMs; }
struct elapsedMillis { operator unsigned() const { return 100; } void operator=(int) {} };
template<class T> T constrain(T v,T a,T b) { return min(max(v,a),b); }
