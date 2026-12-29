"""Run the REMOTE app/protocol and framework input bridge with two USB peers."""
from pathlib import Path
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[2]
dispatch = (root / 'platformio/toern_apps.ino').read_text()
start = dispatch.index('FLASHMEM void toernAppServiceInput() {')
end = dispatch.index('\n}', start) + 2
input_service = dispatch[start:end]
code = r'''
#include "toern_app_api.h"
#include "apps/remote/remote_protocol.h"
#include <cassert>
#include <deque>
#include <string>
#include <vector>
unsigned long micros(){return millis()*1000;}
struct Packet {std::vector<uint8_t> bytes;int type=0xf0,cable=0;};
struct FakeMidi {
  std::deque<Packet> incoming;std::vector<Packet> sent;Packet current;
  unsigned fragments=0,reads=0;
  bool pending()const{return fragments||!incoming.empty();}
  // Match Teensy MIDI: consume ONE USB-MIDI packet, returning false until the
  // final three-byte SysEx fragment. False does not mean the queue was empty.
  bool read(){
    ++reads;
    if(!fragments){
      if(incoming.empty())return false;
      current=incoming.front();incoming.pop_front();
      fragments=current.type==0xf0?(current.bytes.size()+2)/3:1;
    }
    return --fragments==0;
  }
  int getType(){return current.type;}int getCable(){return current.cable;}
  uint8_t *getSysExArray(){return current.bytes.data();}
  unsigned getSysExArrayLength(){return current.bytes.size();}
  void sendSysEx(unsigned n,const uint8_t *b,bool,uint8_t){sent.push_back({std::vector<uint8_t>(b,b+n)});}
  void send_now(){}
} usbMIDI;
class MIDIDeviceBase:public FakeMidi {
public:unsigned vendor=0x16c0,product=0x048a;
  unsigned idVendor(){return vendor;}unsigned idProduct(){return product;}
} hostPort;
bool connected=true,hostAvailable=true;
bool appUsbMidiHostService(){return hostAvailable;}
bool appUsbMidiHostAvailable(){return hostAvailable;}
MIDIDeviceBase *appUsbMidiHostPort(){return connected?&hostPort:nullptr;}
Mode stockMode={"DRAW",{},{},{},{}};Mode *currentMode=&stockMode;
Mode filterMode={"FILTER",{},{},{},{}};struct {unsigned currentChannel=1;} GLOB;unsigned filterPage[16]={};
ToernApp *registered=nullptr;
ToernApp *g_registeredApps[1]={};int g_registeredAppCount=0;
bool toernRegisterApp(ToernApp *app){registered=app;g_registeredApps[0]=app;g_registeredAppCount=1;return true;}
INPUT_SERVICE
ToernApp *toernActiveApp(){return registered&&currentMode==registered->mode?registered:nullptr;}
void toernLaunchApp(ToernApp *app){currentMode=app->mode;if(app->onEnter)app->onEnter();}
unsigned exits=0,quiet=0,routes=0,activity=0,pushes[4]={},releases[4]={},waves=0,counterWrites=0;
std::vector<std::string>labels;
bool pushedWithFn[4]={};
int fnDelta=0;
bool isPressed[4]={},pressed[4]={},fnHeld=false,touches[5]={};
struct Knob {
  int lo=0,hi=16,step=1,value=0;
  int readMin(){return lo;}int readMax(){return hi;}int readStep(){return step;}
  void writeCounter(int32_t n){value=n;++counterWrites;}
} Encoder[4];
bool toernAppOwnsTouchPads(){return currentMode==registered->mode;}
void encoder_button_pushed(Knob*,int i){isPressed[i]=true;pushedWithFn[i]=fnHeld;++pushes[i];}
void encoder_button_released(Knob*,int i){isPressed[i]=false;++releases[i];}
struct EncoderTurnEvent {int encoder,delta;bool fn;};
void dispatchFnTurn(const EncoderTurnEvent &event){fnDelta+=event.delta;}
void noteUserActivity(){++activity;}
void applyStereoChannelRouting(){++routes;}
void updateFnState(){fnHeld=!toernAppOwnsTouchPads()&&appPanelTouchHeld(4);}
#include "toern_control_input.ino"
void appSetEncoderRange(int i,int lo,int hi,int value){
  currentMode->minValues[i]=lo;currentMode->maxValues[i]=hi;
  Encoder[i].lo=lo;Encoder[i].hi=hi;currentMode->pos[i]=value;Encoder[i].value=value;
}
int appGetEncoder(int i){return currentMode->pos[i];}
void appSetEncoder(int i,int value){currentMode->pos[i]=value;Encoder[i].writeCounter(value);}
void appSetEncoderColor(int,uint32_t){}
bool appReadTouch(int i){return touches[i];}
void appSyncTouch(int,bool){}
bool appButtonHeld(int i){return isPressed[i];}
bool appButtonWas(int,uint8_t){return false;}
void appPrepareStandaloneAudio(){++quiet;}
void appExitToApps(){++exits;if(registered->onExit)registered->onExit();currentMode=&stockMode;}
void appExitToDraw(){if(registered->onExit)registered->onExit();currentMode=&stockMode;}
void appClearLeds(){labels.clear();}void appDrawText(const char*text,int,int,CRGB){labels.push_back(text);}
void appDrawIntroWaves(uint32_t){++waves;}
void appDrawIndicator(char,char,int){}void appShowLeds(){}
#include "apps/remote/toern_app_remote.ino"
using namespace toern_panel;
Packet packet(Frame message){uint8_t b[stateSize];unsigned n=encode(message,b);return {std::vector<uint8_t>(b,b+n)};}
Frame unpack(const Packet &p){Frame f;assert(decode(p.bytes.data(),p.bytes.size(),f));return f;}
void deliver(Frame message){
  if(remoteMainFlushPending&&!hostPort.pending())toernAppServiceInput();
  hostPort.incoming.push_back(packet(message));toernAppServiceInput();
}
void button(int i){uint8_t states[4]={};if(i>=0)states[i]=1;registered->onButtons(states);}
void enter(){toernLaunchApp(registered);button(-1);}
void testProtocol(){
  Frame f;f.command=State;f.session=16383;f.sequence=127;f.buttons=15;f.touches=31;
  f.counters[0]=16383;auto p=packet(f);Frame result=unpack(p);
  assert(result.session==16383&&result.buttons==15&&result.touches==31&&result.counters[0]==16383);
  for(unsigned n=0;n<stateSize;++n)assert(!decode(p.bytes.data(),n,result));
  for(unsigned index:{0u,1u,2u,7u,8u,12u,13u,22u}){
    auto invalid=p;invalid.bytes[index]=0xff;assert(!decode(invalid.bytes.data(),invalid.bytes.size(),result));
  }
  Receiver receiver;assert(receiver.hello(42,0xfffffff0u));
  f={};f.command=State;f.session=42;f.counters[0]=16382;f.buttons=1;
  int delta[4];assert(receiver.state(f,0xfffffff1u,delta)&&!receiver.armed&&delta[0]==0);
  ++f.sequence;f.buttons=0;assert(receiver.state(f,0xfffffff2u,delta)&&receiver.armed);
  f.sequence=4;f.counters[0]=3;assert(receiver.state(f,20,delta)&&delta[0]==5);
  assert(!receiver.state(f,21,delta));--f.sequence;assert(!receiver.state(f,22,delta));
  f.sequence=5;f.session=41;assert(!receiver.state(f,23,delta));
  assert(!receiver.expired(769)&&receiver.expired(770));
  f.session=42;f.counters[0]=8000;assert(receiver.state(f,771,delta)&&delta[0]==0);
}
int main(){
  testProtocol();
  assert(registered==&remotePanelApp&&std::string(registered->menuLabel)=="REMOTE");
  assert(!remoteEnabled&&registered->onInputLoop&&registered->preferences->size==2);
  enter();hostAvailable=false;button(2);assert(!remoteEnabled&&remoteNoHost);
  hostAvailable=true;button(2);assert(remoteEnabled&&!remoteController&&quiet==0);
  assert(currentMode==&stockMode);
  assert(!(registered->flags&APP_FLAG_EXCLUSIVE_LOOP));
  Frame f;f.session=33;deliver(f);assert(remoteReceiver.live&&unpack(hostPort.sent.back()).command==Ack);
  f.command=State;deliver(f);assert(remoteReceiver.armed);
  // Six 8-packet STATE messages must drain in one 64-packet service budget.
  for(int n=0;n<6;++n){++f.sequence;hostPort.incoming.push_back(packet(f));}
  unsigned readsBefore=hostPort.reads;toernAppServiceInput();
  assert(!hostPort.pending()&&remoteReceiver.sequence==f.sequence&&hostPort.reads-readsBefore<=64);
  ++f.sequence;f.counters[0]=3;f.buttons=1;f.touches=17;deliver(f);
  assert(appPanelButtonHeld(0)&&appPanelTouchHeld(0)&&appPanelTouchHeld(4)&&isPressed[0]);
  assert(pushedWithFn[0]); // FN and button-down may arrive in the same packet.
  Encoder[0].lo=1;Encoder[0].hi=16;Encoder[0].step=2;int raw=5;
  appApplyPanelTurn(0,raw,false,false);assert(raw==5);
  appApplyPanelTurn(0,raw,true,false);assert(raw==11&&Encoder[0].value==11);
  // Physical and remote holds overlap without either release clearing the other.
  appPanelPhysicalButton(0,true);f.command=Bye;deliver(f);
  assert(isPressed[0]&&!appPanelButtonHeld(0)&&!appPanelTouchHeld(4));
  appPanelPhysicalButton(0,false);assert(!isPressed[0]);
  appPanelPhysicalButton(1,true);appInjectPanelButtons(2);appPanelPhysicalButton(1,false);
  assert(isPressed[1]);appReleasePanelInput();assert(!isPressed[1]);
  appInjectPanelTurn(1,-5);fnHeld=true;raw=8;appApplyPanelTurn(1,raw,true,true);
  assert(fnDelta==-5&&raw==8);fnHeld=false;
  // MAIN survives leaving its settings; its input hook also runs in exclusive apps.
  enter();button(3);assert(!toernActiveApp()&&remoteEnabled);
  f={};f.session=34;deliver(f);f.command=State;deliver(f);
  ++f.sequence;f.buttons=4;deliver(f);assert(isPressed[2]);
  clockMs+=leaseMs;registered->onInputLoop();assert(!isPressed[2]&&!remoteReceiver.live);
  f={};f.session=35;deliver(f);f.command=State;deliver(f);
  ++f.sequence;f.buttons=8;deliver(f);connected=false;registered->onInputLoop();
  assert(!isPressed[3]&&!remoteReceiver.live);connected=true;
  // Disabled, wrong-device, wrong-cable and ordinary MIDI are inert.
  remoteSetEnabled(false);deliver(f);assert(!remoteReceiver.live);hostPort.incoming.clear();
  enter();remoteSetEnabled(true);hostPort.vendor=0x1235;f.command=Hello;deliver(f);assert(!remoteReceiver.live);
  hostPort.vendor=0x16c0;hostPort.incoming.clear();Packet other=packet(f);other.cable=1;
  hostPort.incoming.push_back(other);other.cable=0;other.type=0x90;hostPort.incoming.push_back(other);
  registered->onInputLoop();assert(!remoteReceiver.live);
  // OFF-era traffic is drained before accepting a new handshake.
  remoteSetEnabled(false);hostPort.incoming.push_back(packet(f));
  f.command=State;f.buttons=1;hostPort.incoming.push_back(packet(f));
  remoteSetEnabled(true);toernAppServiceInput();assert(!remoteReceiver.live&&!isPressed[0]);
  uint8_t saved[2];registered->preferences->save(saved);assert(saved[0]==1&&saved[1]==0);
  registered->preferences->load(saved);registered->preferences->ready();assert(remoteEnabled&&!remoteController);
  // CONTROLLER consumes all controls and sends only the private panel messages.
  remoteSetEnabled(false);appSetEncoder(1,1);button(2);
  assert(remoteEnabled&&remoteController&&quiet==1&&(registered->flags&APP_FLAG_EXCLUSIVE_LOOP));
  assert(registered->flags&APP_FLAG_CUSTOM_TOUCH1);
  touches[0]=true;registered->onLoop();
  assert(!usbMIDI.sent.empty()&&unpack(usbMIDI.sent.back()).command==Hello&&remoteEntryHeld);
  touches[0]=false;registered->onLoop();registered->onLoop();
  assert(!usbMIDI.sent.empty()&&unpack(usbMIDI.sent.back()).command==Hello);
  Frame ack;ack.command=Ack;ack.session=remoteOutgoing.session;usbMIDI.incoming.push_back(packet(ack));
  clockMs+=8;registered->onLoop();assert(unpack(usbMIDI.sent.back()).command==State);
  appSetEncoder(0,8195);touches[0]=touches[4]=true;appPanelPhysicalButton(3,true);
  // Send changes in the very same millisecond, with no 8 ms packet wait and no
  // per-detent I2C recenter. An idle panel sends only its 20 ms heartbeat.
  const unsigned beforeChange=usbMIDI.sent.size(),writesBefore=counterWrites;
  registered->onLoop();auto sent=unpack(usbMIDI.sent.back());
  assert(usbMIDI.sent.size()==beforeChange+1);
  assert(sent.counters[0]==3&&sent.buttons==8&&sent.touches==17&&appGetEncoder(0)==8195);
  assert(counterWrites==writesBefore);
  const unsigned afterChange=usbMIDI.sent.size();registered->onLoop();assert(usbMIDI.sent.size()==afterChange);
  clockMs+=20;registered->onLoop();assert(usbMIDI.sent.size()==afterChange+1);
  registered->onDraw();assert(waves==1&&labels.empty());
  remoteEncoderBaseline[0]=15358;appSetEncoder(0,15360);registered->onLoop();
  assert(appGetEncoder(0)==8192&&unpack(usbMIDI.sent.back()).counters[0]==5);
  appSetEncoder(0,8193);registered->onLoop();assert(unpack(usbMIDI.sent.back()).counters[0]==6);
  // Long E4 belongs to MAIN; it must not exit CONTROLLER locally.
  clockMs+=2100;registered->onLoop();assert(remoteEnabled&&exits==1);
  for(int i=0;i<3;++i)appPanelPhysicalButton(i,true);
  registered->onLoop();clockMs+=2000;registered->onLoop();
  assert(!remoteEnabled&&exits==2&&unpack(usbMIDI.sent.back()).command==Bye);
  for(int i=0;i<4;++i)appPanelPhysicalButton(i,false);
  touches[0]=touches[4]=false;
  const uint8_t controllerPrefs[]={1,1};registered->preferences->load(controllerPrefs);registered->preferences->ready();
  assert(remoteEnabled&&remoteController&&toernActiveApp()==registered);
  registered->preferences->load(nullptr);registered->preferences->ready();
  assert(!remoteEnabled&&!remoteController);
}
'''
code = code.replace('INPUT_SERVICE', input_service)
with tempfile.TemporaryDirectory() as folder:
    folder = Path(folder)
    (folder / 'USBHost_t36.h').write_text('#pragma once\n')
    (folder / 'test.cpp').write_text(code)
    flags = ['-isystem', '/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1'] if sys.platform == 'darwin' else []
    subprocess.run(['c++', '-std=c++17', '-fsanitize=address,undefined', '-D', 'TOERN_REMOTE_CONTROL=0',
                    *flags, '-I', str(folder), '-I', str(root / '_debug/tests/fixtures/backing_track'),
                    '-I', str(root / 'platformio'), str(folder / 'test.cpp'), '-o', str(folder / 'test')], check=True)
    subprocess.run([str(folder / 'test')], check=True)
print('PASS: REMOTE roles, handshake, protocol validation, cumulative turns, holds/FN, disconnect/timeout, local escape and persistent settings.')
