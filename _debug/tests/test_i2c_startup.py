"""Check startup transport guards against the real linker-wrapper source."""
from pathlib import Path
import subprocess
import tempfile

root = (Path(__file__).resolve().parents[2] / 'platformio')
with tempfile.TemporaryDirectory(prefix="toern-i2c-startup-") as tmp:
    tmp = Path(tmp)
    (tmp / "Arduino.h").write_text("#pragma once\n#include <stdint.h>\nuint32_t millis();uint32_t micros();\n")
    (tmp / "Wire.h").write_text(
        "#pragma once\nstruct TwoWire {};\nextern TwoWire Wire;\n"
    )
    harness = r'''
#include <cassert>
#include <Wire.h>
#include <stdint.h>
TwoWire Wire, other;
int recoveryCalls=0;bool recoveryReleased=true;
bool toernRecoverI2cBus(){++recoveryCalls;return recoveryReleased;}
extern "C" void __real__ZN7TwoWire17beginTransmissionEh(TwoWire*,uint8_t){}
extern "C" void __wrap__ZN7TwoWire17beginTransmissionEh(TwoWire*,uint8_t);
void toernI2cService();
int begins=0, timing=0, writes=0, reads=0;uint8_t result=0;uint32_t nowUs=0;
uint32_t millis(){return nowUs/1000;}uint32_t micros(){return nowUs;}
void toernI2cRuntimeBegin();bool toernI2cReady();uint32_t toernI2cErrors();uint32_t toernI2cMaxUs();uint32_t toernI2cSkipped();
extern "C" void __real__ZN7TwoWire5beginEv(TwoWire*) { begins++; }
void toernApplyI2cTimingAfterBegin() { assert(begins>0); timing++; }
extern "C" uint8_t __real__ZN7TwoWire15endTransmissionEh(TwoWire*, uint8_t stop) {
  assert(stop==1); writes++;if(result==4)nowUs+=51000;return result;
}
extern "C" uint8_t __real__ZN7TwoWire11requestFromEhhh(TwoWire*,uint8_t addr,uint8_t len,uint8_t stop) {
  assert(addr==0x30 && len==2 && stop==1); reads++; return len;
}
extern "C" void __wrap__ZN7TwoWire5beginEv(TwoWire*);
extern "C" uint8_t __wrap__ZN7TwoWire15endTransmissionEh(TwoWire*,uint8_t);
extern "C" uint8_t __wrap__ZN7TwoWire11requestFromEhhh(TwoWire*,uint8_t,uint8_t,uint8_t);
int main() {
  // Early encoder accesses must not reach hardware.
  assert(__wrap__ZN7TwoWire15endTransmissionEh(&Wire,1)==4);
  assert(__wrap__ZN7TwoWire11requestFromEhhh(&Wire,0x30,2,1)==0);
  assert(writes==0 && reads==0);
  // Secondary buses remain independent of the primary bus guard.
  assert(__wrap__ZN7TwoWire15endTransmissionEh(&other,1)==0);
  assert(__wrap__ZN7TwoWire11requestFromEhhh(&other,0x30,2,1)==2);
  __wrap__ZN7TwoWire5beginEv(&other);
  assert(timing==0);
  assert(__wrap__ZN7TwoWire15endTransmissionEh(&Wire,1)==4);
  // Codec initialization makes primary Wire ready and applies cable timing.
  __wrap__ZN7TwoWire5beginEv(&Wire);
  assert(timing==1);
  assert(__wrap__ZN7TwoWire15endTransmissionEh(&Wire,1)==0);
  assert(__wrap__ZN7TwoWire11requestFromEhhh(&Wire,0x30,2,1)==2);
  assert(writes==2 && reads==2);
  // A later seesaw begin must restore cable timing again.
  __wrap__ZN7TwoWire5beginEv(&Wire);
  assert(timing==2);
  result=2;assert(__wrap__ZN7TwoWire15endTransmissionEh(&Wire,1)==2);assert(toernI2cReady());
  result=0;toernI2cRuntimeBegin();assert(toernI2cReady());
  result=4;assert(__wrap__ZN7TwoWire15endTransmissionEh(&Wire,1)==4);
  assert(toernI2cErrors()==2&&toernI2cMaxUs()==51000&&!toernI2cReady());
  const auto before=reads;
  assert(__wrap__ZN7TwoWire11requestFromEhhh(&Wire,0x30,2,1)==0&&reads==before&&toernI2cSkipped()==1);
  nowUs+=100000;result=0;assert(!toernI2cReady());
  toernI2cService();assert(recoveryCalls==1&&toernI2cReady());
  assert(__wrap__ZN7TwoWire15endTransmissionEh(&Wire,1)==0);
  __wrap__ZN7TwoWire17beginTransmissionEh(&Wire,0x01);result=2;
  assert(__wrap__ZN7TwoWire15endTransmissionEh(&Wire,1)==2&&toernI2cReady());
  result=0;auto previous=writes;
  assert(__wrap__ZN7TwoWire15endTransmissionEh(&Wire,1)==4&&writes==previous);
  __wrap__ZN7TwoWire17beginTransmissionEh(&Wire,0x41);
  assert(__wrap__ZN7TwoWire15endTransmissionEh(&Wire,1)==0&&writes==previous+1);
  __wrap__ZN7TwoWire17beginTransmissionEh(&Wire,0x01);nowUs+=250000;
  assert(__wrap__ZN7TwoWire15endTransmissionEh(&Wire,1)==0);
  result=4;__wrap__ZN7TwoWire15endTransmissionEh(&Wire,1);nowUs+=100000;
  recoveryReleased=false;toernI2cService();assert(recoveryCalls==2&&!toernI2cReady());
  toernI2cService();assert(recoveryCalls==2);nowUs+=250000;
  recoveryReleased=true;toernI2cService();assert(recoveryCalls==3&&toernI2cReady());
}
'''
    cpp = tmp / "startup.cpp"
    exe = tmp / "startup"
    cpp.write_text(harness)
    cmd = ["c++", "-std=c++17", "-I", str(tmp)]
    sdk = Path("/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1")
    if sdk.exists():
        cmd += ["-isystem", str(sdk)]
    subprocess.run(cmd + [str(cpp), str(root / "toern_i2c.cpp"), "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
print("PASS: early I2C accesses skipped; codec enables transfers; repeated begin restores timing; secondary buses unchanged.")
