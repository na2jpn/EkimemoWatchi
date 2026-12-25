#include "Navigation.h"
#include "Dimmer.h"
#include <cassert>
#include <cstring>
#include <iostream>
#include <vector>
#include <fstream>
#include <string>
#include "Stations.h"
struct Reader {
  std::vector<uint8_t> bytes;size_t at=0;
  size_t size(){return bytes.size();}
  bool seek(size_t n){at=n;return n<=bytes.size();}
  size_t read(uint8_t *to,size_t n){size_t got=std::min(n,bytes.size()-at);memcpy(to,bytes.data()+at,got);at+=got;return got;}
};
void push16(std::vector<uint8_t>&b,uint16_t v){b.push_back(v&255);b.push_back(v>>8);}
void push32(std::vector<uint8_t>&b,uint32_t v){for(int i=0;i<4;i++) b.push_back((v>>(i*8))&255);}
Reader wav() {
  Reader r;auto &b=r.bytes;push32(b,0x46464952);push32(b,40);push32(b,0x45564157);
  push32(b,0x20746d66);push32(b,16);push16(b,1);push16(b,1);push32(b,22050);
  push32(b,44100);push16(b,2);push16(b,16);push32(b,0x61746164);push32(b,4);push32(b,0);return r;
}
int main() {
  using namespace eki;
  assert(distance(35,139,35,139)==0);
  assert(std::abs(distance(0,0,0,1)-111194.9266)<.1);
  assert(std::isfinite(distance(0,0,0,180)));
  std::vector<XYZ> p;for(auto &s:STATIONS)p.push_back(xyz(s.lat,s.lon));
  // Rounded samples along Route 4, derived from GSI experimental_bvmap.
  // Only the two unwanted stations are observations, not the exact GPS track.
  auto compare=[&](double lat,double lon,const char *legacy,const char *map) {
    const auto &a=STATIONS[nearest(p.data(),p.size(),lat,lon)];
    const auto &b=STATIONS[nearestMap(STATIONS,p.size(),lat,lon)];
    assert(std::string(a.name)==legacy && std::string(b.name)==map);
    assert(stationScoreM(true,lat,lon,b)<=stationScoreM(true,lat,lon,a));
  };
  compare(35.758593,139.802612,"小菅","北千住");
  compare(35.759455,139.802877,"小菅","五反野");
  compare(35.784804,139.802936,"西新井","梅島");
  compare(35.785880,139.802901,"竹ノ塚","梅島");
  compare(35.759039,139.812935,"小菅","小菅");
  compare(35.777323,139.790372,"西新井","西新井");
  compare(35.828476,139.803397,"草加","草加");
  // Boso Peninsula: differences between metrics, not verified check-ins.
  compare(35.378680,139.941911,"木更津","祇園(千葉)");
  compare(35.353216,139.920362,"君津","木更津");
  compare(35.119909,140.127332,"安房天津","安房鴨川");
  compare(35.148411,140.294557,"勝浦","鵜原");
  Dimmer dim;
  assert(dim.level(-1,140)==24 && dim.level(0,140)==24);
  assert(dim.level(6*3600-1,140)==24 && dim.level(6*3600,140)==140);
  assert(dim.level(17*3600-1,140)==140 && dim.level(17*3600,140)==24);
  dim.cycleNight();assert(dim.level(0,140)==40 && dim.level(0,20)==20);
  dim.cycleNight();assert(dim.level(0,140)==8 && dim.level(36000,140)==140);
  dim.start=dim.end;assert(!dim.dim(0) && !dim.dim(-1));
  dim.start=1;assert(dim.dim(3600) && !dim.dim(0) && !dim.dim(21600));
  Navigation shorter;
  shorter.configureTiming(true,-1);
  assert(shorter.update(0,true,1,0,0)==Event::None);
  assert(shorter.update(999,true,1,0,0)==Event::None);
  assert(shorter.update(1000,true,1,0,0)==Event::Enter);
  assert(shorter.update(2000,true,2,20,40)==Event::None);
  assert(shorter.update(3000,true,1,10,10)==Event::None && shorter.current==1);
  shorter.configureTiming(true,2000);assert(shorter.settleMs==2000);
  shorter.configureTiming(false,500);assert(shorter.settleMs==2000);
  shorter.settleMs=3500;shorter.configureTiming(true,-1);assert(shorter.settleMs==3500);
  size_t soka=nearest(p.data(),p.size(),35.828476,139.803397);
  assert(STATIONS[soka].code==2100216);
  size_t tokyo=nearest(p.data(),p.size(),35.681236,139.767125);
  assert(std::string(STATIONS[tokyo].name)=="東京");
  Navigation n;
  assert(n.update(0,true,soka,100,100)==Event::None);
  assert(n.update(1999,true,soka,100,100)==Event::None);
  assert(n.update(2000,true,soka,100,100)==Event::Enter);
  assert(n.update(301999,true,soka,100,100)==Event::None);
  assert(n.update(302000,true,soka,100,100)==Event::Repeat);
  assert(n.update(601999,true,soka,100,100)==Event::None);
  assert(n.update(602000,true,soka,100,100)==Event::Repeat);
  assert(n.update(722000,false,soka,100,100)==Event::None);
  assert(n.current==soka);
  // Lost GPS interrupts the new-station settlement timer.
  assert(n.update(723000,true,tokyo,100,200)==Event::None);
  n.update(724000,false,NONE,0,0);
  assert(n.update(725000,true,tokyo,100,200)==Event::None);
  assert(n.update(727000,true,tokyo,100,200)==Event::Enter);
  // Ten-metre hysteresis: a nearly equal competitor does not flip the area.
  assert(n.update(728000,true,soka,100,109)==Event::None&&n.current==tokyo);
  n.update(729000,true,soka,100,120);
  n.update(730000,true,tokyo,100,100);
  assert(n.update(731000,true,soka,100,120)==Event::None);
  assert(n.update(733000,true,soka,100,120)==Event::Enter);
  // millis() wraparound, including repeat timer.
  Navigation w;uint32_t start=UINT32_MAX-999;
  w.update(start,true,0,1,1);
  assert(w.update(start+uint32_t(2000),true,0,1,1)==Event::Enter);
  assert(w.update(start+uint32_t(302000),true,0,1,1)==Event::Repeat);
  Navigation oldCard;
  oldCard.setRepeatSeconds(360,true);
  oldCard.update(0,true,soka,0,0);
  assert(oldCard.update(2000,true,soka,0,0)==Event::Enter);
  assert(oldCard.update(302000,false,NONE,0,0)==Event::None);
  assert(oldCard.update(303000,true,soka,0,0)==Event::Repeat);
  assert(oldCard.update(602000,true,tokyo,0,100)==Event::None);
  assert(oldCard.update(604000,true,tokyo,0,100)==Event::Enter);
  assert(oldCard.update(903999,true,tokyo,0,0)==Event::None);
  assert(oldCard.update(904000,true,tokyo,0,0)==Event::Repeat);
  oldCard.setRepeatSeconds(360,false);
  assert(oldCard.update(1204000,true,tokyo,0,0)==Event::None);
  assert(oldCard.update(1264000,true,tokyo,0,0)==Event::Repeat);
  WavInfo info;Reader valid=wav();assert(parseWav(valid,info)&&info.rate==22050&&info.bytes==4);
  Reader truncated=wav();truncated.bytes.pop_back();assert(!parseWav(truncated,info));
  Reader bad=wav();bad.bytes[20]=3;assert(!parseWav(bad,info)); // float PCM is unsupported
  bad=wav();bad.bytes[34]=24;assert(!parseWav(bad,info));
  bad=wav();bad.bytes[40]=255;assert(!parseWav(bad,info));
  bad=wav();bad.bytes[22]=9;assert(!parseWav(bad,info));
  // Ancillary chunks and odd-length padding are accepted.
  bad=wav();std::vector<uint8_t> extra;push32(extra,0x4b4e554a);push32(extra,1);extra.push_back(7);extra.push_back(0);
  bad.bytes.insert(bad.bytes.begin()+12,extra.begin(),extra.end());bad.bytes[4]+=extra.size();
  assert(parseWav(bad,info)&&info.offset==54);
  char quoted[]="42,\"A,\"\"B\"\"\",kana,35.5,139.2";char *f[5];
  assert(csvFields(quoted,f)&&std::string(f[1])=="A,\"B\""&&std::string(f[4])=="139.2");
  char shortRow[]="42,a,b,35";assert(!csvFields(shortRow,f));
  char extraRow[]="42,a,b,35,139,unexpected";assert(!csvFields(extraRow,f));
  char unclosed[]="42,\"abc,b,35,139";assert(!csvFields(unclosed,f));
  char empty[]="42,a,,35,139";assert(csvFields(empty,f)&&!*f[2]);
  std::ifstream csv("sdcard/ekimemo/stations.csv");std::string row;
  assert(csv.good());std::getline(csv,row);size_t csvCount=0;
  while(std::getline(csv,row)) {
    if(!row.empty()&&row.back()=='\r')row.pop_back();
    std::vector<char> b(row.begin(),row.end());b.push_back(0);
    assert(csvFields(b.data(),f));assert(std::stoul(f[0])==STATIONS[csvCount].code);
    assert(std::string(f[1])==STATIONS[csvCount].name);++csvCount;
  }
  assert(csvCount==STATION_COUNT);
  for(size_t i=0;i<STATION_COUNT;++i) {
    assert(STATIONS[i].lat>=20&&STATIONS[i].lat<=50&&STATIONS[i].lon>=120&&STATIONS[i].lon<=155);
    assert(STATIONS[i].name[0]);if(i)assert(STATIONS[i].code>STATIONS[i-1].code);
  }
  std::cout<<"PASS navigation, GPS loss, hysteresis, repeat, millis wrap, nearest station, WAV validation, CSV parsing, "<<STATION_COUNT<<" station records\n";
}
