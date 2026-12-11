#pragma once
#include "toern_app_controller.h"
void launchpadHostBegin();
void launchpadHostService();
void launchpadNoteFlash(unsigned ch);
void launchpadNotifyPageCopied(uint8_t sourceSlot,unsigned sourcePage,uint8_t targetSlot,unsigned targetPage);
void launchpadNotifyStateChanged();
bool launchpadKeysViewActive();
bool launchpadGridViewActive();
bool launchpadGetGridBorder(unsigned &localX0, unsigned &y0, unsigned &localX1, unsigned &y1);
