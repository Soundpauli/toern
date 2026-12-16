#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#define FLASHMEM
#define DMAMEM
#define EXTMEM
template<class T> T constrain(T value, T low, T high) { return std::clamp(value, low, high); }
uint32_t millis();
inline void yield() {}
