#pragma once
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
namespace eki {
constexpr size_t NONE=static_cast<size_t>(-1);
constexpr double kPi=3.14159265358979323846;
inline bool csvFields(char *s,char *out[5]) {
  char *r=s,*w=s;
  for(int i=0;i<5;++i) {
    out[i]=w;bool quoted=*r=='"';if(quoted) ++r;
    while(*r) {
      if(quoted&&*r=='"') {
        ++r;if(*r=='"') {*w++=*r++;continue;} quoted=false;
        if(*r&&*r!=',') return false;
        break;
      }
      if(!quoted&&*r==',') break;
      *w++=*r++;
    }
    if(quoted) return false;
    bool comma=*r==',';if(comma) ++r;*w++=0;
    if((i<4&&!comma)||(i==4&&comma)) return false;
  }
  return !*r;
}
inline uint32_t elapsed(uint32_t now,uint32_t then) { return now-then; }
inline double distance(double a,double b,double c,double d) {
  const double p=(c-a)*kPi/180, q=(d-b)*kPi/180;
  double h=std::sin(p/2)*std::sin(p/2)+std::cos(a*kPi/180)*std::cos(c*kPi/180)*std::sin(q/2)*std::sin(q/2);
  h=std::fmax(0.,std::fmin(1.,h));
  return 12742000.*std::asin(std::sqrt(h));
}
struct Station { uint32_t code; float lat,lon; const char *name,*kana; };
struct XYZ { float x,y,z; };
inline XYZ xyz(double lat,double lon) {
  double p=lat*kPi/180, l=lon*kPi/180;
  return {float(std::cos(p)*std::cos(l)),float(std::cos(p)*std::sin(l)),float(std::sin(p))};
}
// Squared chord distance avoids acos and retains precision near nearby stations.
inline size_t nearest(const XYZ *items,size_t n,double lat,double lon) {
  XYZ p=xyz(lat,lon); double best=std::numeric_limits<double>::infinity();size_t at=NONE;
  for(size_t i=0;i<n;++i) {
    double x=double(items[i].x)-p.x,y=double(items[i].y)-p.y,z=double(items[i].z)-p.z;
    double s=x*x+y*y+z*z; if(s<best) {best=s;at=i;}
  }
  return at;
}
// Map-style Voronoi cells: latitude and longitude have equal weight.
// The common scale expresses the hysteresis in latitude-equivalent metres,
// not a physical distance to the station. Only used for the Japan dataset.
inline double mapScore(double lat,double lon,const Station &s) {
  const double dy=lat-s.lat,dx=lon-s.lon;
  return dx*dx+dy*dy;
}
inline size_t nearestMap(const Station *items,size_t n,double lat,double lon) {
  double best=std::numeric_limits<double>::infinity();
  size_t at=NONE;
  for(size_t i=0;i<n;++i) {
    const double score=mapScore(lat,lon,items[i]);
    if(score<best) {best=score;at=i;}
  }
  return at;
}
inline double stationScoreM(bool mapMode,double lat,double lon,const Station &s) {
  return mapMode ? std::sqrt(mapScore(lat,lon,s))*(6371000.*kPi/180.)
                 : distance(lat,lon,s.lat,s.lon);
}
enum class Event { None, Enter, Repeat };
class Navigation {
public:
  uint32_t settleMs=2000,repeatMs=300000;
  // Old SD packs specify 2000 ms. Retain custom values and make the
  // map-mode override explicit so the old delay can also be selected.
  void configureTiming(bool mapMode,int mapSettleMs) {
    if(!mapMode) return;
    if(mapSettleMs>=0) settleMs=uint32_t(mapSettleMs);
    else if(settleMs==2000) settleMs=1000;
  }
  void setRepeatSeconds(double seconds,bool legacy) {
    if(seconds>=30 && seconds<=3600) {
      // The original nationwide SD pack ships with repeat_seconds=360.
      repeatMs=legacy && seconds==360 ? 300000 : uint32_t(seconds*1000);
    }
  }
  double marginM=10.;
  size_t current=NONE;
  Event update(uint32_t now,bool valid,size_t closest,double closestM,double currentM) {
    if(!valid || closest==NONE) { candidate=NONE;return Event::None; }
    if(closest!=current && (current==NONE || currentM-closestM>=marginM)) {
      if(candidate!=closest) {candidate=closest;candidateAt=now;return Event::None;}
      if(elapsed(now,candidateAt)>=settleMs) {
        current=closest;candidate=NONE;announcedAt=now;announced=true;return Event::Enter;
      }
      return Event::None;
    }
    candidate=NONE;
    if(current!=NONE && announced && elapsed(now,announcedAt)>=repeatMs) {
      announcedAt=now;return Event::Repeat;
    }
    return Event::None;
  }
private:
  size_t candidate=NONE;
  uint32_t candidateAt=0,announcedAt=0;
  bool announced=false;
};
struct WavInfo {uint16_t channels=0,bits=0;uint32_t rate=0,offset=0,bytes=0;};
inline uint16_t u16(const uint8_t *p) {return uint16_t(p[0])|(uint16_t(p[1])<<8);}
inline uint32_t u32(const uint8_t *p) {return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
// Generic random access reader: size(), seek(), read(uint8_t*,size_t).
template<class Reader> bool parseWav(Reader &r,WavInfo &w) {
  uint8_t h[16]; w={};
  if(r.size()<12 || !r.seek(0) || r.read(h,12)!=12) return false;
  if(u32(h)!=0x46464952 || u32(h+8)!=0x45564157) return false;
  bool fmt=false,data=false;uint32_t block=0;
  uint64_t end=uint64_t(u32(h+4))+8;
  if(end>r.size() || end<12) return false;
  for(uint64_t at=12;at+8<=end;) {
    if(!r.seek(at) || r.read(h,8)!=8) return false;
    uint32_t kind=u32(h),len=u32(h+4);uint64_t body=at+8;
    if(body+len>end) return false;
    if(kind==0x20746d66) {
      if(len<16 || r.read(h,16)!=16 || u16(h)!=1) return false;
      w.channels=u16(h+2);w.rate=u32(h+4);block=u16(h+12);w.bits=u16(h+14);fmt=true;
    } else if(kind==0x61746164 && !data) {w.offset=body;w.bytes=len;data=true;}
    at=body+len+(len&1);
    if(fmt&&data) break;
  }
  return fmt&&data&&w.bits==16&&(w.channels==1||w.channels==2)&&
    w.rate>=8000&&w.rate<=48000&&block==w.channels*2&&w.bytes>0&&w.bytes%block==0;
}
}
