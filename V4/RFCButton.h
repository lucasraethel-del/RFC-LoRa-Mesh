#pragma once
#include <stdint.h>

// Feed active-low PRG as pressed=true. No delays, one event per hold.
// A button held during startup must first be released.
class RFCButton {
  bool raw_=false, stable_=false, armed_=false, fired_=false;
  uint32_t changed_=0, pressedAt_=0;
  public:
  bool update(bool pressed, uint32_t now) {
    if(pressed!=raw_) {
      raw_=pressed;
      changed_=now;
    }
    if(now-changed_<40) return false;
    if(stable_!=raw_) {
      stable_=raw_;
      if(stable_) {
        pressedAt_=now;
        fired_=false;
      }
      else {
        armed_=true;
        fired_=false;
      }
    }
    if(!stable_) armed_=true;
    if(stable_ && armed_ && !fired_ && now-pressedAt_>=3000) {
      fired_=true;
      return true;
    }
    return false;
  }
};
