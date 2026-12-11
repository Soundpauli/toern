// App-owned instrument artwork and animation.
FLASHMEM static void drawTouchyCatFrame(unsigned long now, CRGB tint) {
  const int phase = (now / 250) % 4;
  const int x0 = (int)lroundf(appMatrixWidth() - 20 - (appMatrixWidth() / 5) * (1.0f - cosf(now * PI / 3000.0f)) * .5f);
  const int top = (int)lroundf(14.0f + .65f * sinf(now * PI / 1800.0f));
  // Reference sprite, mirrored to face right: 21 wide by 11 high.
  static const char *sprite[11] = {
    "     BBBBBBBBBBBB    ",
    "    BCCCCCCCCCCCCB   ",
    "    BCEEFEEFDEEECB D ",
    "OO  BCEFEFEDGDFECBDGD",
    "OLO BCEEEEEDGGDDDDGGD",
    " OLOBCEEEEEDGGGGGGGGD",
    "  OLBCEEFEEDGKJGGKJGD",
    "  OOBCFEEEEDEJJGGJJED",
    "   DBCCCCCCCDGGGGGGD ",
    "    OLOBOLOBOLODOLO  ",
    "    OLL LLO OLL LLO  "
  };
  static const CRGB rainbow[6] = {
    CRGB(215,2,29), CRGB(255,144,36), CRGB(255,255,0),
    CRGB(65,255,76), CRGB(0,191,255), CRGB(212,38,255)
  };
  char animated[11][21];
  for (int y=0; y<11; y++) memcpy(animated[y], sprite[y], 21);
  // Tail root stays attached; only the bend changes through up/level/down/level.
  static const char *tails[3][5] = {
    {"OO  ","OLO "," OLO","  OL","  OO"},
    {"    ","OO  ","OLLO"," OLL","  OO"},
    {"    ","    "," OOO","OLLL","OOOO"}
  };
  static const uint8_t tailPose[4] = {0,1,2,1};
  for (int y=0; y<5; y++) memcpy(animated[y+3], tails[tailPose[phase]][y], 4);
  static const char *toes[4] = {"OLL","OLO","LLO","OLO"};
  for (int leg=0; leg<4; leg++) {
    const int x=4+leg*4;
    memcpy(animated[9]+x, "OLO", 3);
    memcpy(animated[10]+x, toes[(phase+(leg%2)*2)%4], 3);
  }
  for (int x = 1; x <= appMatrixWidth(); x++) {
    const int wave = (int)lroundf(.65f * sinf(x * .6f - now * PI / 600.0f));
    for (int y = 1; y <= 16; y++) {
      CRGB color = CRGB::Black;
      const int row = top - 4 + wave - y;
      if (x < x0 + 5 && row >= 0 && row < 6) color = rainbow[row];
      const int sx = x - x0, sy = top - y;
      if (sx >= 0 && sx < 21 && sy >= 0 && sy < 11) {
        switch (animated[sy][sx]) {
          case 'B': color = CRGB(72,30,5); break;
          case 'C': color = CRGB(170,86,22); break;
          case 'D': case 'J': color = CRGB::Black; break;
          case 'E': color = tint; break;
          case 'F': color = CRGB(255,4,94); break;
          case 'G': color = CRGB(48,48,56); break;
          case 'L': color = CRGB(112,112,124); break;
          case 'O': color = CRGB(28,28,36); break;
          case 'K': color = CRGB(200,195,170); break;
        }
      }
      appSetPixel(x, y, CRGB(color.r / 2, color.g / 2, color.b / 2));
    }
  }
}
