#include "toern_app_api.h"

#if TOERN_APP_FIRE
static uint8_t fireVoice=0,fireLevel=8,fireSize=1,fireGravity=0,fireColor=8,fireFocus=0,fireView=2;
static const uint8_t fireChoices[]={0,15,1,2,3,4,5,6,7,8,11,13,14};
static bool fireSettingsReady=false,fireControlsDirty=false,fireEntryHeld=true,fireTouches[5]={};
static Mode fireAppMode={"FIRE",{1,1,0,0},{4,25,12,0},{1,8,0,0},
  {0xFFA500,0xFFA500,0xFF0000,0x0000FF}};
#include "fire_engine.ino.h"

static uint8_t firePreference(unsigned offset,unsigned low,unsigned high,uint8_t fallback) {
  uint8_t value=appReadSettingsByte(offset);
  if(value<low||value>high){value=fallback;appWriteSettingsByte(offset,value);}
  return value;
}
static void loadFireSettings() {
  fireVoice=appReadSettingsByte(43);
  bool valid=false;
  for(uint8_t voice:fireChoices)valid|=voice==fireVoice;
  if(!valid){fireVoice=0;appWriteSettingsByte(43,0);}
  fireLevel=firePreference(44,1,25,8);fireSize=firePreference(45,1,4,1);
  fireGravity=firePreference(46,0,8,0);fireColor=firePreference(47,0,8,8);
  fireSettingsReady=true;fireControlsDirty=true;fireClear();fireSeenCol=0;fireSeenPage=0;
}
static void syncFireFocus() {
  unsigned value=0;
  if(fireFocus==1)value=fireGravity;
  else if(fireFocus==2)value=fireColor;
  else for(unsigned i=0;i<sizeof(fireChoices);++i)if(fireChoices[i]==fireVoice)value=i;
  appSetEncoderRange(2,0,fireFocus?8:12,value);
}
static void enterFireApp() {
  if(!fireSettingsReady)loadFireSettings();
  fireFocus=0;fireView=2;fireEntryHeld=true;
  appSetEncoder(0,fireSize);appSetEncoder(1,fireLevel);syncFireFocus();
  fireControlsDirty=false;
  for(int pad=0;pad<5;++pad)fireTouches[pad]=appReadTouch(pad);
}
static void syncFireControls() {
  if(fireControlsDirty){appSetEncoder(0,fireSize);appSetEncoder(1,fireLevel);syncFireFocus();fireControlsDirty=false;}
  const uint8_t size=appGetEncoder(0),level=appGetEncoder(1),value=appGetEncoder(2);
  if(size!=fireSize){fireSize=size;fireView=0;appWriteSettingsByte(45,size);}
  if(level!=fireLevel){fireLevel=level;fireView=1;appWriteSettingsByte(44,level);}
  if(fireFocus==1){if(value!=fireGravity){fireGravity=value;fireView=2;appWriteSettingsByte(46,value);}}
  else if(fireFocus==2){if(value!=fireColor){fireColor=value;fireView=2;appWriteSettingsByte(47,value);}}
  else if(value<sizeof(fireChoices)&&fireChoices[value]!=fireVoice){fireVoice=fireChoices[value];fireView=2;appWriteSettingsByte(43,fireVoice);}
}
#include "fire_display.ino.h"
static void fireAppButtons(const uint8_t states[4]) {
  if(fireEntryHeld){bool held=false;for(int enc=0;enc<4;++enc)held|=appButtonHeld(enc)||states[enc]!=0;if(!held)fireEntryHeld=false;return;}
  syncFireControls();
  if(states[2]==1){fireFocus=(fireFocus+1)%3;fireView=2;syncFireFocus();}
  else if(states[3]==1||states[3]==2)appExitToDraw();
}
static void fireAppTouches() {
  for(int pad=0;pad<5;++pad){const bool held=appReadTouch(pad),tap=held&&!fireTouches[pad];fireTouches[pad]=held;appSyncTouch(pad,held);if(tap&&pad==0){syncFireControls();appExitToDraw();return;}}
}
static void fireEditorLoop() {
  if(!fireSettingsReady)loadFireSettings();
  if(!appIsPlaying()||!appInPatternEditor()){fireClear();fireSeenCol=0;fireSeenPage=0;}
}
static void firePlayheadDraw(unsigned column,unsigned page,const ToernPlayheadHit *hits,uint8_t count) {
  if(!fireSettingsReady)loadFireSettings();
  if(!column||!fireVoice||!fireLevel){fireClear();fireSeenCol=0;fireSeenPage=0;return;}
  if(column!=fireSeenCol||page!=fireSeenPage) {
    fireSeenCol=column;fireSeenPage=page;
    ToernPlayheadHit selected[15];uint8_t size=0;
    for(unsigned i=0;i<count&&size<15;++i)if(fireVoice==15||fireVoice==hits[i].voice)selected[size++]=hits[i];
    if(size)fireSpawnColumn(selected,size);
  }
  fireDraw(column);
}
static ToernApp fireApp={
  "FIRE","FIRE",UI_ORANGE,&fireAppMode,
  APP_FLAG_SHOW_IN_APPS_MENU|APP_FLAG_OWN_TOUCH_PADS|APP_FLAG_KEEP_PERFORMANCE,
  nullptr,nullptr,enterFireApp,nullptr,nullptr,drawFireApp,fireAppButtons,
  nullptr,fireAppTouches,nullptr,nullptr,fireEditorLoop,nullptr,firePlayheadDraw,loadFireSettings
};
TOERN_REGISTER_APP(fireApp);
#endif
