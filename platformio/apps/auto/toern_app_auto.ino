#include "toern_app_api.h"
// AUTO owns its base-range selection, page preview and continuation engine.
#if TOERN_APP_AUTO
#include "toern_app_generation.h"
static int aiTargetPage=6,aiBaseStartPage=1,aiBaseEndPage=1;
static Mode autoMode = { "AUTOGEN", {1,1,1,0}, {16,16,16,0}, {6,1,1,0},
  {0x00FF00,0xFFFF00,0xFFFFFF,0x0000FF} };
static bool autoEntryHeld=true,autoTouches[5]={};
#include "auto_engine.ino.h"

static void enterAutoSettings() {
  autoEntryHeld=true;
  const int pages=companionEffectivePages();
  aiBaseStartPage=constrain(aiBaseStartPage,1,pages);
  aiBaseEndPage=constrain(aiBaseEndPage,aiBaseStartPage,pages);
  appSetEncoderRange(0,1,pages,aiTargetPage);
  appSetEncoderRange(1,1,pages,aiBaseStartPage);
  appSetEncoderRange(2,1,pages,aiBaseEndPage);
  for(int pad=0;pad<5;++pad)autoTouches[pad]=appReadTouch(pad);
}
static void syncAutoSettings() {
  aiTargetPage=appGetEncoder(0);
  if(appGetEncoder(1)!=aiBaseStartPage) {
    aiBaseStartPage=appGetEncoder(1);
    if(aiBaseEndPage<aiBaseStartPage){aiBaseEndPage=aiBaseStartPage;appSetEncoder(2,aiBaseEndPage);}
  }
  if(appGetEncoder(2)!=aiBaseEndPage) {
    aiBaseEndPage=appGetEncoder(2);
    if(aiBaseStartPage>aiBaseEndPage){aiBaseStartPage=aiBaseEndPage;appSetEncoder(1,aiBaseStartPage);}
  }
}
static FLASHMEM void drawAutoSettings() {
  static elapsedMillis frame;
  if(frame<33)return;
  frame=0;
  syncAutoSettings();appClearLeds();appDrawText("AUTOGEN",2,10,UI_ORANGE);
  const int pages=companionEffectivePages();
  for(int page=1;page<=pages;++page)
    appSetPixel(page,8,page>=aiBaseStartPage&&page<=aiBaseEndPage?UI_ORANGE:
      page>aiBaseEndPage&&page<=aiBaseEndPage+aiTargetPage?UI_GREEN:CRGB::Black);
  char value[12];snprintf(value,sizeof(value),"+%d",aiTargetPage);appDrawText(value,2,3,UI_GREEN);
  appDrawIndicator('L','G',1);appDrawIndicator('L','Y',2);
  appDrawIndicator('L','W',3);appDrawIndicator('L','X',4);appShowLeds();
}
static FLASHMEM void handleAutoButtons(const uint8_t states[4]) {
  if(autoEntryHeld){bool held=false;for(int i=0;i<4;++i)held|=appButtonHeld(i)||states[i]!=0;if(!held)autoEntryHeld=false;return;}
  if(states[0]==1&&!appButtonWas(0,1)) {
    syncAutoSettings();appStopPerformance();
    if(aiBaseEndPage>=companionEffectivePages()){appShowFailure();return;}
    generateSong();
  } else if(states[3]==1&&!appButtonWas(3,1))appExitToApps();
}
static void checkAutoTouches() {
  for(int pad=0;pad<5;++pad){const bool held=appReadTouch(pad),tap=held&&!autoTouches[pad];autoTouches[pad]=held;appSyncTouch(pad,held);if(tap&&pad==0){appExitToApps();return;}}
}
ToernApp autoApp = {
  "AUTO","AUTOGEN",CRGB(255,165,0),&autoMode,APP_FLAG_SHOW_IN_APPS_MENU|APP_FLAG_OWN_TOUCH_PADS,
  nullptr,nullptr,enterAutoSettings,nullptr,nullptr,drawAutoSettings,handleAutoButtons,
  nullptr,checkAutoTouches,nullptr,nullptr
};

static void saveAutoPreferences(uint8_t *b){b[0]=aiTargetPage;b[1]=aiBaseStartPage;b[2]=aiBaseEndPage;}
static void loadAutoPreferences(const uint8_t *b){
  aiTargetPage=b&&b[0]>=1&&b[0]<=16?b[0]:6;
  aiBaseStartPage=b&&b[1]>=1&&b[1]<=16?b[1]:1;
  aiBaseEndPage=b&&b[2]>=aiBaseStartPage&&b[2]<=16?b[2]:aiBaseStartPage;
}
static void readyAutoPreferences(){if(toernActiveApp()==&autoApp)enterAutoSettings();}
TOERN_APP_PREFERENCES(autoApp,1,3,saveAutoPreferences,loadAutoPreferences,readyAutoPreferences,nullptr);

TOERN_REGISTER_APP(autoApp);
#endif
