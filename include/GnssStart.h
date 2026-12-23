#pragma once
#include <stdint.h>
#include <string.h>

namespace eki {
// Observe only checksum-validated sentences. GGA counts satellites used,
// whereas GSV can report signal levels before a position exists.
struct GnssStart {
  static constexpr uint32_t waiting=UINT32_MAX;
  uint32_t start=0,firstRx=waiting,firstPosition=waiting,firstGood=waiting;
  bool requested=false,glonass=false;
  bool connected=false,usable=false;
  uint32_t gaps=0,losses=0;
  uint8_t peak=0;
  uint32_t peakAt=0;
  char line[112]={};
  unsigned len=0;
  uint32_t navFrames=0;
  void reset(uint32_t now) { *this=GnssStart(); start=now; }
  void observe(char c,bool valid,uint32_t now) {
    if(c=='$') len=0;
    if(len<sizeof(line)-1) line[len++]=c;
    if(!valid || len<9 || len>=sizeof(line)-1 || line[0]!='$') return;
    line[len]=0;
    if(line[1]=='G' && strchr("PNABL",line[2]) && (!strncmp(line+3,"GGA,",4) || !strncmp(line+3,"RMC,",4))) {
      if(firstRx==waiting) firstRx=now-start;
      ++navFrames;
    }
    if(strncmp(line+3,"GSV,",4)) return;
    if(line[1]=='G' && line[2]=='L') glonass=true;
    unsigned field=0;
    for(const char *p=line;*p && *p!='*';++p) {
      if(*p!=',') continue;
      ++field;
      if(field<7 || field>19 || field%4!=3) continue;
      unsigned level=0;
      const char *q=p+1;
      while(*q>='0' && *q<='9' && level<100) level=10*level+(*q++-'0');
      if((*q==',' || *q=='*') && level>0 && level<=99 && level>=signal(now)) {
        peak=level;peakAt=now;
      }
    }
  }
  uint8_t signal(uint32_t now) const { return now-peakAt<4000 ? peak : 0; }
  void record(uint32_t now,bool position,bool good) {
    if(position && firstPosition==waiting) firstPosition=now-start;
    if(good && firstGood==waiting) firstGood=now-start;
  }
  void monitor(bool stream,bool good) {
    if(connected && !stream) ++gaps;
    if(usable && !good) ++losses;
    connected=stream;usable=good;
  }
  bool allowBeep(bool duringSearch) const {
    return duringSearch || firstGood!=waiting;
  }
  // Only try an expanded search once, while still acquiring. No PCAS00
  // (save) or PCAS10 (restart). UART optimization is separate.
  const char *command(uint32_t now,uint8_t mode,bool receiving) {
    if(!receiving || requested || firstRx==waiting || now-start<firstRx+8000u ||
       firstPosition!=waiting || (mode!=3 && mode!=7) || (mode==7 && glonass)) return nullptr;
    requested=true;
    return mode==7 ? "$PCAS04,7*1E\r\n" : "$PCAS04,3*1A\r\n";
  }
};
}
