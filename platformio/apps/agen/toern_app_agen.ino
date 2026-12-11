#include "toern_app_api.h"
#include "src/toern_audio_runtime.h"
// AGEN owns its engine, settings screen, assignments and sequencer overlays.
#if TOERN_APP_AGEN
#include "toern_app_generation.h"
#include "toern_app_performance.h"

bool autogenActive();
bool autogenViewingPerformance();
void autogenToggleView();
unsigned autogenRoleChannel(unsigned channel);
bool autogenAssignmentAutomatic(unsigned channel);
unsigned autogenMotifPage();
unsigned autogenControlVolume(int channel);
void autogenManualVolume(int channel, unsigned volume);
void stopAutogen();
bool toggleAutogen();

#include "agen_engine.ino.h"
#include "agen_display.ino.h"

static Mode agenMode = { "AGENT", {0,0,0,0}, {6,3,4,0}, {0,1,1,0},
  {0xFFFFFF,0xFFAA00,0xFFFFFF,0x00FF00} };
static bool agenEntryHeld = true;
static bool agenRestoreArmed=false;
static void serviceAgenApp(){
  const ToernApp *foreground=toernActiveApp();
  const bool compatible=!foreground||(foreground->flags&APP_FLAG_KEEP_PERFORMANCE);
  if(agenRestoreArmed&&!autogenActive()&&compatible&&appIsPlaying()&&appCanPerform()){
    if(!toggleAutogen())agenRestoreArmed=false;
  }
  serviceAutogen();
}
static bool agenTouches[5] = {};

static void enterAgenSettings() {
  agenEntryHeld = true;
  for (int pad=0;pad<5;++pad) agenTouches[pad]=appReadTouch(pad);
  if (autogenAssignmentView) {
    appSetEncoderRange(0,0,toern_autogen_roles::channelCount-1,autogenAssignmentIndex);
    appSetEncoderRange(1,0,toern_autogen_roles::kindCount-1,
      autogenAssignmentKind(toern_autogen_roles::channels[autogenAssignmentIndex]));
    appSetEncoderRange(2,0,0,0);
  } else {
    appSetEncoderRange(0,0,6,autogenScaleChoice());
    appSetEncoderRange(1,0,3,autogenDensity());
    appSetEncoderRange(2,0,4,autogenMotion());
  }
  appSetEncoderRange(3,0,0,0);
}

static FLASHMEM void drawAgenSettings() {
  static elapsedMillis frame;
  if(frame<33)return;
  frame=0;
  appClearLeds();
  if (autogenAssignmentView) {
    const unsigned selected=appGetEncoder(0);
    if (selected!=autogenAssignmentIndex) {
      autogenAssignmentIndex=selected;
      appSetEncoder(1,autogenAssignmentKind(toern_autogen_roles::channels[selected]));
    }
    const unsigned ch=toern_autogen_roles::channels[selected];
    if ((unsigned)appGetEncoder(1)!=autogenAssignmentKind(ch)) setAutogenAssignment(ch,appGetEncoder(1));
    char title[8];snprintf(title,sizeof(title),ch?"CH%u":"ALL",ch);
    appDrawText(title,2,10,UI_WHITE);
    appDrawText(autogenAssignmentLabel(ch),2,3,ch?appVoiceColor(ch):UI_WHITE);
  } else {
    if (appGetEncoder(0)!=autogenScaleChoice()) {setAutogenScaleChoice(appGetEncoder(0));autogenMenuFocus=0;}
    if (appGetEncoder(1)!=autogenDensity()) {setAutogenDensity(appGetEncoder(1));autogenMenuFocus=1;}
    if (appGetEncoder(2)!=autogenMotion()) {setAutogenMotion(appGetEncoder(2));autogenMenuFocus=2;}
    static const char *const motionNames[]={"HOLD","SOFT","LONG","LIVE","DEEP"};
    static const char *const scaleNames[]={"AUTO","MAJ","MIN","HRM","DOR","PEN","BLU"};
    static const char *const densityNames[]={"LOW","MED","HIGH","MAX"};
    static const CRGB motionColors[]={UI_DIM_RED,UI_GREEN,UI_CYAN,UI_YELLOW,UI_BLUE};
    const int focus=autogenMenuFocus;
    appDrawText(focus==0?"SCAL":focus==1?"DENS":"MOVE",2,10,UI_WHITE);
    appDrawText(focus==0?scaleNames[autogenScaleChoice()]:focus==1?densityNames[autogenDensity()]:motionNames[autogenMotion()],
      2,3,focus==0?UI_WHITE:focus==1?UI_ORANGE:motionColors[autogenMotion()]);
  }
  appDrawIndicator('L','W',1);
  appDrawIndicator('L','Y',2);
  appDrawIndicator('L','W',3);
  appDrawIndicator('L',(autogenActive()||agenRestoreArmed)?'G':'R',4);
  appShowLeds();
}

static FLASHMEM void handleAgenButtons(const uint8_t states[4]) {
  if (agenEntryHeld) {
    bool held=false;for(int i=0;i<4;++i)held|=appButtonHeld(i)||states[i]!=0;
    if(!held)agenEntryHeld=false;
    return;
  }
  if (states[2]==1 && !appButtonWas(2,1)) {
    autogenAssignmentView=!autogenAssignmentView;
    enterAgenSettings();
  } else if (states[3]==1 && !appButtonWas(3,1)) {
    if(autogenActive()||agenRestoreArmed){agenRestoreArmed=false;if(autogenActive())toggleAutogen();}
    else agenRestoreArmed=toggleAutogen();
  } else if (states[0]==1 && !appButtonWas(0,1)) appExitToApps();
}

static void checkAgenTouches() {
  for (int pad=0;pad<5;++pad) {
    const bool held=appReadTouch(pad),tap=held&&!agenTouches[pad];
    agenTouches[pad]=held;appSyncTouch(pad,held);
    if(tap&&pad==0){appExitToApps();return;}
  }
}

static uint8_t agenGenerationRole(uint8_t channel) {
  if(!autogenAssignmentContext())return channel;
  const unsigned role=autogenRoleChannel(channel);
  return role==11&&!autogenAssignmentAutomatic(channel)?13:role;
}

static const ToernPerformance agenPerformance = {
  autogenActive, autogenViewingPerformance, autogenToggleView,
  autogenPlaybackGrid, autogenEditableGrid, autogenPage, autogenRecordStep,
  autogenFocusMotif, autogenClearMotif, autogenControlVolume, autogenManualVolume,
  autogenMuted, autogenSetMute, autogenPrepareStep, autogenAdvanceStep, stopAutogen,
  autogenStatusVisible, drawAutogenStatus, drawAutogenPages,
#if TOERN_REMOTE_CONTROL
  remotePrintAutogenState,
#else
  nullptr,
#endif
  agenGenerationRole
};
static struct AgenPerformanceRegistration {
  AgenPerformanceRegistration() { appRegisterPerformance(&agenPerformance); }
} agenPerformanceRegistration;

ToernApp agenApp = {
  "AGEN", "AGENT", CRGB(64,255,160), &agenMode,
  APP_FLAG_SHOW_IN_APPS_MENU | APP_FLAG_OWN_TOUCH_PADS | APP_FLAG_BACKGROUND_SERVICE | APP_FLAG_KEEP_PERFORMANCE,
  nullptr, nullptr, enterAgenSettings, nullptr, nullptr, drawAgenSettings,
  handleAgenButtons, nullptr, checkAgenTouches, nullptr, serviceAgenApp
};

static void saveAgenPreferences(uint8_t *b){
  b[0]=autogenScaleChoice();b[1]=autogenDensity();b[2]=autogenMotion();
  memcpy(b+3,autogenAssignments.choices,16);b[19]=autogenActive()||agenRestoreArmed;
}
static void loadAgenPreferences(const uint8_t *b){
  autogenScaleLevel=b&&b[0]<=6?b[0]:0;autogenDensityLevel=b&&b[1]<=3?b[1]:1;
  autogenMotionLevel=b&&b[2]<=4?b[2]:1;
  for(unsigned i=0;i<16;++i)autogenAssignments.choices[i]=b&&(b[i+3]==255||b[i+3]<toern_autogen_roles::kindCount)?b[i+3]:255;
  agenRestoreArmed=b&&b[19]==1;
}
static void readyAgenPreferences(){if(autogenActive())stopAutogen();if(toernActiveApp()==&agenApp)enterAgenSettings();}
TOERN_APP_PREFERENCES(agenApp,1,20,saveAgenPreferences,loadAgenPreferences,readyAgenPreferences,nullptr);

TOERN_REGISTER_APP(agenApp);
#endif
