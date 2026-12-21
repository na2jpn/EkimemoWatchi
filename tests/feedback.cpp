#include "Feedback.h"
#include <cassert>
#include <algorithm>
#include <iostream>
#include <fstream>
#include <vector>
#include <iterator>
#include "Navigation.h"

int main(){
  using namespace eki;
  Feedback f;
  const uint32_t t=UINT32_MAX-800;
  f.show(Panel::Volume,t);
  f.expire(t+2499u);
  assert(f.panel==Panel::Volume);
  f.show(Panel::Voice,t+2499u);
  f.expire(t+2500u);
  assert(f.panel==Panel::Voice);
  f.show(Panel::Bell,t+2501u);
  f.expire(t+5001u);
  assert(f.dirty && f.panel==Panel::None);
  for(int s=-32768;s<=32767;++s){
    assert(scalePcm(s,0)==0);
    assert(std::abs(int(scalePcm(s,100)))<=24576);
  }
  std::ifstream wav("sdcard/ekimemo/audio/2100216.wav",std::ios::binary);
  std::vector<uint8_t> b((std::istreambuf_iterator<char>(wav)),{});
  assert(b.size()>44 && u32(b.data()+36)==0x61746164);
  double oldPower=0,newPower=0;
  for(size_t i=44;i+1<b.size();i+=2){
    int sample=int16_t(u16(b.data()+i));
    int old=sample*70/400, adjusted=scalePcm(sample,70);
    oldPower+=old*old;newPower+=adjusted*adjusted;
  }
  double ratio=sqrt(newPower/oldPower);
  assert(ratio>2.99 && ratio<3.02);
  std::cout<<"Soka 70% PCM RMS ratio: "<<ratio<<" ("<<20*log10(ratio)<<" dB)\n";
  for(int rate:{8000,16000,22050,44100,48000}) {
    int previous=0;
    for(int volume:{0,5,10,30,70,100}){
      KeyBeep beep;beep.start();
      KeyBeep overlay;overlay.start();
      int count=0,peak=0;
      while(beep.playing()){
        int s=beep.mix(0,rate,volume);
        peak=std::max(peak,std::abs(s));
        int mixed=overlay.mix(scalePcm(s<0?-32768:32767,volume),rate,volume);
        assert(std::abs(mixed)<=24576);
        ++count;assert(count<rate/10);
      }
      assert(overlay.mix(137,rate,volume)==137);
      assert(std::abs(count-rate*.09)<2);
      if(volume)assert(peak>previous);else assert(peak==0);
      previous=peak;
    }
  }
  std::cout<<"PASS panel timeout, restart, rollover, mute, beep length, level, mixing\n";
}
