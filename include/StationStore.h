#pragma once
#include <Arduino.h>
#include <SD_MMC.h>
#include <esp_heap_caps.h>
#include "Stations.h"
class StationStore {
  eki::Station *custom=nullptr;
  char *arena=nullptr;
  eki::XYZ *points=nullptr;
  size_t count=STATION_COUNT;
  const eki::Station *records=STATIONS;
public:
  bool usingSd=false;
  bool mapMode=true;
  const char *issue="";
  bool begin(bool sdReady,bool useMap,void (*pump)()=nullptr) {
    if(sdReady&&SD_MMC.exists("/ekimemo/stations.csv")) loadCsv(pump);
    mapMode=useMap;
    if(mapMode) return true;
    points=static_cast<eki::XYZ*>(heap_caps_malloc(count*sizeof(eki::XYZ),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    if(!points) points=static_cast<eki::XYZ*>(malloc(count*sizeof(eki::XYZ)));
    if(!points) {issue="駅データ用メモリ不足";return false;}
    for(size_t i=0;i<count;++i) points[i]=eki::xyz(records[i].lat,records[i].lon);
    return true;
  }
  size_t size() const {return (mapMode||points)?count:0;}
  const eki::Station &get(size_t i) const {return records[i];}
  size_t nearest(double lat,double lon) const {
    if(mapMode) return eki::nearestMap(records,count,lat,lon);
    return points?eki::nearest(points,count,lat,lon):eki::NONE;
  }
private:
  void loadCsv(void (*pump)()) {
    File f=SD_MMC.open("/ekimemo/stations.csv",FILE_READ);
    if(!f||f.size()<25||f.size()>4000000) {issue="SD駅データ不正: 内蔵使用";return;}
    size_t capacity=0;
    while(f.available()) {
      if(f.read()=='\n' && (++capacity&127)==0 && pump) pump();
    }
    ++capacity;f.seek(0);
    if(capacity<2||capacity>20002) {issue="SD駅データ件数不正";return;}
    custom=static_cast<eki::Station*>(heap_caps_malloc(capacity*sizeof(eki::Station),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    arena=static_cast<char*>(heap_caps_malloc(f.size()+1,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    if(!custom||!arena) {issue="SD駅データ用メモリ不足";cleanup();return;}
    char line[1024];char *dest=arena;size_t n=0;bool valid=true,header=false;
    while(f.available()) {
      size_t len=f.readBytesUntil('\n',line,sizeof(line)-1);line[len]=0;
      if(len==sizeof(line)-1) {valid=false;break;}
      if(len&&line[len-1]=='\r') line[--len]=0;
      if(!len) continue;
      if(!header) {header=true;if(strcmp(line,"code,name,kana,lat,lon")) valid=false;if(!valid)break;continue;}
      char *p[5];if(!eki::csvFields(line,p)) {valid=false;break;}
      char *end=nullptr;unsigned long code=strtoul(p[0],&end,10);
      if(!p[0][0]||*end||!code||code>UINT32_MAX||!p[1][0]||strlen(p[1])>191||strlen(p[2])>191) {valid=false;break;}
      double lat=strtod(p[3],&end);if(!p[3][0]||*end||!std::isfinite(lat)||lat<20||lat>50) {valid=false;break;}
      double lon=strtod(p[4],&end);if(!p[4][0]||*end||!std::isfinite(lon)||lon<120||lon>155) {valid=false;break;}
      // Require stable increasing codes; this also rejects duplicates.
      if(n&&code<=custom[n-1].code) {valid=false;break;}
      custom[n].code=code;custom[n].lat=lat;custom[n].lon=lon;
      custom[n].name=dest;strcpy(dest,p[1]);dest+=strlen(dest)+1;
      custom[n].kana=dest;strcpy(dest,p[2]);dest+=strlen(dest)+1;++n;
      if((n&127)==0) {if(pump) pump();delay(1);}
    }
    if(valid&&n) {records=custom;count=n;usingSd=true;}
    else {issue="SD駅データ不正: 内蔵使用";cleanup();}
  }
  void cleanup() {free(custom);free(arena);custom=nullptr;arena=nullptr;}
};
