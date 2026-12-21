#pragma once
#include <cstdint>
#include <cmath>

namespace eki {
enum class Panel { None, Volume, Bell, Voice };
struct Feedback {
  Panel panel=Panel::None;
  uint32_t shownAt=0;
  bool dirty=false;
  void show(Panel next,uint32_t now) {
    panel=next;shownAt=now;dirty=true;
  }
  void dismiss() {panel=Panel::None;dirty=true;}
  void expire(uint32_t now) {
    if(panel!=Panel::None && uint32_t(now-shownAt)>=2500) dismiss();
  }
};

// The input is signed 16-bit PCM. Peak gain at 100% is 0.75 (was 0.25).
inline int16_t scalePcm(int32_t sample,uint8_t volume) {
  return int16_t(sample*3*int32_t(volume)/400);
}

// Mix in a brief 1200 Hz tone at the current playback rate. Crossfading
// leaves headroom and keeps the existing chime / announcement in progress.
class KeyBeep {
  float time=0;
  bool active=false;
public:
  void start(){time=0;active=true;}
  void stop(){active=false;}
  bool playing() const {return active;}
  int16_t mix(int16_t sample,uint32_t rate,uint8_t volume) {
    if(!active) return sample;
    const float env=fminf(1.f,fminf(time/.005f,(.090f-time)/.010f));
    const float tone=scalePcm(int32_t(20000.f*sinf(7539.82237f*time)),volume);
    time+=1.f/float(rate);
    if(time>=.090f) active=false;
    return int16_t(sample*(1.f-.75f*env)+tone*env);
  }
};
}
