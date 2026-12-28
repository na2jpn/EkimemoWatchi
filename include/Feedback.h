#pragma once
#include <cstdint>
#include <cstddef>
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

// Keep quiet settings, then reach gain 1.05 at 70% (0.1.5: 0.525).
// Gain units: 1/10000. Above 70%, allow more boost for speech than tones.
inline int32_t baseGain(uint8_t volume) {
  return volume<=20 ? 75*volume : 1500+180*(volume-20);
}
inline int16_t scaleTone(int32_t sample,uint8_t volume) {
  // Synthesized tones are bounded at +/-20000. Keep the sine linear.
  const int32_t gain=volume<=70 ? baseGain(volume) : 10500+700*(volume-70)/30;
  return int16_t(sample*gain/10000);
}
inline int16_t scalePcm(int32_t sample,uint8_t volume) {
  const int32_t gain=volume<=70 ? baseGain(volume) : 10500+100*(volume-70);
  int32_t x=sample*gain/10000;
  // Compress only the peaks, before narrowing back to signed 16-bit.
  int32_t mag=x<0 ? -x : x;
  if(mag>20000) {
    int32_t excess=mag-20000;
    mag=20000+2400*excess/(2400+excess);
  }
  return int16_t(x<0 ? -mag : mag);
}

// Mono duplicated on L/R. Limit the final mixed block, including custom WAVs.
// These are digital limits, not a measurement of speaker power.
constexpr int32_t peakLimit=22400, rmsLimit=15800;
inline void limitOutput(int16_t *frames,size_t count) {
  if(!count) return;
  int32_t peak=0;
  int64_t energy=0;
  for(size_t i=0;i<count;++i) {
    const int32_t x=frames[2*i],mag=x<0 ? -x : x;
    if(mag>peak) peak=mag;
    energy+=x*x;
  }
  const int64_t bound=int64_t(rmsLimit)*rmsLimit*count;
  if(peak<=peakLimit && energy<=bound) return;
  int32_t q=peak>peakLimit ? (peakLimit*32768)/peak : 32768;
  if(energy>bound) {
    int32_t rmsQ=int32_t(32768.f*sqrtf(float(bound)/float(energy)))-1;
    if(rmsQ<q) q=rmsQ;
  }
  for(size_t i=0;i<count;++i) {
    const int16_t scaled=int16_t(int32_t(frames[2*i])*q/32768);
    frames[2*i]=frames[2*i+1]=scaled;
  }
}

// Mix in a brief 1200 Hz tone at the current playback rate. Crossfading
// leaves headroom and keeps the existing chime / announcement in progress.
class KeyBeep {
  float time=0;
  bool active=false, sparkle=false;
public:
  void start(bool card=false){time=0;active=true;sparkle=card;}
  void stop(){active=false;}
  bool playing() const {return active;}
  int16_t mix(int16_t sample,uint32_t rate,uint8_t volume) {
    if(!active) return sample;
    const float duration=sparkle?.230f:.090f;
    // Three rising blips; each has its own attack and release.
    float local=time, len=duration, hz=1200.f;
    if(sparkle) {
      if(time<.060f) {len=.060f;hz=1050.f;}
      else if(time<.120f) {local-=.060f;len=.060f;hz=1410.f;}
      else {local-=.120f;len=.110f;hz=1830.f;}
    }
    const float env=fminf(1.f,fminf(local/.005f,(len-local)/.010f));
    const float tone=scaleTone(int32_t(20000.f*sinf(6.28318531f*hz*local)),volume);
    time+=1.f/float(rate);
    if(time>=duration) active=false;
    return int16_t(sample*(1.f-.75f*env)+tone*env);
  }
};
}
