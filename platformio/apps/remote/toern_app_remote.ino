#include "toern_app_api.h"
#if TOERN_APP_REMOTE
#include "remote_protocol.h"
#if TOERN_USB_HOST
#include <USBHost_t36.h>
#endif

using namespace toern_panel;
static Mode remoteMode={"REMOTE",{0,0,0,0},{0,1,0,0},{0,0,0,0},
  {0,0xffff00,0x00ff00,0x0000ff}};
extern ToernApp remotePanelApp;
static bool remoteEnabled=false,remoteController=false,remoteEntryHeld=true;
static bool remoteRestoreEnabled=false,remoteRestoreController=false;
static bool remoteControllerStarted=false,remoteAcknowledged=false,remoteNoHost=false;
static bool remoteMainFlushPending=true;
static uint32_t remoteLastSend=0,remoteLastHello=0,remoteLastAck=0,remoteExitSince=0;
static uint32_t remoteWavesStarted=0;
static int remoteEncoderBaseline[4]={8192,8192,8192,8192};
static uint8_t remoteSentButtons=0,remoteSentTouches=0;
static bool remoteStateSent=false;
static Frame remoteOutgoing;
static Receiver remoteReceiver;
static constexpr uint16_t remoteBaseFlags=APP_FLAG_SHOW_IN_APPS_MENU|APP_FLAG_OWN_TOUCH_PADS|APP_FLAG_BACKGROUND_SERVICE;

static FLASHMEM void remoteConfigureEncoders(){
  const bool forwarding=remoteEnabled&&remoteController;
  for(int i=0;i<4;++i){
    if(forwarding){appSetEncoderRange(i,0,16383,8192);remoteEncoderBaseline[i]=8192;}
    else if(i==1)appSetEncoderRange(i,remoteEnabled?int(remoteController):0,remoteEnabled?int(remoteController):1,remoteController);
    else appSetEncoderRange(i,0,0,0);
    appSetEncoderColor(i,forwarding?0:i==1?(remoteEnabled?0:0xffff00):
      i==2?(remoteEnabled?0x00ff00:0xff0000):i==3?0x0000ff:0);
  }
}
static FLASHMEM void remoteDeviceSend(Command command){
  remoteOutgoing.command=command;
  uint8_t bytes[stateSize];const unsigned size=encode(remoteOutgoing,bytes);
  usbMIDI.sendSysEx(size,bytes,true,0);
  usbMIDI.send_now();
}
static FLASHMEM void remoteSetEnabled(bool enabled){
  if(enabled==remoteEnabled)return;
  if(enabled&&!remoteController&&!appUsbMidiHostAvailable()){remoteNoHost=true;return;}
  if(!enabled&&remoteEnabled&&remoteController&&remoteControllerStarted)remoteDeviceSend(Bye);
  appReleasePanelInput();remoteReceiver.reset();
  remoteMainFlushPending=true;
  remoteEnabled=enabled;remoteNoHost=false;
  remoteControllerStarted=remoteAcknowledged=false;remoteExitSince=0;
  remoteStateSent=false;
  remotePanelApp.flags=remoteBaseFlags;
  if(enabled&&remoteController){
    remotePanelApp.flags|=APP_FLAG_EXCLUSIVE_LOOP|APP_FLAG_PAUSE_SEQUENCER|APP_FLAG_MUTE_MAIN_BUS|APP_FLAG_CUSTOM_TOUCH1;
    appPrepareStandaloneAudio();
    remoteOutgoing=Frame{};
    remoteOutgoing.session=uint16_t(micros())&16383;
    remoteLastHello=millis()-250;
    remoteWavesStarted=millis();
    remoteEntryHeld=true;
  }
  appRefreshAudioRouting();
  if(toernActiveApp()==&remotePanelApp)remoteConfigureEncoders();
}
static FLASHMEM void remoteEnter(){remoteEntryHeld=true;remoteNoHost=false;remoteConfigureEncoders();}
static FLASHMEM void remoteLeave(){
  if(!remoteEnabled)remoteController=remoteMode.pos[1]!=0;
  // MAIN remains enabled in the background. CONTROLLER stops when its app exits.
  if(remoteController)remoteSetEnabled(false);
}
static FLASHMEM void remoteButtons(const uint8_t states[4]){
  if(remoteEnabled&&remoteController)return;
  if(remoteEntryHeld){
    bool held=false;for(int i=0;i<4;++i)held|=appButtonHeld(i)||states[i]!=0;
    if(!held)remoteEntryHeld=false;
    return;
  }
  if(!remoteEnabled)remoteController=appGetEncoder(1)!=0;
  if(states[2]==1&&!appButtonWas(2,1)){
    remoteSetEnabled(!remoteEnabled);
    if(remoteEnabled&&!remoteController)appExitToDraw();
  }
  else if(states[3]==1||states[3]==2)appExitToApps();
}
static FLASHMEM void remoteControllerLoop(){
  if(!remoteEnabled||!remoteController)return;
  uint8_t buttons=appPhysicalPanelButtons(),touches=0;
  for(int i=0;i<5;++i){const bool held=appReadTouch(i);if(held)touches|=1u<<i;appSyncTouch(i,held);}
  // All individual controls remain available, including touch 1 and long E4.
  // The local escape is holding all four encoder buttons for two seconds.
  if(buttons==15){
    if(!remoteExitSince)remoteExitSince=millis();
    if(uint32_t(millis()-remoteExitSince)>=2000){remoteSetEnabled(false);appExitToApps();return;}
  }else remoteExitSince=0;
  if(remoteEntryHeld){
    if(!buttons&&!touches)remoteEntryHeld=false;
    // Entry holds suppress controls, never the USB handshake itself.
    buttons=touches=0;
  }
  // Ignore musical MIDI: this unit is a panel, with no notes/clock/audio link.
  // read() also returns false after consuming a partial SysEx packet.
  for(unsigned budget=0;budget<32;++budget){
    if(!usbMIDI.read())continue;
    Frame message;
    if(usbMIDI.getType()==0xf0&&usbMIDI.getCable()==0&&
       decode(usbMIDI.getSysExArray(),usbMIDI.getSysExArrayLength(),message)&&
       message.command==Ack&&message.session==remoteOutgoing.session){
      remoteAcknowledged=true;remoteLastAck=millis();
    }
  }
  const bool linked=remoteAcknowledged&&uint32_t(millis()-remoteLastAck)<leaseMs;
  bool changed=buttons!=remoteSentButtons||touches!=remoteSentTouches;
  for(int i=0;i<4;++i){
    const int position=appGetEncoder(i),delta=position-remoteEncoderBaseline[i];
    if(linked&&!remoteEntryHeld&&delta){
      remoteOutgoing.counters[i]=(remoteOutgoing.counters[i]+delta)&16383;
      changed=true;
    }
    remoteEncoderBaseline[i]=position;
    // Recenter only near a hardware limit, rather than doing an I2C write for
    // every detent. The wire counters remain cumulative across this rebase.
    if(position<1024||position>15359){appSetEncoder(i,8192);remoteEncoderBaseline[i]=8192;}
  }
  if(uint32_t(millis()-remoteLastHello)>=100){
    remoteLastHello=millis();remoteDeviceSend(Hello);remoteControllerStarted=true;
  }
  // No packet timer delays an input change. Unchanged state is a heartbeat.
  if(linked&&(!remoteStateSent||changed||uint32_t(millis()-remoteLastSend)>=20)){
    remoteLastSend=millis();remoteOutgoing.sequence=(remoteOutgoing.sequence+1)&127;
    remoteOutgoing.buttons=buttons;remoteOutgoing.touches=touches;
    remoteSentButtons=buttons;remoteSentTouches=touches;remoteStateSent=true;
    remoteDeviceSend(State);
  }
}
static FLASHMEM void remoteMainLoop(){
  if(!remoteEnabled||remoteController)return;
#if TOERN_USB_HOST
  appUsbMidiHostService();
  MIDIDeviceBase *port=appUsbMidiHostPort();
  const bool connected=port&&port->idVendor()==0x16c0&&port->idProduct()==0x048a;
  if(!connected||remoteReceiver.expired(millis())){
    if(remoteReceiver.live){appReleasePanelInput();remoteReceiver.reset();}
    remoteMainFlushPending=true;
  }
  if(!connected)return;
  // Inputs queued while OFF/disconnected must not become new actions on enable.
  if(remoteMainFlushPending){
    // The shared BigBuffer driver queues at most 400 USB-MIDI packets. A false
    // read is not an empty-queue signal: it may have consumed a SysEx fragment.
    for(unsigned budget=0;budget<512;++budget)port->read();
    remoteMainFlushPending=false;
    return;
  }
  for(unsigned budget=0;budget<64;++budget){
    if(!port->read())continue;
    Frame message;
    if(port->getType()!=0xf0||port->getCable()!=0||
       !decode(port->getSysExArray(),port->getSysExArrayLength(),message))continue;
    if(message.command==Hello){
      if(remoteReceiver.hello(message.session,millis()))appReleasePanelInput();
      message.command=Ack;uint8_t bytes[shortSize];const unsigned length=encode(message,bytes);
      port->sendSysEx(length,bytes,true,0);
    }else if(message.command==State){
      int delta[4];
      if(!remoteReceiver.state(message,millis(),delta))continue;
      appInjectPanelTouches(remoteReceiver.armed?message.touches:0);
      appInjectPanelButtons(remoteReceiver.armed?message.buttons:0);
      for(int i=0;i<4;++i)if(delta[i])appInjectPanelTurn(i,delta[i]);
    }else if(message.command==Bye&&remoteReceiver.live&&message.session==remoteReceiver.session){
      appReleasePanelInput();remoteReceiver.reset();
    }
  }
#endif
}
static FLASHMEM void remoteDraw(){
  if(toernActiveApp()!=&remotePanelApp)return;
  static elapsedMillis frame;
  if(frame<33)return;
  frame=0;
  if(remoteEnabled&&remoteController){
    appClearLeds();appDrawIntroWaves(millis()-remoteWavesStarted);appShowLeds();return;
  }
  if(!remoteEnabled){
    const bool controller=appGetEncoder(1)!=0;
    if(controller!=remoteController){remoteController=controller;remoteNoHost=false;}
  }
  const bool linked=remoteEnabled&&(remoteController?
    remoteAcknowledged&&uint32_t(millis()-remoteLastAck)<leaseMs:remoteReceiver.live&&remoteReceiver.haveState);
  appClearLeds();
  appDrawText(remoteController?"CONTROLLER":"MAIN",2,10,UI_CYAN);
  appDrawText(remoteNoHost?"NOHOST":!remoteEnabled?"OFF":linked?"LINK":"WAIT",2,3,
    remoteNoHost||!remoteEnabled?UI_RED:linked?UI_GREEN:UI_YELLOW);
  if(!(remoteEnabled&&remoteController)){
    if(!remoteEnabled)appDrawIndicator('L','Y',2);
    appDrawIndicator('L',remoteEnabled?'G':'R',3);
    appDrawIndicator('L','X',4);
  }
  appShowLeds();
}
ToernApp remotePanelApp={
  "RMTE","REMOTE",UI_CYAN,&remoteMode,remoteBaseFlags,
  nullptr,nullptr,remoteEnter,remoteLeave,remoteControllerLoop,remoteDraw,remoteButtons,
  nullptr,nullptr,nullptr,nullptr,
  nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,0,remoteMainLoop
};
static FLASHMEM void remoteSave(uint8_t *bytes){bytes[0]=remoteEnabled;bytes[1]=remoteController;}
static FLASHMEM void remoteLoad(const uint8_t *bytes){remoteRestoreEnabled=bytes&&bytes[0]==1;remoteRestoreController=bytes&&bytes[1]==1;}
static FLASHMEM void remoteReady(){
  remoteSetEnabled(false);remoteController=remoteRestoreController;
  if(remoteRestoreEnabled){
    if(remoteController)toernLaunchApp(&remotePanelApp);
    remoteSetEnabled(true);
  }
  if(toernActiveApp()==&remotePanelApp)remoteConfigureEncoders();
}
TOERN_APP_PREFERENCES(remotePanelApp,1,2,remoteSave,remoteLoad,remoteReady,nullptr);
TOERN_REGISTER_APP(remotePanelApp);
#endif
