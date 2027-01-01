// FIREWORK owns rocket flight, clipped and contained bursts, and explosion triggers.
// Coordinates are 1-based matrix cells. y = 1 is the bottom row.
// Motion is 1/16 pixel and advances once per 60 fps frame.

#ifndef FIREWORK_ENGINE_INO_H
#define FIREWORK_ENGINE_INO_H

#include <stdint.h>

static const int FW_SCALE = 16;
static const int FW_ROCKETS = 3;
static const int FW_BURSTS = 3;
static const int FW_SPARKS = 16;
static const int FW_ACTIVE_CAP = 3;

struct FireworkRocket {
  uint8_t active;
  uint8_t curved;
  int16_t x;
  int16_t y;
  int16_t prevX;
  int16_t prevY;
  int16_t vx;
  int16_t vy;
  int16_t curve;
  uint8_t hue;
  uint8_t age;
  int16_t burstY;
};

struct FireworkBurst {
  uint8_t active;
  uint8_t clipped;
  uint8_t spokes;
  int16_t cx;
  int16_t cy;
  uint8_t hue;
  uint8_t age;
  uint8_t reach;
};
static const uint8_t FW_BURST_LIFE = 36;

static FireworkRocket fwRockets[FW_ROCKETS];
static FireworkBurst fwBursts[FW_BURSTS];
static uint8_t fwPix[17][33][3];
static int fwWidth = 32;
static int fwHeight = 16;
static int fwRate = 5;
static int fwSalvo = 1;
static uint8_t fwLaunchWait = 0;
static uint8_t fwNextVoice = 1;
static uint16_t fwExplosions = 0;
static uint16_t fwClipped = 0;
static uint16_t fwStraightLaunches = 0;
static uint16_t fwCurvedLaunches = 0;
static uint8_t fwLastOrigin = 0;
static uint16_t fwYearWait = 360;
static uint8_t fwYearAge = 0;
static uint8_t fwYearX = 1;
static uint8_t fwYearY = 1;
static const uint8_t FW_YEAR_LIFE = 110;
static const uint8_t FW_YEAR_W = 19;
static const uint8_t FW_YEAR_H = 5;

void fireworkPlot(int x, int y, uint8_t r, uint8_t g, uint8_t b);
void fireworkBang(int voice, int velocity);
int fireworkRandom(int limit);

static int fwRand(int limit) {
  if (limit <= 1) return 0;
  int value = fireworkRandom(limit);
  if (value < 0) value = 0;
  if (value >= limit) value = limit - 1;
  return value;
}

static void fwHueRgb(uint8_t hue, uint8_t scale, uint8_t &r, uint8_t &g, uint8_t &b) {
  const uint8_t sector = hue / 43;
  const uint8_t rise = (uint8_t)((hue - sector * 43) * 6);
  const uint8_t fall = (uint8_t)(255 - rise);
  uint8_t rr = 0, gg = 0, bb = 0;
  switch (sector) {
    case 0: rr = 255; gg = rise; bb = 0; break;
    case 1: rr = fall; gg = 255; bb = 0; break;
    case 2: rr = 0; gg = 255; bb = rise; break;
    case 3: rr = 0; gg = fall; bb = 255; break;
    case 4: rr = rise; gg = 0; bb = 255; break;
    default: rr = 255; gg = 0; bb = fall; break;
  }
  r = (uint8_t)((rr * scale) / 255);
  g = (uint8_t)((gg * scale) / 255);
  b = (uint8_t)((bb * scale) / 255);
}

static int fwCell(int16_t fixed) {
  return (fixed + FW_SCALE / 2) / FW_SCALE;
}

static int fwHypot(int dx, int dy) {
  uint32_t n = (uint32_t)(dx * dx + dy * dy);
  if (n == 0) return 0;
  uint32_t x = n;
  uint32_t y = (x + 1u) / 2u;
  while (y < x) {
    x = y;
    y = (x + n / x) / 2u;
  }
  return (int)x;
}

static int fwFloorDiv(int value, int scale) {
  if (value >= 0) return value / scale;
  return -(((-value) + scale - 1) / scale);
}

static void fwClearFrame() {
  for (int y = 0; y <= 16; ++y) {
    for (int x = 0; x <= 32; ++x) {
      fwPix[y][x][0] = 0;
      fwPix[y][x][1] = 0;
      fwPix[y][x][2] = 0;
    }
  }
}

static void fwBlendCell(int x, int y, uint8_t r, uint8_t g, uint8_t b) {
  if (x < 1 || y < 1 || x > fwWidth || y > fwHeight) return;
  if (r > fwPix[y][x][0]) fwPix[y][x][0] = r;
  if (g > fwPix[y][x][1]) fwPix[y][x][1] = g;
  if (b > fwPix[y][x][2]) fwPix[y][x][2] = b;
}

// Split a sub-pixel point across neighbouring LEDs, same coverage idea as the boot waves.
static void fwSplat(int16_t fx, int16_t fy, uint8_t r, uint8_t g, uint8_t b) {
  const int x0 = fwFloorDiv(fx, FW_SCALE);
  const int y0 = fwFloorDiv(fy, FW_SCALE);
  const int xf = fx - x0 * FW_SCALE;
  const int yf = fy - y0 * FW_SCALE;
  for (int iy = 0; iy < 2; ++iy) {
    const int wy = iy ? yf : (FW_SCALE - yf);
    if (wy <= 0) continue;
    for (int ix = 0; ix < 2; ++ix) {
      const int wx = ix ? xf : (FW_SCALE - xf);
      if (wx <= 0) continue;
      const int weight = (wx * wy) / FW_SCALE;
      if (weight <= 0) continue;
      fwBlendCell(x0 + ix, y0 + iy,
                  (uint8_t)((r * weight) / FW_SCALE),
                  (uint8_t)((g * weight) / FW_SCALE),
                  (uint8_t)((b * weight) / FW_SCALE));
    }
  }
}

static void fwFlushFrame() {
  for (int y = 1; y <= fwHeight; ++y) {
    for (int x = 1; x <= fwWidth; ++x) {
      if (fwPix[y][x][0] | fwPix[y][x][1] | fwPix[y][x][2]) {
        fireworkPlot(x, y, fwPix[y][x][0], fwPix[y][x][1], fwPix[y][x][2]);
      }
    }
  }
}

static int fwFreeRocket() {
  for (int i = 0; i < FW_ROCKETS; ++i) if (!fwRockets[i].active) return i;
  return -1;
}

static int fwFreeBurst() {
  int oldest = 0;
  for (int i = 0; i < FW_BURSTS; ++i) {
    if (!fwBursts[i].active) return i;
    if (fwBursts[i].age > fwBursts[oldest].age) oldest = i;
  }
  return oldest;
}

static int fwActiveRockets() {
  int count = 0;
  for (int i = 0; i < FW_ROCKETS; ++i) if (fwRockets[i].active) ++count;
  return count;
}

static void fireworkSetMatrix(int width, int height) {
  fwWidth = width < 8 ? 8 : width;
  fwHeight = height < 8 ? 8 : height;
  if (fwWidth > 32) fwWidth = 32;
  if (fwHeight > 16) fwHeight = 16;
}

static void fireworkSetControls(int rate, int salvo) {
  if (rate < 1) rate = 1;
  if (rate > 16) rate = 16;
  if (salvo < 1) salvo = 1;
  if (salvo > 2) salvo = 2;
  fwRate = rate;
  fwSalvo = salvo;
}

static void fireworkReset() {
  for (int i = 0; i < FW_ROCKETS; ++i) fwRockets[i].active = 0;
  for (int i = 0; i < FW_BURSTS; ++i) fwBursts[i].active = 0;
  fwClearFrame();
  fwLaunchWait = 4;
  fwNextVoice = 1;
  fwExplosions = 0;
  fwClipped = 0;
  fwStraightLaunches = 0;
  fwCurvedLaunches = 0;
  fwLastOrigin = 0;
  fwYearWait = 360;
  fwYearAge = 0;
  fwYearX = 1;
  fwYearY = 1;
}

static int fwOriginX(uint8_t origin) {
  const int band = fwWidth / 6 > 2 ? fwWidth / 6 : 2;
  if (origin == 0) return 1 + fwRand(band);
  if (origin == 1) return fwWidth - fwRand(band);
  const int left = band + 1;
  const int right = fwWidth - band;
  if (right <= left) return fwWidth / 2;
  return left + fwRand(right - left + 1);
}

static void fwLaunchOne() {
  const int slot = fwFreeRocket();
  if (slot < 0) return;
  FireworkRocket &rocket = fwRockets[slot];
  const uint8_t origin = (uint8_t)fwRand(3);
  const int startX = fwOriginX(origin);
  rocket.active = 1;
  rocket.curved = (uint8_t)fwRand(2);
  rocket.x = (int16_t)(startX * FW_SCALE);
  rocket.y = (int16_t)(1 * FW_SCALE);
  rocket.prevX = rocket.x;
  rocket.prevY = rocket.y;
  rocket.vy = (int16_t)(4 + fwRand(2));
  rocket.hue = (uint8_t)fwRand(256);
  rocket.age = 0;
  rocket.burstY = (int16_t)((7 + fwRand(fwHeight - 8)) * FW_SCALE);
  if (rocket.curved) {
    const int towardCenter = startX < fwWidth / 2 ? 1 : -1;
    rocket.vx = (int16_t)(towardCenter * (1 + fwRand(2)));
    rocket.curve = (int16_t)towardCenter;
    fwCurvedLaunches++;
  } else {
    rocket.vx = 0;
    rocket.curve = 0;
    fwStraightLaunches++;
  }
  fwLastOrigin = origin;
}

static void fwExplode(FireworkRocket &rocket) {
  const int slot = fwFreeBurst();
  rocket.active = 0;
  FireworkBurst &burst = fwBursts[slot];
  const bool clipped = fwRand(3) == 0;
  int reach = 5 + fwRand(3);
  int cx = fwCell(rocket.x);
  int cy = fwCell(rocket.y);
  if (cx < 1) cx = 1;
  if (cx > fwWidth) cx = fwWidth;
  if (cy < 2) cy = 2;
  if (cy > fwHeight) cy = fwHeight;
  if (!clipped) {
    if (cx < 2) cx = 2;
    if (cx > fwWidth - 1) cx = fwWidth - 1;
    if (cy < 2) cy = 2;
    if (cy > fwHeight - 1) cy = fwHeight - 1;
    if (reach > cx - 1) reach = cx - 1;
    if (reach > fwWidth - cx) reach = fwWidth - cx;
    if (reach > cy - 1) reach = cy - 1;
    if (reach > fwHeight - cy) reach = fwHeight - cy;
    if (reach < 1) reach = 1;
  } else {
    if (fwRand(2) == 0) cx = fwRand(2) ? 1 : fwWidth;
    else cy = fwRand(2) ? fwHeight : 2;
    reach = 6 + fwRand(3);
  }
  burst.active = 1;
  burst.clipped = clipped ? 1 : 0;
  burst.spokes = (uint8_t)fwRand(2);
  burst.cx = (int16_t)(cx * FW_SCALE);
  burst.cy = (int16_t)(cy * FW_SCALE);
  burst.hue = rocket.hue;
  burst.age = 0;
  burst.reach = (uint8_t)reach;
  fwExplosions++;
  if (clipped) fwClipped++;
  const int voice = fwNextVoice;
  fwNextVoice = (uint8_t)(fwNextVoice >= 8 ? 1 : fwNextVoice + 1);
  fireworkBang(voice, 88 + fwRand(40));
}

static void fwArmYear() {
  const int spanX = fwWidth - FW_YEAR_W + 1;
  const int spanY = fwHeight - FW_YEAR_H + 1;
  fwYearX = (uint8_t)(1 + fwRand(spanX > 1 ? spanX : 1));
  fwYearY = (uint8_t)(1 + fwRand(spanY > 1 ? spanY : 1));
  fwYearAge = 1;
}

static void fireworkTick() {
  if (fwYearAge > 0) {
    fwYearAge++;
    if (fwYearAge > FW_YEAR_LIFE) {
      fwYearAge = 0;
      fwYearWait = (uint16_t)(480 + fwRand(420));
    }
  } else if (fwYearWait > 0) {
    fwYearWait--;
  } else {
    fwArmYear();
  }

  if (fwLaunchWait > 0) fwLaunchWait--;
  else {
    int room = FW_ACTIVE_CAP - fwActiveRockets();
    const int freeSlots = FW_ROCKETS - fwActiveRockets();
    if (room > freeSlots) room = freeSlots;
    int salvo = fwSalvo;
    if (salvo > room) salvo = room;
    for (int i = 0; i < salvo; ++i) fwLaunchOne();
    const int gap = 40 - fwRate;
    fwLaunchWait = (uint8_t)(gap < 10 ? 10 : gap);
  }

  for (int i = 0; i < FW_ROCKETS; ++i) {
    FireworkRocket &rocket = fwRockets[i];
    if (!rocket.active) continue;
    rocket.prevX = rocket.x;
    rocket.prevY = rocket.y;
    rocket.age++;
    if (rocket.curved && (rocket.age % 4) == 0) {
      rocket.vx = (int16_t)(rocket.vx + rocket.curve);
      if (rocket.vx > 5) rocket.vx = 5;
      if (rocket.vx < -5) rocket.vx = -5;
    }
    rocket.x = (int16_t)(rocket.x + rocket.vx);
    rocket.y = (int16_t)(rocket.y + rocket.vy);
    if (rocket.vy > 2 && (rocket.age % 3) == 0) rocket.vy--;
    const int cellX = fwCell(rocket.x);
    if (rocket.y >= rocket.burstY || rocket.age > 110 || cellX < -1 || cellX > fwWidth + 2) {
      fwExplode(rocket);
    }
  }

  for (int i = 0; i < FW_BURSTS; ++i) {
    FireworkBurst &burst = fwBursts[i];
    if (!burst.active) continue;
    burst.age++;
    if (burst.age > FW_BURST_LIFE) burst.active = 0;
  }
}

// Unit directions in 1/16, spaced around a circle so a burst opens outward.
static const int8_t kBurstDirX[FW_SPARKS] = {
  16, 15, 11, 6, 0, -6, -11, -15, -16, -15, -11, -6, 0, 6, 11, 15
};
static const int8_t kBurstDirY[FW_SPARKS] = {
  0, 6, 11, 15, 16, 15, 11, 6, 0, -6, -11, -15, -16, -15, -11, -6
};

// 4x5 digits, bit 3 is the left column. Rows run from the top of the glyph.
static const uint8_t kYearGlyph[4][5] = {
  {0x6, 0x9, 0x2, 0x4, 0xF},
  {0x6, 0x9, 0x9, 0x9, 0x6},
  {0x6, 0x9, 0x2, 0x4, 0xF},
  {0xF, 0x1, 0x2, 0x4, 0x4}
};

static uint8_t fwYearLevel() {
  if (fwYearAge == 0) return 0;
  if (fwYearAge < 18) return (uint8_t)(fwYearAge * 14);
  if (fwYearAge > FW_YEAR_LIFE - 22) return (uint8_t)((FW_YEAR_LIFE - fwYearAge) * 11);
  const uint8_t pulse = (uint8_t)(fwYearAge & 15);
  const uint8_t wave = pulse < 8 ? pulse : (uint8_t)(16 - pulse);
  return (uint8_t)(210 + wave * 5);
}

static bool fwYearPixel(int x, int y) {
  const int localY = y - fwYearY;
  if (localY < 0 || localY >= FW_YEAR_H) return false;
  const int row = FW_YEAR_H - 1 - localY;
  int cursor = fwYearX;
  for (int digit = 0; digit < 4; ++digit) {
    const int localX = x - cursor;
    if (localX >= 0 && localX < 4 && (kYearGlyph[digit][row] & (1 << (3 - localX)))) return true;
    cursor += 5;
  }
  return false;
}

static void fwDrawYear() {
  const uint8_t level = fwYearLevel();
  if (level == 0) return;
  const uint8_t red = (uint8_t)(level / 3);
  const uint8_t white = level;
  for (int y = fwYearY - 1; y <= fwYearY + FW_YEAR_H; ++y) {
    for (int x = fwYearX - 1; x <= fwYearX + FW_YEAR_W; ++x) {
      if (fwYearPixel(x, y)) {
        fwBlendCell(x, y, white, white, white);
        continue;
      }
      bool side = fwYearPixel(x - 1, y) || fwYearPixel(x + 1, y)
          || fwYearPixel(x, y - 1) || fwYearPixel(x, y + 1);
      bool corner = fwYearPixel(x - 1, y - 1) || fwYearPixel(x + 1, y - 1)
          || fwYearPixel(x - 1, y + 1) || fwYearPixel(x + 1, y + 1);
      if (side) fwBlendCell(x, y, red, 0, 0);
      else if (corner) fwBlendCell(x, y, (uint8_t)(red / 2), 0, 0);
    }
  }
}

static uint8_t fwBurstFade(const FireworkBurst &burst, int dist) {
  if (burst.age >= FW_BURST_LIFE) return 0;
  int fade = (255 * (FW_BURST_LIFE - burst.age)) / FW_BURST_LIFE;
  const int reachFixed = burst.reach * FW_SCALE;
  // The ring or spokes keep opening, and the larger shape fades as it grows.
  if (dist > reachFixed && dist > 0) fade = (fade * reachFixed) / dist;
  if (fade < 0) fade = 0;
  if (fade > 255) fade = 255;
  return (uint8_t)fade;
}

static void fwDrawBurst(const FireworkBurst &burst) {
  const int dist = (burst.reach * FW_SCALE * burst.age) / 12;
  const uint8_t fade = fwBurstFade(burst, dist);
  if (fade == 0 || dist <= 0) return;
  uint8_t r, g, b;
  fwHueRgb((uint8_t)(burst.hue + burst.age * 5), fade, r, g, b);
  if (burst.age < 6) fwSplat(burst.cx, burst.cy, 255, 255, 220);
  if (burst.spokes) {
    for (int spoke = 0; spoke < 8; ++spoke) {
      const int dir = spoke * 2;
      for (int step = FW_SCALE; step <= dist; step += FW_SCALE / 2) {
        const int16_t sx = (int16_t)(burst.cx + (kBurstDirX[dir] * step) / 16);
        const int16_t sy = (int16_t)(burst.cy + (kBurstDirY[dir] * step) / 16);
        fwSplat(sx, sy, r, g, b);
      }
    }
    return;
  }
  const int reachCells = (dist / FW_SCALE) + 2;
  const int cx = fwCell(burst.cx);
  const int cy = fwCell(burst.cy);
  for (int y = cy - reachCells; y <= cy + reachCells; ++y) {
    for (int x = cx - reachCells; x <= cx + reachCells; ++x) {
      const int radial = fwHypot(x * FW_SCALE - burst.cx, y * FW_SCALE - burst.cy);
      const int delta = radial > dist ? radial - dist : dist - radial;
      if (delta >= FW_SCALE + 4) continue;
      const int cover = (FW_SCALE + 4) - delta;
      fwBlendCell(x, y,
                  (uint8_t)((r * cover) / (FW_SCALE + 4)),
                  (uint8_t)((g * cover) / (FW_SCALE + 4)),
                  (uint8_t)((b * cover) / (FW_SCALE + 4)));
    }
  }
  for (int spark = 0; spark < FW_SPARKS; ++spark) {
    const int16_t sx = (int16_t)(burst.cx + (kBurstDirX[spark] * dist) / 16);
    const int16_t sy = (int16_t)(burst.cy + (kBurstDirY[spark] * dist) / 16);
    uint8_t sr, sg, sb;
    fwHueRgb((uint8_t)(burst.hue + spark * 14), fade, sr, sg, sb);
    fwSplat(sx, sy, sr, sg, sb);
  }
}

static void fireworkDraw() {
  fwClearFrame();
  fwDrawYear();
  for (int i = 0; i < FW_ROCKETS; ++i) {
    const FireworkRocket &rocket = fwRockets[i];
    if (!rocket.active) continue;
    uint8_t r, g, b;
    fwHueRgb(rocket.hue, 255, r, g, b);
    fwSplat(rocket.x, rocket.y, r, g, b);
    for (int step = 1; step <= 4; ++step) {
      const int16_t tx = (int16_t)(rocket.x - (rocket.x - rocket.prevX) * step);
      const int16_t ty = (int16_t)(rocket.y - (rocket.y - rocket.prevY) * step - step * 2);
      const uint8_t fade = (uint8_t)(180 - step * 36);
      fwSplat(tx, ty, (uint8_t)((r * fade) / 255), (uint8_t)((g * fade) / 255), (uint8_t)((b * fade) / 255));
    }
  }
  for (int i = 0; i < FW_BURSTS; ++i) {
    if (fwBursts[i].active) fwDrawBurst(fwBursts[i]);
  }
  fwFlushFrame();
}

#endif
