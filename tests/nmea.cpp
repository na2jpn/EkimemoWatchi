#include <TinyGPSPlus.h>
#include "StationClock.h"
#include "GnssStart.h"
#include <cassert>
#include <cmath>
#include <iostream>
#include <string>
std::string sentence(const std::string &payload){
  unsigned char sum=0;for(char c:payload)sum^=c;
  char tail[8];snprintf(tail,sizeof(tail),"*%02X\r\n",sum);return "$"+payload+tail;
}
int main(){
  {
    TinyGPSPlus receiver;
    eki::GnssStart a;
    const uint32_t start=UINT32_MAX-200;
    a.reset(start);
    auto feed=[&](std::string bytes,uint32_t elapsed) {
      for(char c:bytes) a.observe(c,receiver.encode(c),start+elapsed);
    };
    feed("$GPGSV,1,1,01,04,60,100,99*00\r\n",50);
    assert(a.firstRx==a.waiting && a.signal(start+50)==0);
    feed(sentence("GPGSV,1,1,03,04,60,100,22,05,61,055,39,06,64,000,,0"),100);
    feed(sentence("BDGSV,1,1,01,04,60,100,18,0"),200);
    assert(a.firstRx==100 && a.signal(start+201u)==39);
    assert(!a.signal(start+4100u));
    assert(!a.command(start+8099u,7,true));
    assert(!a.command(start+8100u,7,false));
    assert(!a.command(start+8100u,0,true));
    assert(sentence("PCAS04,7")==a.command(start+8100u,7,true));
    assert(!a.command(start+300000u,7,true));
    assert(!a.allowBeep(false) && a.allowBeep(true));
    a.monitor(true,false);a.monitor(false,false);a.monitor(false,false);
    assert(a.gaps==1 && a.losses==0);
    a.record(start+11000u,true,false);
    a.record(start+13000u,true,true);
    a.monitor(true,true);a.monitor(true,false);a.monitor(true,false);
    assert(a.firstPosition==11000 && a.firstGood==13000 && a.allowBeep(false));
    assert(a.gaps==1 && a.losses==1);
    a.reset(start);
    feed(sentence("GLGSV,1,1,01,75,60,100,34,1"),100);
    assert(a.signal(start+100u)==34 && !a.command(start+9000u,7,true));
    assert(sentence("PCAS04,3")==a.command(start+9000u,3,true));
    a.reset(start);
    feed(sentence("GNGGA,030405.00,3549.70856,N,13948.20382,E,1,08,0.9,20.0,M,30.0,M,,"),100);
    a.record(start+100u,true,true);
    assert(!a.command(start+9500u,7,true));
    std::cout<<"PASS startup timers, signal, checksums, search modes, loss counters, beep gating\n";
  }
  TinyGPSPlus gps;
  for(char c:sentence("GNRMC,030405.00,A,3549.70856,N,13948.20382,E,0.0,0.0,141226,,,A"))gps.encode(c);
  for(char c:sentence("GNGGA,030405.00,3549.70856,N,13948.20382,E,1,08,0.9,20.0,M,30.0,M,,"))gps.encode(c);
  assert(gps.location.isValid()&&gps.satellites.isValid()&&gps.hdop.isValid());
  assert(std::abs(gps.location.lat()-35.828476)<.000001);
  assert(std::abs(gps.location.lng()-139.803397)<.000001);
  assert(gps.satellites.value()==8&&gps.hdop.hdop()==.9);
  assert(gps.date.year()==2026&&gps.date.month()==12&&gps.date.day()==14);
  eki::StationClock clock;
  char timeText[9];
  auto check=[&](const char* expected){clock.format(timeText);assert(std::string(timeText)==expected);};
  check("--:--:--");
  clock.sync(100,gps.time.value(),0);
  check("12:04:05");
  clock.tick(66100);
  check("12:05:11");
  clock.sync(66100,11111100,4000);
  check("12:05:11");
  clock.sync(UINT32_MAX-99,14595980,100);
  check("23:59:59");
  clock.tick(0);
  check("00:00:00");
  clock.sync(1000,15000400,0);
  check("00:00:04");
  std::cout<<"PASS GPS UTC to JST, loss, stale time, midnight, millis wrap, resync\n";
  unsigned long passed=gps.passedChecksum();
  std::string broken=sentence("GNRMC,030406.00,A,3540.00000,N,13940.00000,E,0.0,0.0,141226,,,A");broken[5]='X';
  for(char c:broken)gps.encode(c);
  assert(gps.passedChecksum()==passed&&gps.failedChecksum()>0);
  assert(std::abs(gps.location.lat()-35.828476)<.000001);
  std::cout<<"PASS GN talker RMC/GGA, Japanese coordinates, satellite count, HDOP, timestamp, bad checksum\n";
}
