#pragma once
#include <stdint.h>

namespace eki {
struct Profile {
  enum { Normal, Listen, Legacy, Count };
  uint8_t active=Normal,next=Normal;
  void begin(uint8_t saved,bool allowTx) {
    active=next=(saved<Count?saved:(allowTx?Normal:Listen));
  }
  bool optimize() const {return active!=Listen;}
  uint8_t constellation() const {return active==Legacy?7:0;}
  char letter() const {return 'A'+active;}
  static const char *name(uint8_t id) {
    return id==Normal?"A 通常":id==Listen?"B 受信専用":"C 3系比較";
  }
};
// The L76K may have kept its previous speed through an ESP-only restart.
// The protocol does not guarantee ACKs: verify baud by fresh RMC/GGA data.
constexpr uint32_t gpsBauds[]={9600,115200,38400,57600,19200,4800};
struct GnssLink {
  enum Action { Idle, Rate, Filter, Boost, Restore, Scan };
  enum Stage { Start, IntervalSent, FilterSent, TryingFast, Done };
  Stage stage=Start;
  bool locked=false,received=false;
  uint8_t index=0,original=0;
  uint32_t changed=0,lastFrame=0,lastCommand=0;
  uint32_t baud() const { return gpsBauds[index]; }
  void begin(uint32_t now) { *this=GnssLink(); changed=now; }
  static const char *message(Action a) {
    switch(a) {
      case Rate: return "$PCAS02,1000*2E\r\n";
      case Filter: return "$PCAS03,1,0,0,3,1,0,0,0,0,0,,,0,0*01\r\n";
      case Boost: return "$PCAS01,5*19\r\n";
      default: return nullptr;
    }
  }
  bool fresh(uint32_t now) const { return received && now-lastFrame<4000; }
  Action poll(uint32_t now,bool frame,bool optimize) {
    if(frame) {
      received=locked=true;lastFrame=now;
      if(stage==TryingFast) stage=Done;
    }
    if(stage==TryingFast) {
      if(now-changed<2800) return Idle;
      index=original;changed=now;stage=Done;
      return Restore;
    }
    if((!locked && now-changed>=3500) || (locked && now-lastFrame>=6000)) {
      index=(index+1)%(sizeof(gpsBauds)/sizeof(*gpsBauds));
      received=locked=false;changed=now;
      return Scan;
    }
    if(!optimize || !locked || !fresh(now) || stage==Done) return Idle;
    if(stage==Start) {
      lastCommand=now;stage=IntervalSent;return Rate;
    }
    if(now-lastCommand<300) return Idle;
    if(stage==IntervalSent) {
      lastCommand=now;stage=FilterSent;return Filter;
    }
    // Only switch after at least one new valid sentence after filtering.
    if(!frame) return Idle;
    if(baud()==115200) {stage=Done;return Idle;}
    original=index;index=1;locked=false;changed=now;
    stage=TryingFast;
    return Boost;
  }
};

struct RxStats {
  uint32_t start=0,bytes=0,bps=0,backlog=0;
  void newSpeed(uint32_t now) { start=now;bytes=0;bps=0; }
  void sample(uint32_t now,uint32_t queued,uint32_t read) {
    if(queued>backlog) backlog=queued;
    bytes+=read;
    uint32_t dt=now-start;
    if(dt>=5000) {
      bps=uint32_t(uint64_t(bytes)*1000/dt);
      start=now;bytes=0;
    }
  }
};
}
