"""Exercise the real optional performance bridge, including a bare framework."""
from pathlib import Path
import subprocess, sys, tempfile

root=Path(__file__).resolve().parents[2]
code=r'''
#include <cassert>
#include <cstdint>
#include <string>
#include "toern_app_performance.h"
struct Note {uint8_t channel;};
Note bank[258][17]={},output[258][17]={},editable[258][17]={};
ToernNoteGrid note=bank;
struct {unsigned edit=3;} GLOB;
struct {unsigned channelVol[16]={};} SMP;
struct {std::string value;void print(const char *text){value=text;}} Serial;
#include "toern_app_performance.ino"
bool enabled=false,view=false,muted=false;
unsigned stops=0,prepared=0,advanced=0,drawn=0,focused=0,cleared=0,volume=9;
bool active(){return enabled;}bool viewing(){return view;}
void toggle(){view=!view;}
ToernNoteGrid out(){return output;}ToernNoteGrid edit(){return editable;}
unsigned page(){return 2;}unsigned record(unsigned step){return step+16;}
void focus(){++focused;}void clear(unsigned channel){cleared=channel;}
unsigned getVolume(int){return volume;}void setVolume(int,unsigned n){volume=n;}
bool getMute(int){return muted;}void setMute(int,bool n){muted=n;}
void prepare(){++prepared;}void advance(){++advanced;}void stop(){++stops;enabled=false;}
bool visible(){return true;}void draw(){++drawn;}void state(){Serial.print("provider");}
uint8_t role(uint8_t channel){return channel==6?11:channel;}
int main(){
  SMP.channelVol[1]=12;
  assert(!appPerformanceActive()&&!appViewingPerformance());
  assert(appPerformanceGrid()==bank&&appEditableGrid()==bank&&appPerformancePage()==3);
  assert(appRecordStep(12)==12&&appPerformanceVolume(1)==12&&appPerformanceVolume(-1)==0);
  assert(!appDrawPerformancePages()&&!appPerformanceStatusVisible());
  appStopPerformance();appTogglePerformanceView();appPerformancePrepareStep();appPerformanceAdvanceStep();
  appFocusEditPage();appClearPerformanceSource(1);appPerformanceManualVolume(1,7);appPerformanceSetMute(1,true);
  appPrintPerformanceState();assert(Serial.value=="{\"active\":false}");
  assert(appPerformanceGenerationRole(6)==6&&!appRegisterPerformance(nullptr));
  ToernPerformance invalid={};assert(!appRegisterPerformance(&invalid));
  ToernPerformance provider={active,viewing,toggle,out,edit,page,record,focus,clear,
    getVolume,setVolume,getMute,setMute,prepare,advance,stop,visible,draw,draw,state,role};
  assert(appRegisterPerformance(&provider)&&appRegisterPerformance(&provider));
  ToernPerformance other=provider;assert(!appRegisterPerformance(&other));
  assert(appPerformanceGrid()==bank&&appRecordStep(4)==4);
  enabled=true;assert(appPerformanceActive()&&appPerformanceGrid()==output&&appEditableGrid()==editable);
  assert(appPerformancePage()==2&&appRecordStep(4)==20);
  appTogglePerformanceView();assert(appViewingPerformance());
  appPerformancePrepareStep();appPerformanceAdvanceStep();assert(prepared==1&&advanced==1);
  appFocusEditPage();appClearPerformanceSource(6);assert(focused==1&&cleared==6);
  appPerformanceManualVolume(6,5);assert(appPerformanceVolume(6)==5);
  appPerformanceSetMute(6,true);assert(appPerformanceMuted(6));
  appDrawPerformanceStatus();assert(appDrawPerformancePages()&&drawn==2);
  appPrintPerformanceState();assert(Serial.value=="provider"&&appPerformanceGenerationRole(6)==11);
  appStopPerformance();appStopPerformance();assert(stops==1&&appPerformanceGrid()==bank&&!appViewingPerformance());
}
'''
with tempfile.TemporaryDirectory() as tmp:
    p=Path(tmp);(p/'test.cpp').write_text(code)
    flags=['-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1'] if sys.platform=='darwin' else []
    subprocess.run(['c++','-std=c++17','-fsanitize=address,undefined',*flags,'-I',str(root/'platformio'),str(p/'test.cpp'),'-o',str(p/'test')],check=True)
    subprocess.run([str(p/'test')],check=True)
print('PASS: bare-framework defaults, provider registration, separate grids, timer dispatch, edit/mute/volume callbacks, overlays and stop restoration.')
