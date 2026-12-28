#pragma once
#include <cstdint>
#include <cstddef>
#include "Navigation.h"

namespace eki {
// The top 25 lines are reserved for the live GPS icon and clock.
struct CharacterCard {
  static constexpr size_t width=314, height=144, count=width*height;
  static constexpr uint32_t delayMs=5000;
  uint16_t *pixels=nullptr, *alternate=nullptr;
  uint8_t stage=0; // 0: sign, 1: first portrait, 2: silent rotation
  bool second=false;
  uint32_t code=0, started=0, lastAnnouncement=0;
  bool pending=false, visible=false, arrival=false;

  void begin(uint32_t station,uint32_t now,bool entered,bool enabled) {
    stage=0;second=false;code=station;started=lastAnnouncement=now;arrival=entered;pending=enabled;visible=false;
  }
  bool due(uint32_t now) const {
    return pending && elapsed(now,started)>=(stage==0?delayMs:stage==1?10000u:30000u);
  }

  template<typename Reader>
  bool decode(Reader &f,uint16_t band) {
    uint32_t h[3]; // little endian: EKC1, station code, FNV-1a of pixel bytes
    if(!pixels || f.size()!=sizeof(h)+count*2 ||
       f.read(reinterpret_cast<uint8_t*>(h),sizeof(h))!=sizeof(h) ||
       h[0]!=0x31434b45u || h[1]!=code) return false;
    uint32_t hash=2166136261u;
    auto data=reinterpret_cast<uint8_t*>(pixels);
    for(size_t offset=0;offset<count*2;) {
      size_t size=count*2-offset;
      if(size>4096) size=4096;
      if(f.read(data+offset,size)!=size) return false;
      for(size_t i=0;i<size;++i) hash=(hash^data[offset+i])*16777619u;
      offset+=size;
    }
    if(hash!=h[2]) return false;
    for(size_t i=0;i<count;++i) if(pixels[i]==1) pixels[i]=band;
    return true;
  }
};
}
