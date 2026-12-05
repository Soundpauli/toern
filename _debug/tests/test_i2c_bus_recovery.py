"""Exercise the actual bounded, open-drain bus-clear routine with stuck pins."""
from pathlib import Path
import subprocess,tempfile,sys
root=Path(__file__).resolve().parents[2]/'platformio'
s=(root/'toern.ino').read_text();a=s.index('bool toernRecoverI2cBus() {');b=s.index('\nFLASHMEM void initEncoders()',a)
code=r'''
#include <cassert>
#include <cstdint>
#include "toern_hardware.h"
#include "toern_i2c_health.h"
constexpr unsigned INPUT_PULLUP=1,OUTPUT_OPENDRAIN=2,LOW=0;
unsigned SCB_ICSR=0;
struct {unsigned MCR=1;}IMXRT_LPI2C1;
uint32_t now=0;uint32_t micros(){return now++;}
void delayMicroseconds(unsigned n){now+=n;}
bool sdaReleased=true,sclReleased=true,heldSCL=false,heldSDA=false;
unsigned pulses=0,required=0,begins=0;
void digitalWrite(unsigned pin,unsigned value){assert(pin==18||pin==19);assert(value==LOW);}
void pinMode(unsigned pin,unsigned mode){
 assert(mode==INPUT_PULLUP||mode==OUTPUT_OPENDRAIN);
 bool &released=pin==18?sdaReleased:sclReleased;
 if(pin==19&&released&&mode==OUTPUT_OPENDRAIN)++pulses;
 released=mode==INPUT_PULLUP;
}
int digitalRead(unsigned pin){return pin==19?(sclReleased&&!heldSCL):(sdaReleased&&!heldSDA&&pulses>=required);}
struct {void begin(){++begins;IMXRT_LPI2C1.MCR=1;}}Wire;
FUNCTION
int main(){
 assert(exttouch&&neoSlidersEnabled&&!neoSliderLedsEnabled);
 required=3;assert(toernRecoverI2cBus());assert(pulses>=3&&pulses<=10&&begins==1&&now<1500&&sdaReleased&&sclReleased);
 now=pulses=0;heldSCL=true;assert(!toernRecoverI2cBus());assert(now<1600&&begins==2&&IMXRT_LPI2C1.MCR==1);
 now=pulses=0;heldSCL=false;heldSDA=true;assert(!toernRecoverI2cBus());assert(pulses<=10&&now<1500&&begins==3);
 SCB_ICSR=1;assert(!toernRecoverI2cBus());assert(begins==3);
 ToernI2cHealth health;health.runtime=true;
 uint32_t t=0xffffff9bu;health.record(t,10,2,1);assert(health.ready(t,0x41)&&!health.ready(t,1));
 assert(!health.ready(t+249,1)&&health.ready(t+250,1));
 health.record(t,51000,4,1);assert(!health.recoveryDue(t+99)&&health.recoveryDue(t+100));
 health.recovered(t+100,false);assert(!health.ready(t+350));
 assert(!health.recoveryDue(t+349)&&health.recoveryDue(t+350));
 health.recovered(t+350,true);assert(health.ready(t+350));
}
'''.replace('FUNCTION',s[a:b])
with tempfile.TemporaryDirectory(prefix='toern-i2c-recovery-') as tmp:
 p=Path(tmp);(p/'test.cpp').write_text(code)
 flags=['-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1'] if sys.platform=='darwin' else []
 subprocess.run(['c++','-std=c++17','-fsanitize=address,undefined','-DTOERN_EXT_TOUCH=1',*flags,'-I',str(root),'-I',str(root/'src'),str(p/'test.cpp'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
print('PASS: bounded open-drain bus clear, stuck SDA/SCL, interrupt guard, faders active/LEDs disabled, timeout and millis-wrap recovery.')
