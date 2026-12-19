#include <TinyGPSPlus.h>
#include "StationClock.h"
#include <cassert>
#include <cmath>
#include <iostream>
#include <string>
std::string sentence(const std::string &payload){
  unsigned char sum=0;for(char c:payload)sum^=c;
  char tail[8];snprintf(tail,sizeof(tail),"*%02X\r\n",sum);return "$"+payload+tail;
}
int main(){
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
