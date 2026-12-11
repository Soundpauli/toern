#include "toern_app_api.h"
#include "toern_app_controller.h"

#if TOERN_APP_PONG
static bool pongEnabled=false;
#include "pong_engine.ino.h"
static Mode pongAppMode = {
  "PONG", {0,0,0,0}, {0,0,99,0}, {0,0,0,0}, {0,0,0x0096FF,0x0000FF}
};
static bool pongEntryHeld=true,pongTouches[5]={};
static int pongLastControl=0;
static int pongSpeed() { return constrain(1+(300-(int)pongUpdateInterval)*98/280,1,99); }
static void enterPongApp() {
  pongEntryHeld=true;
  resetPongGame();
  pongLastControl=pongEnabled?pongSpeed():0;
  appSetEncoder(2,pongLastControl);
  for(int pad=0;pad<5;++pad)pongTouches[pad]=appReadTouch(pad);
}
static void syncPongApp() {
  const int value=appGetEncoder(2);
  if(value==pongLastControl)return;
  pongLastControl=value;pongEnabled=value>0;
  if(pongEnabled)pongUpdateInterval=(uint16_t)(300.0f-(value-1)*280.0f/98.0f);
}
static FLASHMEM void drawPongApp() {
  static elapsedMillis frame;
  if(frame<33)return;
  frame=0;syncPongApp();appClearLeds();
  appDrawText("PONG",2,10,UI_CYAN);
  char value[8];
  if(pongEnabled)snprintf(value,sizeof(value),"%02d",pongLastControl);
  else snprintf(value,sizeof(value),"OFF");
  appDrawText(value,2,3,pongEnabled?UI_CYAN:UI_RED);
  appDrawIndicator('L',pongEnabled?'B':'R',3);
  appDrawIndicator('L','X',4);appShowLeds();
}
static void pongAppButtons(const uint8_t states[4]) {
  if(pongEntryHeld) {
    bool held=false;
    for(int enc=0;enc<4;++enc)held|=appButtonHeld(enc)||states[enc]!=0;
    if(!held)pongEntryHeld=false;
    return;
  }
  if(states[2]==1) {
    appSetEncoder(2,pongEnabled?0:pongSpeed());syncPongApp();
  } else if(states[3]==1||states[3]==2)appExitToApps();
}
static void pongAppTouches() {
  for(int pad=0;pad<5;++pad) {
    const bool held=appReadTouch(pad),tap=held&&!pongTouches[pad];
    pongTouches[pad]=held;appSyncTouch(pad,held);
    if(tap&&pad==0){appExitToApps();return;}
  }
}
static bool pongOnGrid() {
  return pongEnabled&&appInPatternEditor()&&!appControllerIsSingleMode();
}
static void pongEditorLoop() { if(pongOnGrid())updatePongBall();else resetPongGame(); }
static void pongEditorDraw() { if(pongOnGrid())drawPongBall(); }
static ToernApp pongApp = {
  "PONG","PONG",UI_CYAN,&pongAppMode,
  APP_FLAG_SHOW_IN_APPS_MENU|APP_FLAG_OWN_TOUCH_PADS,
  nullptr,nullptr,enterPongApp,nullptr,nullptr,drawPongApp,pongAppButtons,
  nullptr,pongAppTouches,nullptr,nullptr,pongEditorLoop,pongEditorDraw
};

static void savePongPreferences(uint8_t *b){b[0]=pongEnabled;b[1]=pongUpdateInterval&255;b[2]=pongUpdateInterval>>8;}
static void loadPongPreferences(const uint8_t *b){
  const unsigned interval=b?unsigned(b[1])|(unsigned(b[2])<<8):70;
  pongEnabled=b&&b[0]==1;pongUpdateInterval=interval>=20&&interval<=300?interval:70;
  pongLastControl=pongEnabled?pongSpeed():0;resetPongGame();
}
static void readyPongPreferences(){if(toernActiveApp()==&pongApp)enterPongApp();}
TOERN_APP_PREFERENCES(pongApp,1,3,savePongPreferences,loadPongPreferences,readyPongPreferences,nullptr);

TOERN_REGISTER_APP(pongApp);
#endif
