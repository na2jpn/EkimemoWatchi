#include "Feedback.h"
#include <cassert>
#include <algorithm>
#include <iostream>
#include <fstream>
#include <vector>
#include <iterator>
#include "Navigation.h"

double checkBlock(int16_t *stereo,size_t count) {
  eki::limitOutput(stereo,count);
  double power=0;
  for(size_t i=0;i<count;i++) {
    int x=stereo[2*i];
    assert(x==stereo[2*i+1] && std::abs(x)<=22400);
    power+=double(x)*x;
  }
  assert(power<=15800.*15800*count);
  return power;
}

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
    assert(std::abs(int(scalePcm(s,100)))<=22400);
    assert(scalePcm(s,20)==s*3*20/400);
  }
  int16_t stereo[512];
  for(size_t length:{1,9,128,256}) {
    for(int i=0;i<512;i++) stereo[i]=(i&2)?32767:-32768;
    checkBlock(stereo,length);
    assert(std::abs(stereo[0])>=15790);
  }
  std::fill(stereo,stereo+512,0);
  stereo[10]=stereo[11]=32767;
  checkBlock(stereo,256);
  assert(stereo[10]>=22395);
  std::ifstream wav("sdcard/ekimemo/audio/2100216.wav",std::ios::binary);
  std::vector<uint8_t> b((std::istreambuf_iterator<char>(wav)),{});
  assert(b.size()>44 && u32(b.data()+36)==0x61746164);
  double oldPower=0,newPower=0;
  for(size_t start=44;start<b.size();start+=512) {
    size_t count=std::min(size_t(256),(b.size()-start)/2);
    for(size_t i=0;i<count;i++) {
      int sample=int16_t(u16(b.data()+start+2*i));
      int old=sample*3*70/400;
      oldPower+=old*old;
      stereo[2*i]=stereo[2*i+1]=scalePcm(sample,70);
    }
    newPower+=checkBlock(stereo,count);
  }
  double ratio=sqrt(newPower/oldPower);
  assert(ratio>1.97 && ratio<2.01);
  std::cout<<"Soka 70% PCM RMS ratio: "<<ratio<<" ("<<20*log10(ratio)<<" dB)\n";
  double previousPower=0;
  for(int vol=5;vol<=100;vol+=5) {
    double sum=0,oldSum=0;
    KeyBeep overlay;overlay.start();
    for(int pos=0;pos<13230;pos+=256) {
      int count=std::min(256,13230-pos);
      for(int i=0;i<count;i++) {
        const double frequencies[]={659.255,783.991,1046.502};
        int n=pos+i,t=n%4410;
        double env=std::min(1.,t/176.4)*std::min(1.,(4410-t)/882.);
        int raw=int(20000*env*sin(2*kPi*frequencies[n/4410]*n/22050));
        int old=raw*3*vol/400;oldSum+=old*old;
        stereo[i*2]=stereo[i*2+1]=scaleTone(raw,vol);
      }
      sum+=checkBlock(stereo,count);
      for(int i=0;i<count;++i)
        stereo[2*i]=stereo[2*i+1]=overlay.mix(stereo[2*i],22050,vol);
      checkBlock(stereo,count);
    }
    assert(sum>previousPower);previousPower=sum;
    if(vol==70) assert(sqrt(sum/oldSum)>1.99 && sqrt(sum/oldSum)<2.01);
    if(vol==70||vol==100)
      std::cout<<"Chime "<<vol<<"%: "<<sqrt(sum/oldSum)<<"x, RMS "<<sqrt(sum/13230)<<"\n";
  }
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
        stereo[2*(count%256)]=stereo[2*(count%256)+1]=mixed;
        if(count%256==255) checkBlock(stereo,256);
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
