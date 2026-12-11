#include "toern_app_api.h"
// Launchpad owns its hardware mapping, setup screen and device grid overlay.
#if TOERN_APP_LAUNCHPAD
#include "toern_launchpad.h"
#include "launchpad_display.ino.h"
static bool g_launchpadAppEnabled=true,launchpadEntryHeld=true;
static bool launchpadTouches[5]={};
static Mode launchpadMode={"LPAD",{0,0,0,0},{0,0,0,0},{0,0,0,0},
  {0x00FF00,0x000000,0x000000,0xFFFFFF}};
static void launchpadAppBackgroundTick(){if(g_launchpadAppEnabled)launchpadHostService();}
static void launchpadAppEnter(){
  launchpadEntryHeld=true;
  for(int pad=0;pad<5;++pad)launchpadTouches[pad]=appReadTouch(pad);
}
static void launchpadAppDraw(){
  static elapsedMillis frame;
  if(frame<33)return;
  frame=0;
  appClearLeds();appDrawText("LPAD",2,10,UI_GREEN);
  appDrawText(g_launchpadAppEnabled?"ON":"OFF",2,3,g_launchpadAppEnabled?UI_GREEN:UI_RED);
  appDrawIndicator('L',g_launchpadAppEnabled?'G':'R',1);
  appDrawIndicator('L','W',4);appShowLeds();
}
static void launchpadAppButtons(const uint8_t states[4]){
  if(launchpadEntryHeld){bool held=false;for(int i=0;i<4;++i)held|=appButtonHeld(i)||states[i]!=0;if(!held)launchpadEntryHeld=false;return;}
  if(states[0]==1&&!appButtonWas(0,1))g_launchpadAppEnabled=!g_launchpadAppEnabled;
  else if(states[3]==1&&!appButtonWas(3,1))appExitToApps();
}
static void launchpadAppTouches(){
  for(int pad=0;pad<5;++pad){const bool held=appReadTouch(pad),tap=held&&!launchpadTouches[pad];launchpadTouches[pad]=held;appSyncTouch(pad,held);if(tap&&pad==0){appExitToApps();return;}}
}
static void launchpadDrawOverlay(){if(g_launchpadAppEnabled)drawLaunchpadOverlay();}
static const ToernController launchpadController={launchpadHostBegin,launchpadNoteFlash,
  launchpadNotifyStateChanged,launchpadNotifyPageCopied,launchpadKeysViewActive,launchpadDrawOverlay};
static struct LaunchpadControllerRegistration {
  LaunchpadControllerRegistration(){appRegisterController(&launchpadController);}
} launchpadControllerRegistration;
ToernApp launchpadApp={
  "LPAD","LPAD",CRGB(0,220,120),&launchpadMode,
  APP_FLAG_BACKGROUND_SERVICE|APP_FLAG_SHOW_IN_APPS_MENU|APP_FLAG_OWN_TOUCH_PADS,
  nullptr,nullptr,launchpadAppEnter,nullptr,nullptr,launchpadAppDraw,launchpadAppButtons,
  nullptr,launchpadAppTouches,nullptr,launchpadAppBackgroundTick
};

static void saveLaunchpadPreferences(uint8_t *b){b[0]=g_launchpadAppEnabled;}
static void loadLaunchpadPreferences(const uint8_t *b){g_launchpadAppEnabled=!b||b[0]!=0;}
TOERN_APP_PREFERENCES(launchpadApp,1,1,saveLaunchpadPreferences,loadLaunchpadPreferences,nullptr,nullptr);

TOERN_REGISTER_APP(launchpadApp);
#endif
