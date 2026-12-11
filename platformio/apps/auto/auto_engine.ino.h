// MENU > APPS > AUTO: true continuation and variation engine.
// Clones and evolves the user's base pages (baseStart..baseEnd) across a 4-page musical arc
// (Groove A' -> Response B -> Lift/Development -> Turnaround/Fill) so every voice keeps its
// tuned rows, MIDI pitches, and core pocket while developing naturally.
FLASHMEM void generateSong() {

  int pageLimit = companionEffectivePages();
  int baseStart = constrain(aiBaseStartPage, 1, pageLimit);
  int baseEnd = constrain(aiBaseEndPage, baseStart, pageLimit);
  int outputStart = baseEnd + 1;
  int outputEnd = min(pageLimit, outputStart + max(1, aiTargetPage) - 1);
  if (outputStart > pageLimit) {
    appExitToDraw();
    return;
  }

  static const uint8_t generationOrder[] PROGMEM = {1, 2, 3, 4, 5, 6, 11, 13, 14, 7, 8};
  bool channelsUsed[16] = {};
  bool channelOnPage[17][16] = {};
  bool baseEmpty = true;

  for (int page = baseStart; page <= baseEnd; page++) {
    unsigned int start = (unsigned int)(page - 1) * appPatternWidth() + 1;
    unsigned int end = min((unsigned int)APP_PATTERN_STEPS + 1u, start + appPatternWidth());
    for (unsigned int c = start; c < end; c++) {
      for (int row = 1; row <= 16; row++) {
        uint8_t ch = appPattern().grid[c][row].channel;
        if (ch < 16 && companionChannelSupported(ch)) {
          channelsUsed[ch] = true;
          channelOnPage[page][ch] = true;
          baseEmpty = false;
        }
      }
    }
  }

  appProtectPatternEdit(true);

  // If the base range is completely empty, synthesize a cohesive starter groove on baseStart
  // first so baseStart..outputEnd form one continuous track.
  if (baseEmpty) {
    int starterSeed = random(1, 255);
    clearCompanionPage(baseStart);
    for (uint8_t ch : generationOrder) {
      channelsUsed[ch] = true;
      channelOnPage[baseStart][ch] = true;
      CompanionContext ctx = analyzeCompanionContext(baseStart, baseStart, baseStart, ch);
      CompanionHarmony harm = companionMakeHarmony(ctx, starterSeed);
      CompanionGroove groove = companionMakeGroove(ctx, baseStart, starterSeed);
      generateCompanionChannelPage(baseStart, ch, ctx, harm, groove, starterSeed);
    }
  }

  int baseLen = max(1, baseEnd - baseStart + 1);
  int sessionSeed = random(1, 255);

  for (int page = outputStart; page <= outputEnd; page++) {
    clearCompanionPage(page);
    int relIdx = page - outputStart;
    int srcPage = baseStart + (relIdx % baseLen);
    bool isFinalPage = (page == outputEnd);
    int arcRole = isFinalPage && (outputEnd > outputStart) ? 3 : (relIdx % 4);
    int pageSeed = sessionSeed + page * 37 + relIdx * 19;

    // PMOD: carry the source page's mute map onto the generated page so muted
    // voices stay silent when the continuation plays.
    if (appPageMutesEnabled()) {
      appCopyPageMutes(srcPage, page);
    }

    // Analyze source page context & harmony so variations lock to the exact key and bar roots
    CompanionContext pageContext = analyzeCompanionContext(baseStart, baseEnd, srcPage, 0);
    CompanionHarmony pageHarm = companionMakeHarmony(pageContext, pageSeed);
    CompanionGroove pageGroove = companionMakeGroove(pageContext, page, pageSeed);

    for (uint8_t ch : generationOrder) {
      if (!channelsUsed[ch]) continue;
      CompanionContext chCtx = analyzeCompanionContext(baseStart, page, srcPage, ch);

      if (channelOnPage[srcPage][ch]) {
        evolveCompanionChannelFromBase(srcPage, page, ch, arcRole, isFinalPage,
                                       chCtx, pageHarm, pageSeed);
      } else {
        // Voice exists in the base range, just not on srcPage: find any base page that has it,
        // or synthesize a companion part during Lift/Turnaround pages.
        int fallbackSrc = 0;
        for (int bp = baseStart; bp <= baseEnd; bp++) {
          if (channelOnPage[bp][ch]) {
            fallbackSrc = bp;
            break;
          }
        }
        if (fallbackSrc > 0 && (arcRole >= 1)) {
          evolveCompanionChannelFromBase(fallbackSrc, page, ch, arcRole, isFinalPage,
                                         chCtx, pageHarm, pageSeed);
        } else if (fallbackSrc == 0) {
          generateCompanionChannelPage(page, ch, chCtx, pageHarm, pageGroove, pageSeed);
        }
      }
    }
  }

  appProtectPatternEdit(false);
  appUpdatePatternLength();

  appExitToDraw();
}
