#pragma once
#include <stdint.h>

struct ToernI2cHealth {
  bool runtime=false,cooling=false,recoveryPending=false;
  uint32_t retryAt=0,errors=0,skipped=0,maxUs=0,recoveries=0,recoveryAt=0;
  uint32_t deviceRetry[128]{};
  bool deviceCooling[128]{};
  uint8_t lastError=0,faults=0;
  bool ready(uint32_t now){
    if(cooling&&int32_t(now-retryAt)>=0)cooling=false;
    return !runtime||(!cooling&&!recoveryPending);
  }
  bool ready(uint32_t now,uint8_t address){
    if(!ready(now))return false;
    if(!runtime||address>=128||!deviceCooling[address])return true;
    if(int32_t(now-deviceRetry[address])<0)return false;
    deviceCooling[address]=false;return true;
  }
  bool recoveryDue(uint32_t now) const {return runtime&&recoveryPending&&int32_t(now-recoveryAt)>=0;}
  void recovered(uint32_t now,bool released){
    ++recoveries;faults=0;cooling=false;
    recoveryPending=!released;recoveryAt=now+250u;
  }
  void record(uint32_t now,uint32_t duration,uint8_t error,uint8_t address=255){
    if(duration>maxUs)maxUs=duration;
    if(!error){faults=0;return;}
    ++errors;lastError=error;
    if(!runtime)return;
    // An absent encoder/fader must never starve healthy devices on the bus.
    if(error==2&&duration<5000&&address<128){
      deviceCooling[address]=true;deviceRetry[address]=now+250u;return;
    }
    cooling=true;retryAt=now+(duration>=5000?100:8);
    if(faults<255)++faults;
    if(duration>=5000||faults>=3){recoveryPending=true;recoveryAt=now+100u;}
  }
};
