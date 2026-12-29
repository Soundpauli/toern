// Physical controls and an app-provided panel share the normal input FSM.
static uint8_t panelPhysicalButtons=0,panelInjectedButtons=0,panelInjectedTouches=0;
static int16_t panelTurns[4]={};

static void panelButtonEdge(int index,bool down){
#if TOERN_REMOTE_CONTROL
  // The MCP source keeps its own hold; this is its combined physical input.
  remotePhysicalButton(index,down);
#else
  if(down){pressed[index]=!fnHeld||toernAppOwnsTouchPads();encoder_button_pushed(&Encoder[index],index);}
  else{encoder_button_released(&Encoder[index],index);pressed[index]=false;}
#endif
}
void appPanelPhysicalButton(int index,bool down){
  if(index<0||index>=4)return;
  const uint8_t bit=1u<<index;
  const bool before=(panelPhysicalButtons|panelInjectedButtons)&bit;
  if(down)panelPhysicalButtons|=bit;else panelPhysicalButtons&=~bit;
  const bool after=(panelPhysicalButtons|panelInjectedButtons)&bit;
  if(before!=after||(down&&!(panelInjectedButtons&bit)))panelButtonEdge(index,after);
}
uint8_t appPhysicalPanelButtons(){return panelPhysicalButtons;}
bool appPanelButtonHeld(int index){return index>=0&&index<4&&(panelInjectedButtons&(1u<<index));}
static void applyPanelButtons(uint8_t mask){
  mask&=15;
  // Resolve the freshly injected touch-5 modifier before capturing button-down
  // state, just as checkEncoders() does before physical hardware callbacks.
  if(mask!=panelInjectedButtons)updateFnState();
  const uint8_t before=panelPhysicalButtons|panelInjectedButtons;
  panelInjectedButtons=mask;
  const uint8_t after=panelPhysicalButtons|panelInjectedButtons;
  for(int i=0;i<4;++i)if((before^after)&(1u<<i))panelButtonEdge(i,after&(1u<<i));
}
#if TOERN_APP_MIDIMAP
// Keep physical, REMOTE/menu pulses and mapped holds independent.
static uint8_t otherButtons, mappedButtons, mappedTouches;
void appMapPanelInput(uint8_t buttons, uint8_t touches) {
  mappedButtons = buttons;
  mappedTouches = touches;
  applyPanelButtons(otherButtons | mappedButtons);
}
void appInjectPanelButtons(uint8_t mask) {
  otherButtons = mask;
  applyPanelButtons(otherButtons | mappedButtons);
}
#else
void appInjectPanelButtons(uint8_t mask) { applyPanelButtons(mask); }
#endif
void appInjectPanelTouches(uint8_t mask){panelInjectedTouches=mask&31;}
#if TOERN_APP_SMCMIX || TOERN_APP_MIDIMAP
static bool mixerFnHeld = false;
FLASHMEM void appMixerSetFnHeld(bool held) { mixerFnHeld = held; }
#endif
bool appPanelTouchHeld(int pad) {
#if TOERN_APP_MIDIMAP
  if (pad >= 0 && pad < 5 && (mappedTouches & (1u << pad))) return true;
#endif
#if TOERN_APP_SMCMIX || TOERN_APP_MIDIMAP
  if (pad == 4 && mixerFnHeld) return true;
#endif
  return pad >= 0 && pad < 5 && (panelInjectedTouches & (1u << pad));
}
void appInjectPanelTurn(int index,int delta){
  if(index<0||index>=4||delta<-512||delta>512)return;
  panelTurns[index]=constrain(int(panelTurns[index])+delta,-4096,4096);
}
void appReleasePanelInput(){
  appInjectPanelButtons(0);panelInjectedTouches=0;
  for(auto &turn:panelTurns)turn=0;
}
#if TOERN_APP_SMCMIX || TOERN_APP_MIDIMAP
// Mixer turns belong to the screen (and filter page) they were received on.
static int16_t mixerPanelTurns[4] = {};
static const Mode *mixerTurnMode = nullptr;
static uint8_t mixerTurnVoice = 0, mixerTurnPage = 0;

static bool mixerTurnContextMatches() {
  if (currentMode != mixerTurnMode) return false;
  return currentMode != &filterMode ||
      (GLOB.currentChannel == mixerTurnVoice && filterPage[mixerTurnVoice] == mixerTurnPage);
}

FLASHMEM void appMixerClearEncoderTurns() {
  for (auto &turn : mixerPanelTurns) turn = 0;
  mixerTurnMode = nullptr;
}

FLASHMEM void appMixerQueueEncoderTurn(int index, int delta) {
  if (!mixerTurnContextMatches()) {
    appMixerClearEncoderTurns();
    mixerTurnMode = currentMode;
    if (currentMode == &filterMode) {
      mixerTurnVoice = GLOB.currentChannel;
      mixerTurnPage = filterPage[mixerTurnVoice];
    }
  }
  mixerPanelTurns[index] = constrain(int(mixerPanelTurns[index]) + delta, -4096, 4096);
}
#endif

bool appPanelTurnPending() {
  for (auto delta : panelTurns) if (delta) return true;
#if TOERN_APP_SMCMIX || TOERN_APP_MIDIMAP
  for (auto delta : mixerPanelTurns) if (delta) return true;
#endif
  return false;
}

#if TOERN_APP_SMCMIX || TOERN_APP_MIDIMAP
FLASHMEM
#endif
void appApplyPanelTurn(int index,int &raw,bool allowWrite,bool fnConsumed){
  if(!allowWrite)return;
  const int panelDelta=constrain(int(panelTurns[index]),-64,64);
  panelTurns[index]-=panelDelta;
  int delta=panelDelta;
#if TOERN_APP_SMCMIX || TOERN_APP_MIDIMAP
  if (mixerPanelTurns[index]) {
    const int mixerDelta = mixerTurnContextMatches() ? constrain(int(mixerPanelTurns[index]), -64, 64) : 0;
    mixerPanelTurns[index] = mixerDelta ? mixerPanelTurns[index] - mixerDelta : 0;
    delta += mixerDelta;
  }
#endif
  if (!delta) return;
  if(fnConsumed){
    if(fnHeld){const EncoderTurnEvent event={index,delta,true};dispatchFnTurn(event);}
  }else{
    const int32_t lo=Encoder[index].readMin(),hi=Encoder[index].readMax(),step=Encoder[index].readStep();
    if(lo>hi||step<1||step>10000)return;
    const int64_t value=int64_t(raw)+int64_t(delta)*step;
    raw=int(max(int64_t(lo),min(int64_t(hi),value)));
    Encoder[index].writeCounter(int32_t(raw));
  }
  noteUserActivity();
}
void appRefreshAudioRouting(){applyStereoChannelRouting();}
