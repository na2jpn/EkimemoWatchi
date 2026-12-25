#pragma once
#include <stdint.h>
namespace eki {
struct Dimmer {
  uint8_t start=17,end=6,night=24;
  bool dim(int jstSeconds) const {
    if(start==end) return false;
    if(jstSeconds<0) return true; // No reliable time yet: avoid a bright startup.
    const int hour=jstSeconds/3600;
    return start>end ? (hour>=start || hour<end) : (hour>=start && hour<end);
  }
  uint8_t level(int jstSeconds,uint8_t day) const {
    return dim(jstSeconds) && night<day ? night : day;
  }
  void cycleNight() {
    night=night<16?16:night<24?24:night<40?40:8;
  }
};
}
