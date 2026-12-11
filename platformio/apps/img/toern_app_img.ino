#include "toern_app_api.h"

#if TOERN_APP_IMG
static Mode imageAppMode = {
  "PAINT", {0,0,0,0}, {0,0,1,0}, {0,0,0,0}, {0,0,0xFF0000,0x0000FF}
};
static bool imageEntryHeld = true, imageTouches[5] = {};
static void enterImageApp() {
  imageEntryHeld = true;
  appSetEncoder(2, appImageModeEnabled() ? 1 : 0);
  for (int pad=0;pad<5;++pad) imageTouches[pad]=appReadTouch(pad);
}
static void syncImageApp() {
  const bool enabled = appGetEncoder(2) != 0;
  if (enabled != appImageModeEnabled()) appSetImageMode(enabled);
}
static FLASHMEM void drawImageApp() {
  static elapsedMillis frame;
  if (frame < 33) return;
  frame=0; syncImageApp(); appClearLeds();
  const bool enabled=appImageModeEnabled();
  appDrawText("PAINT",2,10,UI_CYAN);
  appDrawText(enabled?"ON":"OFF",2,3,enabled?UI_GREEN:UI_RED);
  appDrawIndicator('L',enabled?'G':'R',3);
  appDrawIndicator('L','X',4); appShowLeds();
}
static void imageAppButtons(const uint8_t states[4]) {
  if (imageEntryHeld) {
    bool held=false;
    for (int enc=0;enc<4;++enc) held |= appButtonHeld(enc)||states[enc]!=0;
    if (!held) imageEntryHeld=false;
    return;
  }
  if (states[2]==1) {
    appSetEncoder(2,appImageModeEnabled()?0:1); syncImageApp();
  } else if (states[3]==1 || states[3]==2) appExitToApps();
}
static void imageAppTouches() {
  for(int pad=0;pad<5;++pad) {
    const bool held=appReadTouch(pad),tap=held&&!imageTouches[pad];
    imageTouches[pad]=held; appSyncTouch(pad,held);
    if(tap&&pad==0){appExitToApps();return;}
  }
}
static ToernApp imageApp = {
  "IMG","PAINT",UI_CYAN,&imageAppMode,
  APP_FLAG_SHOW_IN_APPS_MENU|APP_FLAG_OWN_TOUCH_PADS,
  nullptr,nullptr,enterImageApp,nullptr,nullptr,drawImageApp,imageAppButtons,
  nullptr,imageAppTouches,nullptr,nullptr
};
TOERN_REGISTER_APP(imageApp);
#endif
