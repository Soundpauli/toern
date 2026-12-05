#pragma once
#include <stdint.h>

namespace toern_clock {
// At the minimum 1 ms input holdoff, the maximum 254 ms receive delay needs
// 255 entries. Spare capacity handles scheduling jitter without heap work.
class AnalogSyncQueue {
public:
  struct Pulse {uint32_t due,period;};
  static constexpr unsigned capacity=512;
  bool empty()const{return count_==0;}
  void clear(){head_=tail_=count_=0;primed_=false;applied_=0;}
  bool push(uint32_t now,uint32_t period,uint32_t target){
    if(count_==capacity)return false;
    if(!primed_){applied_=target;primed_=true;}
    else {
      // Slew live edits rather than bunching pulses or replaying old edges.
      const uint32_t step=period?((period/8u)?period/8u:1u):1000u;
      if(target>applied_)applied_+=target-applied_>step?step:target-applied_;
      else applied_-=applied_-target>step?step:applied_-target;
    }
    uint32_t due=now+applied_;
    if(count_){const auto previous=pulses_[(tail_+capacity-1)%capacity].due;if(int32_t(due-previous)<=0)due=previous+1;}
    pulses_[tail_]={due,period};tail_=(tail_+1)%capacity;++count_;return true;
  }
  const Pulse &front()const{return pulses_[head_];}
  void pop(){if(count_){head_=(head_+1)%capacity;--count_;}}
private:
  Pulse pulses_[capacity]{};
  uint16_t head_=0,tail_=0,count_=0;
  uint32_t applied_=0;
  bool primed_=false;
};
}
