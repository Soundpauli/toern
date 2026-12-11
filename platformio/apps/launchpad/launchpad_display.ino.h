static FLASHMEM void drawLaunchpadOverlay() {
      if (launchpadGridViewActive()) {
        unsigned bx0 = 0, by0 = 0, bx1 = 0, by1 = 0;
        if (launchpadGetGridBorder(bx0, by0, bx1, by1)) {
          const CRGB blue = CRGB(0, 40, 255);
          if (bx1 > appMatrixWidth()) bx1 = appMatrixWidth();
          if (by1 > appMatrixHeight()) by1 = appMatrixHeight();
          if (bx0 < 1) bx0 = 1;
          if (by0 < 1) by0 = 1;
          for (unsigned x = bx0; x <= bx1; x++) {
            appSetPixel(x, by0, blue);
            appSetPixel(x, by1, blue);
          }
          for (unsigned y = by0; y <= by1; y++) {
            appSetPixel(bx0, y, blue);
            appSetPixel(bx1, y, blue);
          }
        }
      }

}
