#pragma once
#include <cstdint>
struct CRGB {
    uint8_t r, g, b;
    constexpr CRGB(uint8_t r, uint8_t g, uint8_t b) : r(r), g(g), b(b) {}
    constexpr CRGB(uint32_t rgb = 0) : CRGB(rgb >> 16, rgb >> 8, rgb) {}
    uint32_t packed() const { return (r << 16) | (g << 8) | b; }
    void nscale8_video(uint8_t level) {
        for (auto c : {&r, &g, &b}) *c = (*c * level >> 8) + (*c && level);
    }
};
inline CRGB blend(CRGB a, CRGB b, uint8_t amount) {
    auto channel = [amount](int x, int y) { return ((x << 8) + y + (y - x) * amount) >> 8; };
    return {uint8_t(channel(a.r,b.r)), uint8_t(channel(a.g,b.g)), uint8_t(channel(a.b,b.b))};
}
