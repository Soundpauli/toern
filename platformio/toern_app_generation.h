#pragma once
#include "src/toern_build_types.h"

// Shared pattern operations: analyze harmony/groove, place notes and evolve pages.
// These act on the framework note grid (or a scoped RAM grid supplied by an app).
FLASHMEM bool companionChannelSupported(uint8_t channel);
FLASHMEM int companionEffectivePages();
FLASHMEM int companionPitchClassForRow(uint8_t channel, int row);
FLASHMEM CompanionContext analyzeCompanionContext(int firstPage, int lastSourcePage,
                                                int focusPage, uint8_t excludeChannel);
FLASHMEM void clearCompanionPage(int page);
FLASHMEM CompanionHarmony companionMakeHarmony(const CompanionContext &ctx, int variation);
FLASHMEM CompanionGroove companionMakeGroove(const CompanionContext &ctx,
                                           int page, int variation);
FLASHMEM void generateCompanionChannelPage(int page, uint8_t channel,
                                         const CompanionContext &ctx,
                                         const CompanionHarmony &harm,
                                         const CompanionGroove &groove,
                                         int variation);
FLASHMEM bool companionPlaceCellLimited(unsigned int step, int preferredRow,
                                      uint8_t channel, int velocity,
                                      uint8_t probability, uint8_t condition,
                                      uint8_t midiPitch);
FLASHMEM void evolveCompanionChannelFromBase(int srcPage, int dstPage, uint8_t channel,
                                           int arcRole, bool isFinalPage,
                                           const CompanionContext &ctx,
                                           const CompanionHarmony &harm,
                                           int variation);
