#include <utility>
#include <Arduino.h>
#include <Preferences.h>
#include <TinyGPSPlus.h>
#include <WiFi.h>
#include "BoardPins.h"
#include "Display.h"
#include "StationStore.h"
#include "AudioPlayer.h"
#include "StationRegions.h"
#include "StationClock.h"
#include "Dimmer.h"
#include "GnssStart.h"
#include "GnssLink.h"
#include <atomic>
#include "Feedback.h"
#include "TitleScreen.h"
#include "NozomiScreen.h"
#include "CharacterCard.h"
#include "CardPack.h"
#include <esp_ota_ops.h>

static const char *VERSION="0.2.9-pre1";
eki::GnssStart acquisition;
uint32_t titleStarted=0;
eki::Feedback feedback;
eki::StationClock stationClock;
Display lcd;
StationStore stations;
AudioPlayer audio;
TinyGPSPlus gps;
HardwareSerial gnss(1);
Preferences prefs;
eki::Navigation navigation;
struct Settings {
  uint8_t volume=30,brightness=140,rotation=1;
  uint32_t screenMs=180000;
  eki::Dimmer dimmer;
  bool mapMode=true;
  int mapSettleMs=-1;
  bool allowMode=true;
  bool beepDuringSearch=false,optimizeUart=true;
} settings;
bool sdReady=false,stationReady=false,screenOn=true,menu=false,startupAudioPending=true;
bool bell=false,voice=false,fix=false,prefsDirty=false,gpsResetting=false;
uint8_t menuAt=0;
uint32_t lastWake=0,lastUi=0,settingAt=0,lastPoll=0,resetAt=0;
eki::GnssLink linkGps;
eki::Profile profile;
bool view60=false;
constexpr int menuCount=12;
eki::RxStats rxStats;
std::atomic<uint32_t> fifoErrors{0},rxFull{0};
size_t nearestNow=eki::NONE;
double latitude=0,longitude=0,currentDistance=0;
String notice="起動中",serialLine;
void applyBrightness() {
  const auto level=settings.dimmer.level(stationClock.seconds(),settings.brightness);
  if(screenOn && lcd.getBrightness()!=level) lcd.setBrightness(level);
}
void wake() {lastWake=millis();screenOn=true;applyBrightness();}
void changedSettings() {prefsDirty=true;settingAt=millis();audio.setVolume(settings.volume);wake();}
void saveSettings() {
  prefs.putUChar("volume",settings.volume);prefs.putUChar("light",settings.brightness);
  prefs.putUChar("nightLight",settings.dimmer.night);
  prefs.putUChar("rotation",settings.rotation);prefsDirty=false;
}
static uint32_t bandRGB[]={0x65ad34,0x008044,0xf18300,0x0068a9,0x00a4d9,0xdb3327};
uint8_t regionOf(uint32_t code) {
  size_t lo=0,hi=STATION_COUNT;
  while(lo<hi){size_t m=lo+(hi-lo)/2;if(STATIONS[m].code<code)lo=m+1;else hi=m;}
  return lo<STATION_COUNT&&STATIONS[lo].code==code?REGION_BY_INDEX[lo]:1;
}
void loadConfig() {
  if(!sdReady) return;
  File f=SD_MMC.open("/ekimemo/config.ini",FILE_READ);if(!f) return;
  while(f.available()) {
    String row=f.readStringUntil('\n');row.trim();if(!row.length()||row[0]=='#') continue;
    int eq=row.indexOf('=');if(eq<0) continue;
    String key=row.substring(0,eq),val=row.substring(eq+1);key.trim();val.trim();
    const char *keys[]={"color_hokkaido","color_east","color_central","color_west","color_shikoku","color_kyushu"};
    for(unsigned i=0;i<6;i++) if(key==keys[i] && val.length()==6 && strspn(val.c_str(),"0123456789abcdefABCDEF")==6)
      bandRGB[i]=strtoul(val.c_str(),nullptr,16);
    char *end=nullptr;double v=strtod(val.c_str(),&end);if(!val.length()||*end||!std::isfinite(v)) continue;
    if(key=="station_map" && (v==0 || v==1)) settings.mapMode=v==1;
    if(v>=0 && v<=23 && v==int(v)) {
      if(key=="night_start") settings.dimmer.start=uint8_t(v);
      if(key=="night_end") settings.dimmer.end=uint8_t(v);
    }
    if(key=="switch_margin_m"&&v>=0&&v<=100) navigation.marginM=v;
    if(key=="map_settle_ms"&&v>=0&&v<=10000) settings.mapSettleMs=int(v);
    if(key=="settle_ms"&&v>=0&&v<=10000) navigation.settleMs=v;
    if(key=="repeat_seconds" || key=="chime_seconds") navigation.setRepeatSeconds(v,key=="repeat_seconds");
    if(key=="screen_seconds"&&v>=180&&v<=600) settings.screenMs=uint32_t(v*1000);
    if(key=="gnss_uart" && (v==0 || v==1)) settings.optimizeUart=v==1;
    if(key=="gnss_mode" && (v==0 || v==3 || v==7)) settings.allowMode=v!=0;
    if(key=="search_beep" && (v==0 || v==1)) settings.beepDuringSearch=v==1;
  }
}
void beginGps() {
  uint32_t now=millis();
  acquisition.reset(now);linkGps.begin(now);rxStats.newSpeed(now);
  gnss.setRxBufferSize(8192);
  gnss.begin(linkGps.baud(),SERIAL_8N1,pins::GPS_RX,pins::GPS_TX);
  gnss.onReceiveError([](hardwareSerial_error_t error) {
    if(error==UART_FIFO_OVF_ERROR) ++fifoErrors;
    if(error==UART_BUFFER_FULL_ERROR) ++rxFull;
  });
}
void changeSpeed(uint32_t now) {
  gnss.flush(true);
  gnss.updateBaudRate(linkGps.baud());
  gnss.flush(false);
  acquisition.len=0;
  rxStats.newSpeed(now);
}
bool gpsStream(uint32_t now) {
  return !gpsResetting && linkGps.fresh(now);
}
bool hasPosition(uint32_t now) {
  return gpsStream(now) && gps.location.isValid() && gps.location.age()<3000;
}
bool freshFix(uint32_t now) {
  return hasPosition(now) && gps.satellites.isValid()&&gps.satellites.age()<4000&&gps.satellites.value()>=3&&
    gps.hdop.isValid()&&gps.hdop.age()<4000&&gps.hdop.hdop()>0&&gps.hdop.hdop()<=5.0;
}
void serviceGps() {
  uint32_t now=millis();
  if(gpsResetting) {
    if(eki::elapsed(now,resetAt)<150) return;
    digitalWrite(pins::GPS_RESET,HIGH);gpsResetting=false;
    gps=TinyGPSPlus();acquisition.reset(now);linkGps.begin(now);changeSpeed(now);
    return;
  }
  const uint32_t before=acquisition.navFrames;
  int queued=gnss.available(),count=0;
  for(;count<2048 && gnss.available();++count) {
    char c=gnss.read();
    acquisition.observe(c,gps.encode(c),now);
  }
  rxStats.sample(now,queued,count);
  bool frame=before!=acquisition.navFrames;
  using Link=eki::GnssLink;
  acquisition.snapshot(now);
  bool optimize=profile.optimize();
  auto action=linkGps.poll(now,frame,optimize);
  if(frame) {
    bool first=acquisition.firstGood==eki::GnssStart::waiting;
    acquisition.record(now,hasPosition(now),freshFix(now));
    if(first && acquisition.firstGood!=eki::GnssStart::waiting) wake();
  }
  if(const char *msg=Link::message(action)) gnss.print(msg);
  if(action==Link::Boost || action==Link::Scan || action==Link::Restore) changeSpeed(now);
  if(frame && action==Link::Idle && (linkGps.stage==Link::Done || !optimize)) {
    if(const char *cmd=acquisition.command(now,profile.constellation(),gpsStream(now))) {
      gnss.print(cmd);
      Serial.printf("GNSS: requested mode %u\n",profile.constellation());
    }
  }
}
void resetGps() {
  // Open-drain RESET: HIGH releases the line; never drive 3.3V into RESET.
  digitalWrite(pins::GPS_RESET,LOW);resetAt=millis();gpsResetting=true;
  navigation.update(millis(),false,eki::NONE,0,0);notice="GPS再起動中";wake();
}
void playNotice(bool doBell,bool doVoice,uint32_t sampleCode=0) {
  uint32_t code=navigation.current==eki::NONE?0:stations.get(navigation.current).code;
  if(sampleCode) code=sampleCode;
  bool found=audio.request(doBell,doVoice,code,sdReady);
  if(!audio.ok()&&(doBell||doVoice)) notice="音声出力の初期化失敗";
  else if(doVoice&&!found) notice="駅名音声なし・表示を継続";
  else if(doVoice) notice=sampleCode?"見本：草加の駅名音声":"駅名音声を再生";
  else if(doBell) notice="チャイム";
  else notice="表示のみ";
}
void showStation(bool arrival);
void updateNavigation() {
  uint32_t now=millis();fix=freshFix(now);
  acquisition.monitor(gpsStream(now),fix);
  stationClock.tick(now);
  if(fix && gps.time.isValid() && gps.time.isUpdated())
    stationClock.sync(now,gps.time.value(),gps.time.age());
  applyBrightness();
  if(!fix||!stationReady) {navigation.update(now,false,eki::NONE,0,0);return;}
  // Never confirm a candidate by polling the very same position twice.
  if(!gps.location.isUpdated()) return;
  latitude=gps.location.lat();longitude=gps.location.lng();
  nearestNow=stations.nearest(latitude,longitude);
  if(nearestNow==eki::NONE) return;
  const auto &s=stations.get(nearestNow);
  double nearM=eki::stationScoreM(settings.mapMode,latitude,longitude,s);
  if(navigation.current!=eki::NONE) {
    const auto &old=stations.get(navigation.current);
    currentDistance=eki::stationScoreM(settings.mapMode,latitude,longitude,old);
  } else currentDistance=nearM;
  auto event=navigation.update(now,true,nearestNow,nearM,currentDistance);
  if(event==eki::Event::Repeat) {
    showStation(false);
    if(bell) audio.request(true,false,0,false);
  } else if(event==eki::Event::Enter) {
    const auto &active=stations.get(navigation.current);
    currentDistance=eki::stationScoreM(settings.mapMode,latitude,longitude,active);
    showStation(true);playNotice(bell,voice);
  }
  if(event!=eki::Event::None) {
    Serial.printf("STATION %lu %s event=%s lat=%.6f lon=%.6f\n",
      (unsigned long)stations.get(navigation.current).code,stations.get(navigation.current).name,
      event==eki::Event::Enter?"enter":"repeat",latitude,longitude);
  }
}
String clip(const String &s,int width) {
  if(lcd.textWidth(s)<=width) return s;
  String out;
  for(size_t i=0;i<s.length();) {
    uint8_t c=s[i];size_t n=c<0x80?1:(c<0xe0?2:(c<0xf0?3:4));
    if(i+n>s.length())break;String next=out+s.substring(i,i+n);
    if(lcd.textWidth(next+"…")>width) break;
    out=next;i+=n;
  }
  return out+"…";
}
void stationName(const char *text,int y) {
  lcd.setFont(&fonts::efontJA_24);String s=text;
  if(lcd.textWidth(s)<=lcd.width()-16) {lcd.drawString(s,8,y);return;}
  String first;size_t at=0;
  while(at<s.length()) {
    uint8_t c=s[at];size_t n=c<0x80?1:(c<0xe0?2:(c<0xf0?3:4));
    String next=first+s.substring(at,at+n);
    if(lcd.textWidth(next)>lcd.width()-16) break;
    first=next;at+=n;
  }
  lcd.drawString(first,8,y);lcd.drawString(clip(s.substring(at),lcd.width()-16),8,y+26);
}
// Width is measured on the same device and font that draw each UTF-8 glyph.
template<typename F> void eachGlyph(const String &s,F fn) {
    for(size_t a=0;a<s.length();) {
      size_t b=a+1;
      while(b<s.length() && (uint8_t(s[b])&0xc0)==0x80) ++b;
      String glyph=s.substring(a,b);fn(glyph,lcd.textWidth(glyph));a=b;
    }
}
void signLine(const String &s,int centerY,float scale,int gap,const lgfx::IFont *font) {
  if(!s.length()) return;
  lcd.setFont(font);lcd.setTextSize(scale);
  int limit=lcd.width()-22, count=0, base=0;
  eachGlyph(s,[&](const String&,int width){base+=width;++count;});
  if(count>1) gap=std::max(0,std::min(gap,(limit-base)/(count-1)));
  // Horizontal shrink leaves even unusually long custom labels intact.
  float sx=scale;
  while(base>limit && sx>0.04f) {
    sx*=0.92f; lcd.setTextSize(sx,scale);base=0;
    eachGlyph(s,[&](const String&,int width){base+=width;});
  }
  int x=(lcd.width()-base-gap*(count-1))/2;
  int y=centerY-lcd.fontHeight()/2;
  eachGlyph(s,[&](const String&g,int width){lcd.drawString(g,x,y);x+=width+gap;});
  lcd.setTextSize(1);
}
void stationSign(const char *name,const char *kana,bool sample,uint8_t region) {
  int w=lcd.width(),h=lcd.height(); uint16_t paper=TFT_WHITE;
  lcd.fillScreen(TFT_BLACK);lcd.fillRect(3,3,w-6,h-6,paper);
  lcd.setTextColor(TFT_BLACK,paper);lcd.setFont(&fonts::efontJA_24);lcd.setTextSize(1);
  String n=name;int width=std::max(1,int(lcd.textWidth(n)));int limit=w-22;
  if(width<=limit) {
    float scale=std::min(2.5f,float(limit)/width);
    signLine(n,61,scale,18,&fonts::efontJA_24);
  } else {
    size_t cut=0;int best=INT_MAX, pos=0;
    for(size_t a=0;a<n.length();) {
      size_t b=a+1;while(b<n.length()&&(uint8_t(n[b])&0xc0)==0x80)++b;
      pos+=lcd.textWidth(n.substring(a,b));
      if(b<n.length()&&abs(2*pos-width)<best){best=abs(2*pos-width);cut=b;}a=b;
    }
    String first=n.substring(0,cut),second=n.substring(cut);
    int wider=std::max(int(lcd.textWidth(first)),int(lcd.textWidth(second)));
    float scale=std::min(1.375f,float(limit)/std::max(1,wider));
    signLine(first,43,scale,4,&fonts::efontJA_24);signLine(second,79,scale,4,&fonts::efontJA_24);
  }
  signLine(String(kana),110,1,2,&fonts::efontJA_16);
  uint32_t rgb=bandRGB[region];uint16_t band=lcd.color565(rgb>>16,(rgb>>8)&255,rgb&255);
  lcd.fillRect(3,127,w-6,h-130,band);
  lcd.fillCircle(w/2,(127+h-3)/2,10,TFT_WHITE);
  if(sample){lcd.setTextColor(TFT_WHITE,band);lcd.drawString("見本",10,139);}
}

void signHeader(bool repaint) {
  static int lastSecond=-2;
  static bool lastFix=false;
  const int second=stationClock.seconds();
  if(!repaint && second==lastSecond && fix==lastFix) return;
  lcd.setFont(&fonts::efontJA_16);lcd.setTextSize(1);
  if(repaint || fix!=lastFix) {
    const uint16_t ink=fix ? lcd.color565(0,125,68) : lcd.color565(93,103,112);
    lcd.fillRect(6,5,94,20,TFT_WHITE);
    lcd.fillCircle(16,12,7,ink);
    lcd.fillTriangle(10,16,22,16,16,24,ink);
    lcd.fillCircle(16,12,3,TFT_WHITE);
    if(!fix) {
      for(int d=-1;d<=2;++d) lcd.drawLine(7,21+d,25,6+d,d<=0?TFT_WHITE:ink);
      lcd.setTextColor(ink,TFT_WHITE);
      lcd.drawString("測位待ち",29,6);
    }
    lastFix=fix;
  }
  if(repaint || second!=lastSecond) {
    char timeText[9];stationClock.format(timeText);
    lcd.setTextColor(TFT_BLACK,TFT_WHITE);
    lcd.drawRightString(timeText,lcd.width()-9,6);
    lastSecond=second;
  }
}

bool preview=false,cardDemo=false;
constexpr uint32_t demoCode=1132530; // 江見
eki::CharacterCard stationCard,demoCard;

bool loadCard(eki::CharacterCard &card,bool second) {
  char path[56];
  snprintf(path,sizeof(path),"/ekimemo/cards/%lu%s.ekc",(unsigned long)card.code,second?"_2":"");
  if(!sdReady || !SD_MMC.exists(path)) return false;
  File f=SD_MMC.open(path,FILE_READ);
  if(!f) return false;
  if(!card.pixels) card.pixels=static_cast<uint16_t*>(ps_malloc(eki::CharacterCard::count*2));
  const uint32_t rgb=bandRGB[regionOf(card.code)];
  const bool ok=card.decode(f,lcd.color565(rgb>>16,(rgb>>8)&255,rgb&255));
  f.close();
  return ok;
}
void drawCard(const eki::CharacterCard &card) {
  lcd.fillScreen(TFT_BLACK);
  lcd.fillRect(3,3,314,22,TFT_WHITE);
  const bool swap=lcd.getSwapBytes();
  lcd.setSwapBytes(true);
  lcd.pushImage(3,25,card.width,card.height,card.second?card.alternate:card.pixels);
  lcd.setSwapBytes(swap);
}
uint32_t previewAt=0;
void volumeGpsLine() {
  uint32_t now=millis();
  const uint16_t bg=lcd.color565(12,25,39);
  char buf[112];
  snprintf(buf,sizeof(buf),"%s %lus  %u衛星  信号 %u  断%lu",
    !gpsStream(now)?"通信待ち":fix?"測位中":hasPosition(now)?"精度待ち":"探索中",
    (unsigned long)((now-acquisition.start)/1000),
    gpsStream(now)&&gps.satellites.age()<4000?unsigned(gps.satellites.value()):0,
    unsigned(acquisition.signal(now)),(unsigned long)acquisition.gaps);
  lcd.setTextSize(1);lcd.setFont(&fonts::efontJA_16);
  lcd.fillRect(0,151,lcd.width(),20,bg);lcd.setTextColor(TFT_WHITE,bg);
  lcd.drawString(clip(buf,lcd.width()-16),8,153);
}
void drawFeedback() {
  const int w=lcd.width();
  const uint16_t bg=lcd.color565(12,25,39);
  const uint16_t track=lcd.color565(55,73,89);
  const bool volumePanel=feedback.panel==eki::Panel::Volume;
  const bool bellPanel=feedback.panel==eki::Panel::Bell;
  const bool enabled=volumePanel ? settings.volume!=0 : (bellPanel?bell:voice);
  const uint16_t accent=enabled ? lcd.color565(72,237,167) : lcd.color565(255,191,91);
  lcd.fillScreen(bg);
  lcd.setTextColor(TFT_WHITE,bg);
  const char *label=volumePanel ? (enabled?"音量":"音量　消音") :
                    (bellPanel?"BELL　チャイム":"ANN　駅名音声");
  signLine(String(label),24,1,2,&fonts::efontJA_24);
  String value=volumePanel ? String(unsigned(settings.volume))+"%" : String(enabled?"ON":"OFF");
  lcd.setTextColor(accent,bg);
  signLine(value,88,3.75f,1,&fonts::efontJA_24);
  if(volumePanel) {
    int fill=(w-56)*settings.volume/100;
    lcd.fillRect(28,138,w-56,9,track);
    if(fill) lcd.fillRect(28,138,fill,9,accent);
  } else {
    lcd.fillRoundRect(w/2-26,136,52,22,11,enabled?accent:track);
    lcd.fillCircle(w/2+(enabled?15:-15),147,8,TFT_WHITE);
  }
}
String secondsText(uint32_t ms) {
  return ms==eki::GnssStart::waiting ? String("--") : String((ms+500)/1000);
}
String gpsTimes() {
  return String("通信")+secondsText(acquisition.firstRx)+" 測位"+secondsText(acquisition.firstPosition)+
    " 精度"+secondsText(acquisition.firstGood)+" 秒";
}
String satGroup(const eki::SatView::Counts &s,int k) {
  return s.valid[k]?String(s.heard[k])+"/"+String(s.seen[k]):String("--");
}
String satGroups(const eki::SatView::Counts &s) {
  return String("GP ")+satGroup(s,0)+"  BD "+satGroup(s,1)+"  GL "+satGroup(s,2);
}
String satLevels(const eki::SatView::Counts &s) {
  if(!s.available()) return "衛星一覧を受信待ち";
  return String("受信 ")+s.total+"  30以上 "+s.at30+"  40以上 "+s.at40;
}
// Use the first confirmed station, not playback or GPS lock, to leave the title.
constexpr int64_t titleKey=-3, nozomiKey=-6;
bool waitingWithNozomi=false;
int64_t painted=-1;
bool awaitingStation() {return stationReady && navigation.current==eki::NONE;}
void drawTitle(bool nozomi=false) {
  const int64_t key=nozomi ? nozomiKey : titleKey;
  if(painted==key) return;
  // The title is a native RGB565 frame in flash, independent of SD and audio.
  static_assert(sizeof(eki::titleScreen)==320*172*sizeof(uint16_t),"Title dimensions");
  static_assert(sizeof(eki::nozomiScreen)==sizeof(eki::titleScreen),"Nozomi dimensions");
  const bool swap=lcd.getSwapBytes();
  lcd.setSwapBytes(true);
  lcd.pushImage(0,0,320,172,nozomi ? eki::nozomiScreen : eki::titleScreen);
  lcd.setSwapBytes(swap);
  painted=key;
}
void renderStatus() {
  if(preview && (menu || eki::elapsed(millis(),previewAt)>=(cardDemo?15000u:8000u))) preview=false;
  static bool waitingDrawn=false;
  bool refreshWait=!waitingDrawn;
  waitingDrawn=false;
  if(feedback.panel!=eki::Panel::None) {
    if(feedback.dirty) drawFeedback();
    if(feedback.panel==eki::Panel::Volume) volumeGpsLine();
    painted=-1; // Redraw the full sign after the temporary screen.
    return;
  }
  if(!menu && !preview && awaitingStation()) {
    // Count from boot, not from the last button press or receiver restart.
    // Hold this frame through candidate confirmation to avoid a title flash.
    if(!gpsResetting && acquisition.firstGood==eki::GnssStart::waiting && millis()>=60000u)
      waitingWithNozomi=true;
    drawTitle(waitingWithNozomi);
    return;
  }
  // Keep the last confirmed sign through GPS loss; alerts still require a fresh fix.
  bool real=!menu && stationReady && navigation.current!=eki::NONE;
  if(preview || real) {
    const auto &card=preview?demoCard:stationCard;
    const bool useCard=card.visible && (!preview || cardDemo);
    const int64_t key=preview ? (cardDemo?(useCard?-5:-4):-2)
                             : (int64_t(navigation.current)*3+(useCard?(card.second?2:1):0));
    if(painted!=key) {
      if(useCard) drawCard(card);
      else if(preview && cardDemo) stationSign("江見","えみ",true,regionOf(demoCode));
      else if(preview) stationSign("草加","そうか",true,1);
      else {const auto &s=stations.get(navigation.current);stationSign(s.name,s.kana,false,regionOf(s.code));}
    }
    signHeader(painted!=key);
    painted=key;
    return;
  }
  painted=-1;

  char buf[160];int w=lcd.width(),h=lcd.height();
  lcd.setTextColor(TFT_WHITE,0x0841);lcd.setFont(&fonts::efontJA_16);
  if(menu || refreshWait) {
    lcd.fillScreen(0x0841);
    lcd.drawString(String("えきめもぉっち  ")+VERSION,8,4);
    lcd.drawFastHLine(8,25,w-16,0x39e7);
  }
  if(menu) {
    const char *items[]={"状態を見る","駅名標の見本","チャイムを確認","駅名音声を確認","明るさを変更","画面を回転","GPSを再起動","でんこ見本：江見",
      settings.beepDuringSearch?"探索中のピッ ON":"探索中のピッ OFF",view60?"衛星 60秒時点":"衛星 現在","GPS比較モード","戻る"};
    static_assert(sizeof(items)/sizeof(*items)==menuCount,"menu size");
    lcd.drawString("＋／−で選択・同時押しで実行",8,31);
    lcd.setFont(&fonts::efontJA_24);lcd.setTextColor(TFT_CYAN,0x0841);
    if(menuAt==4) {
      const char *period=settings.dimmer.dim(stationClock.seconds())?"夜":"昼";
      lcd.drawString(String("明るさ ")+period+"  "+((lcd.getBrightness()*100+127)/255)+"%",8,58);
    } else lcd.drawString(items[menuAt],8,58);
    lcd.setFont(&fonts::efontJA_16);lcd.setTextColor(TFT_WHITE,0x0841);
    if(menuAt==9) {
      auto s=view60?acquisition.at60:acquisition.sky.counts(millis());
      lcd.drawString(view60&&!acquisition.saved60?String("起動60秒後に記録"):satGroups(s),8,92);
      lcd.drawString(view60&&!s.available()?String("記録なし"):satLevels(s),8,112);
      lcd.drawString(String("最大 ")+(s.peak?String(s.peak):String("--"))+" dB-Hz   現在のERR "+gps.failedChecksum(),8,132);
      lcd.drawString("受信/可視  同時押しで切替",8,151);
      return;
    }
    if(menuAt==10) {
      lcd.drawString(String("現在  ")+eki::Profile::name(profile.active),8,92);
      lcd.drawString(String("次回  ")+eki::Profile::name(profile.next),8,112);
      lcd.drawString(notice=="設定保存失敗"?"設定保存失敗":"同時押しで次回設定を変更",8,132);
      lcd.drawString("電源を入れ直すと反映",8,151);
      return;
    }
    snprintf(buf,sizeof(buf),"%c GPS %s / %lu衛星 / %lu %s",profile.letter(),fix?"OK":"待機",(unsigned long)gps.satellites.value(),(unsigned long)linkGps.baud(),linkGps.locked?"baud":"探索");
    lcd.drawString(buf,8,92);
    if(menuAt==0) snprintf(buf,sizeof(buf),"RX %lu B/s  OVF %lu  FULL %lu",
      (unsigned long)rxStats.bps,(unsigned long)fifoErrors.load(),(unsigned long)rxFull.load());
    else snprintf(buf,sizeof(buf),"SD %s / 駅 %u / 音量 %u%%",sdReady?"OK":"なし",unsigned(stations.size()),settings.volume);
    lcd.drawString(buf,8,112);lcd.drawString(clip(notice,w-16),8,132);
    if(menuAt==0) lcd.drawString(clip(gpsTimes(),w-16),8,151);
    return;
  }
  const uint32_t now=millis();
  const bool stream=gpsStream(now), position=hasPosition(now);
  // Keep the SPI display quiet during acquisition. Refresh only changed lines.
  waitingDrawn=true;
  static String cached[6];
  auto waitLine=[&](int row,int y,const String &line) {
    if(!refreshWait && cached[row]==line) return;
    cached[row]=line;
    lcd.fillRect(6,y,w-12,18,0x0841);
    lcd.drawString(clip(line,w-16),8,y);
  };
  lcd.setTextColor(fix?TFT_GREEN:TFT_YELLOW,0x0841);
  snprintf(buf,sizeof(buf),"GPS %lu秒  %lu %s",(unsigned long)((now-acquisition.start)/1000),(unsigned long)linkGps.baud(),linkGps.locked?"baud":"探索");
  String timing=buf;
  if(stream&&gps.time.isValid()&&gps.time.age()<5000) {
    snprintf(buf,sizeof(buf),"  %02u:%02u:%02u",(gps.time.hour()+9)%24,gps.time.minute(),gps.time.second());
    timing+=buf;
  }
  waitLine(0,31,timing);
  lcd.setTextColor(TFT_WHITE,0x0841);
  String stage=!stationReady?"駅データ読み込み失敗":!stream?"GPS通信待ち":!position?"衛星を探索中":!fix?"測位精度待ち":"駅を確認中";
  if(refreshWait || cached[1]!=stage) {
    cached[1]=stage;
    lcd.fillRect(6,54,w-12,28,0x0841);
    stationName(stage.c_str(),56);
  }
  lcd.setFont(&fonts::efontJA_16);
  auto sv=acquisition.sky.counts(now);
  String used=stream && gps.satellites.age()<4000 ? String(gps.satellites.value()) : String("--");
  String hdop=stream && gps.hdop.age()<4000 && gps.hdop.hdop()>0 ? String(gps.hdop.hdop(),1) : String("--");
  waitLine(2,86,String("使用 ")+used+"  最大 "+(sv.peak?String(sv.peak):String("--"))+" dB-Hz  HDOP "+hdop);
  waitLine(3,107,satGroups(sv));
  waitLine(4,h-40,satLevels(sv));
  String diag=String(profile.letter())+(acquisition.requested?" 3系要求済":"")+
    "  ERR "+gps.failedChecksum()+"  通信断 "+acquisition.gaps+(sdReady?"":"  SDなし");
  waitLine(5,h-20,stations.issue[0]?notice:diag);
}
// Only a new station event or a five-minute repeat starts this timer.
// Painting a card or returning from a panel must not extend the LCD timeout.
void serviceCard(eki::CharacterCard &card,bool demo,uint32_t now) {
  if(!card.pending) return;
  if(card.stage==0) {
    // Keep the station sign up through long recordings. Allow the final
    // 256 frames plus 6 x 128 DMA frames to drain even at 8 kHz.
    if(audio.announcing()) {card.lastAnnouncement=now;return;}
    if(eki::elapsed(now,card.lastAnnouncement)<160u) return;
  }
  if(!card.due(now)) return;
  if(demo && !(preview && cardDemo)) {card.pending=false;return;}
  const bool ring=card.arrival && card.stage<2;
  if(card.stage==0) {
    if(!loadCard(card,false)) {card.pending=false;return;}
    card.visible=true;
    card.stage=1;
  } else {
    if(card.stage==1) {
      // Decode separately so a missing or damaged second file leaves the first intact.
      std::swap(card.pixels,card.alternate);
      const bool loaded=loadCard(card,true);
      std::swap(card.pixels,card.alternate);
      if(!loaded) {card.pending=false;return;}
      card.stage=2;
    }
    card.second=!card.second;
  }
  card.started=millis();
  if(!screenOn || menu || feedback.panel!=eki::Panel::None || preview!=demo) return;
  renderStatus();
  lastUi=millis();feedback.dirty=false;
  if(ring && bell && settings.volume) audio.cardBeep();
}
void showStation(bool arrival) {
  stationCard.begin(stations.get(navigation.current).code,millis(),arrival,sdReady);
  if(arrival) {menu=false;preview=false;feedback.dismiss();}
  // Paint the new station while a sleeping display is still dark, then
  // restore the saved brightness before the caller queues any audio.
  renderStatus();
  wake();lastUi=lastWake;feedback.dirty=false;
}
void selectMenu() {
  switch(menuAt) {
    case 0:notice=String("通信断 ")+acquisition.gaps+"  測位ロス "+acquisition.losses+
      (audio.ok()?"  音OK":"  音NG");break;
    case 1:cardDemo=false;preview=true;previewAt=millis();menu=false;break;
    case 2:playNotice(true,false);break;
    case 3:playNotice(false,true,fix&&navigation.current!=eki::NONE?0:2100216);break;
    case 4:
      if(settings.dimmer.dim(stationClock.seconds())) settings.dimmer.cycleNight();
      else settings.brightness=settings.brightness>=220?60:settings.brightness+40;
      changedSettings();break;
    case 5:settings.rotation=settings.rotation==1?3:1;lcd.setRotation(settings.rotation);changedSettings();break;
    case 6:resetGps();break;
    case 7:
      if(!sdReady || !SD_MMC.exists("/ekimemo/cards/1132530.ekc")) {
        notice="江見の画像データなし";break;
      }
      cardDemo=preview=true;previewAt=millis();menu=false;
      demoCard.begin(demoCode,previewAt,true,true);break;
    case 8:settings.beepDuringSearch=!settings.beepDuringSearch;
      notice="初回測位までの音量確認音";break;
    case 9:view60=!view60;break;
    case 10:{
      uint8_t next=(profile.next+1)%eki::Profile::Count;
      if(prefs.putUChar("gpsProfile",next)==1) {
        profile.next=next;notice="電源を入れ直すと反映";
      } else notice="設定保存失敗";
      break;
    }
    case 11:menu=false;break;
  }
  wake();
}
class Button {
public:
  int pin;bool stable=false,raw=false;uint32_t at=0;
  Button(int p):pin(p){}
  void begin() {pinMode(pin,INPUT_PULLUP);}
  bool poll(uint32_t now) {
    bool r=digitalRead(pin)==LOW;
    if(r!=raw) {raw=r;at=now;}
    if(r!=stable&&eki::elapsed(now,at)>=30) {stable=r;return true;}
    return false;
  }
};
Button up(pins::VOL_UP),down(pins::VOL_DOWN),bellInput(pins::BELL),voiceInput(pins::VOICE);
bool chord=false,chordLong=false;
uint32_t chordAt=0;
void serviceButtons() {
  uint32_t now=millis();up.poll(now);down.poll(now);
  if(bellInput.poll(now)) {
    bell=bellInput.stable;if(!bell && !startupAudioPending)audio.stop();
    feedback.show(eki::Panel::Bell,now);wake();
  }
  if(voiceInput.poll(now)) {
    voice=voiceInput.stable;if(!voice)audio.stop();
    feedback.show(eki::Panel::Voice,now);wake();
  }
  static bool wasAny=false;
  bool any=up.stable||down.stable;
  if(up.stable&&down.stable&&!chord) {feedback.dismiss();chord=true;chordLong=false;chordAt=now;wake();}
  if(chord&&up.stable&&down.stable&&!chordLong&&eki::elapsed(now,chordAt)>=900) {
    menu=!menu;menuAt=0;view60=false;chordLong=true;feedback.dismiss();wake();
  }
  if(!any&&wasAny) {
    if(chord) {if(menu&&!chordLong) {selectMenu();feedback.dismiss();}}
    chord=false;chordLong=false;
  }
  static int lastSingle=0;
  if(!chord&&any) lastSingle=up.stable?1:-1;
  if(!any&&wasAny&&lastSingle) {
    // Chords set lastSingle to zero while both buttons are held.
    wake();
    if(menu) {menuAt=(menuAt+menuCount+lastSingle)%menuCount;feedback.dismiss();}
    else {
      settings.volume=constrain(int(settings.volume)+lastSingle*5,0,100);
      changedSettings();feedback.show(eki::Panel::Volume,now);
      if(acquisition.allowBeep(settings.beepDuringSearch)) audio.confirmVolume();
    }
    lastSingle=0;
  }
  if(chord)lastSingle=0;
  wasAny=any;
}
static eki::UsbSd sdTransfer;
static bool usbBufferReady=false;
struct PackSource {
  const esp_partition_t *part;
  bool readAt(uint32_t off,void *dst,size_t len) {
    if(off>eki::CardPack::capacity||len>eki::CardPack::capacity-off)return false;
    return esp_partition_read(part,eki::CardPack::address-part->address+off,dst,len)==ESP_OK;
  }
  void pump(){serviceGps();delay(1);}
  void progress(unsigned i,unsigned count,const char *name) {
    lcd.fillRect(0,42,320,78,TFT_BLACK);
    lcd.drawString(String(i)+" / "+String(count),12,45);
    lcd.drawString(name,12,80);
  }
};
bool canStage(){
  auto p=esp_ota_get_running_partition();
  return p && p->address==0x10000 && p->size==0x700000 &&
         ESP.getSketchSize()>0 && ESP.getSketchSize()<=eki::CardPack::address-p->address;
}
// The upper half of a nationwide pack token encodes 0xEC28, part and total.
// The PC only advances after reading the exact token saved following SD verification.
static uint64_t packToken=0;
static const char *packError=nullptr;
static bool nextPart=false;
void reportPack() {
  if(!canStage()){Serial.println("NO STAGE");return;}
  Serial.printf("EKIPACK2 %08x%08x %s\n",unsigned(packToken>>32),unsigned(packToken),
                packError?packError:(packToken?"DONE":"READY"));
}
void installPack() {
  if(!canStage())return;
  PackSource src{esp_ota_get_running_partition()};
  eki::CardPack pack;
  packToken=prefs.getULong64("packDone",0);
  if(!pack.pending(src,packToken))return;
  packToken=pack.token;
  const unsigned part=(packToken>>40)&255, total=(packToken>>32)&255;
  const bool series=(packToken>>48)==0xec28 && part>=1 && part<=total && total==5;
  lcd.fillScreen(TFT_BLACK);
  lcd.setFont(&fonts::efontJA_16);
  lcd.setTextColor(TFT_WHITE,TFT_BLACK);
  if(series)lcd.drawString(String("SDカード更新中  ")+part+" / "+total,12,10);
  else lcd.drawString("SDカード更新中　画像を確認",12,10);
  lcd.drawString("電源を切らないでください",12,132);
  const char *err=sdReady?pack.install(src,sdTransfer):"NO SD";
  if(!err&&prefs.putULong64("packDone",pack.token)!=sizeof(uint64_t))err="SAVE";
  packError=err;
  nextPart=series && !err && part<total;
  lcd.fillScreen(TFT_BLACK);
  if(err){
    lcd.drawString(String("SD ERROR: ")+err,12,28);
    lcd.drawString("SDを確認して再起動",12,76);
    Serial.printf("SD ERROR: %s at %u\n",err,unsigned(pack.pos+1));
  }else{
    if(series)lcd.drawString(String("SD OK  ")+part+" / "+total,12,24);
    else lcd.drawString(String("SD OK  ")+pack.count+" / "+pack.count,12,24);
    lcd.drawString(String("更新 ")+pack.written+"   一致 "+pack.kept,12,65);
    lcd.drawString(nextPart?"次のデータを待っています":"更新が完了しました",12,110);
    Serial.printf("SD OK: %u verified, %u written, %u unchanged\n",pack.count,pack.written,pack.kept);
  }
  for(uint32_t start=millis();millis()-start<(err?7000u:nextPart?800u:5000u);){serviceGps();delay(5);}
  painted=-1;drawTitle();wake();
}
struct UsbPort {
  unsigned files=0;
  void pump(){serviceGps();delay(1);}
  void reply(const char *text){Serial.printf("EKISD1 %s\n",text);}
  void progress(const char *name) {
    lcd.fillRect(5,61,310,68,TFT_BLACK);
    lcd.drawString(String("File ")+String(++files),12,63);
    lcd.drawString(name,12,92);
  }
  bool receive(uint8_t *out,size_t n) {
    uint32_t start=millis();
    while(n) {
      size_t got=Serial.read(out,n);
      if(got){n-=got;out+=got;continue;}
      if(eki::elapsed(millis(),start)>12000)return false;
      pump();
    }
    return true;
  }
};
void transferSd() {
  UsbPort port;
  if(!sdReady){port.reply("ERR NO_SD");return;}
  if(!usbBufferReady){port.reply("ERR MEMORY");return;}
  if(prefsDirty)saveSettings();
  audio.stop();startupAudioPending=false;
  wake();lcd.fillScreen(TFT_BLACK);lcd.setTextColor(TFT_WHITE,TFT_BLACK);
  lcd.setFont(&fonts::efontJA_16);
  lcd.drawString("USB  SDカード更新中",12,12);
  lcd.drawString("電源を切らないでください",12,139);
  bool ok=sdTransfer.session(port);
  lcd.fillScreen(TFT_BLACK);
  lcd.drawString(ok?"SDカード更新完了":"SDカード更新中断",12,55);
  lcd.drawString("再起動します",12,88);
  Serial.flush();delay(1000);ESP.restart();
}
void serviceSerial() {
  for(int i=0;i<128&&Serial.available();++i) {
    char c=Serial.read();
    if(c=='\n'||c=='\r') {
      serialLine.trim();
      if(serialLine=="EKISD1") {serialLine="";transferSd();return;}
      if(serialLine=="stage?") Serial.println(canStage()?"EKISTAGE1 380000 710000":"NO STAGE");
      else if(serialLine=="pack?") reportPack();
      else if(serialLine=="status") Serial.printf("v=%s SD=%d stations=%u fix=%d sat=%lu baud=%lu lat=%.6f lon=%.6f volume=%u bell=%d voice=%d\n",VERSION,sdReady,unsigned(stations.size()),fix,(unsigned long)gps.satellites.value(),(unsigned long)linkGps.baud(),latitude,longitude,settings.volume,bell,voice);
      else if(serialLine=="gnss") {
        Serial.printf("GNSS %s CNO=%u HDOP=%.2f modeRequest=%u bad=%lu gaps=%lu loss=%lu\n",
        gpsTimes().c_str(),acquisition.signal(millis()),gps.hdop.hdop(),
        acquisition.requested?profile.constellation():0,(unsigned long)gps.failedChecksum(),
        (unsigned long)acquisition.gaps,(unsigned long)acquisition.losses);
        auto sv=acquisition.sky.counts(millis());
        Serial.printf("profile=%c next=%c %s %s\n",profile.letter(),'A'+profile.next,
                      satGroups(sv).c_str(),satLevels(sv).c_str());
        for(int k=0;k<eki::SatView::Systems;++k) if(sv.valid[k]) {
          const auto &group=acquisition.sky.groups[k].last;
          Serial.printf("%s ID:CNO",k==0?"GP":k==1?"BD":"GL");
          for(unsigned j=0;j<group.n;++j) Serial.printf(" %u:%u",group.id[j],group.level[j]);
          Serial.println();
        }
        Serial.printf("UART baud=%lu locked=%d RX=%lu B/s peakQueue=%lu OVF=%lu FULL=%lu\n",
          (unsigned long)linkGps.baud(),linkGps.locked,(unsigned long)rxStats.bps,
          (unsigned long)rxStats.backlog,(unsigned long)fifoErrors.load(),(unsigned long)rxFull.load());
      }
      else if(serialLine=="show") {menu=false;wake();}
      else if(serialLine=="chime") {playNotice(true,false);wake();}
      else if(serialLine=="voice") {playNotice(false,true);wake();}
      else if(serialLine=="gpsreset") resetGps();
      else if(serialLine.length()) Serial.println("status / gnss / show / chime / voice / gpsreset");
      serialLine="";
    } else if(serialLine.length()<80&&c>=32) serialLine+=c;
  }
}
void setup() {
  usbBufferReady=Serial.setRxBufferSize(4096)>=4096;
  Serial.begin(115200); // Never wait for a USB host.
  WiFi.mode(WIFI_OFF);
  pinMode(pins::GPS_RESET,OUTPUT_OPEN_DRAIN);digitalWrite(pins::GPS_RESET,HIGH);
  beginGps();
  up.begin();down.begin();bellInput.begin();voiceInput.begin();
  prefs.begin("ekimemo",false);
  settings.volume=std::min<uint8_t>(100,prefs.getUChar("volume",30));
  settings.brightness=std::max<uint8_t>(20,prefs.getUChar("light",140));
  settings.rotation=prefs.getUChar("rotation",1)==3?3:1;
  const uint8_t night=prefs.getUChar("nightLight",24);
  if(night==8||night==16||night==24||night==40) settings.dimmer.night=night;
  lcd.init();lcd.setRotation(settings.rotation);lcd.setTextDatum(textdatum_t::top_left);
  drawTitle();
  wake();
  // 1-bit SD avoids both USB pins 19/20 and unnecessary unused data lines.
  SD_MMC.setPins(pins::SD_CLK,pins::SD_CMD,pins::SD_D0);
  sdReady=SD_MMC.begin("/sdcard",true,false,20000,5)&&SD_MMC.cardType()!=CARD_NONE;
  if(sdReady&&!sdTransfer.recover()) Serial.println("SD recovery pending");
  loadConfig();applyBrightness();
  navigation.configureTiming(settings.mapMode,settings.mapSettleMs);
  profile.begin(prefs.getUChar("gpsProfile",255),settings.allowMode && settings.optimizeUart);
  installPack();
  stationReady=stations.begin(sdReady,settings.mapMode,serviceGps);
  audio.begin();audio.setVolume(settings.volume);
  // Switches that are already on at boot are not user interactions.
  bell=bellInput.raw=bellInput.stable=digitalRead(bellInput.pin)==LOW;
  voice=voiceInput.raw=voiceInput.stable=digitalRead(voiceInput.pin)==LOW;
  notice=stations.issue[0]?stations.issue:"＋と−の長押しでメニュー";
  titleStarted=millis();
  startupAudioPending=!nextPart && audio.startTitle(voice);
  Serial.printf("EkimemoWatchi %s; %u stations; SD=%d; PSRAM=%u\n",VERSION,unsigned(stations.size()),sdReady,ESP.getPsramSize());
}
void loop() {
  serviceGps();serviceButtons();audio.tick();serviceSerial();
  uint32_t now=millis();
  // Keep collecting fixes. Do not let an early station alert cut the title short.
  // The clip ends in 100 ms of silence, longer than the I2S DMA queue.
  if(startupAudioPending) {
    if(audio.busy() && (eki::elapsed(now,titleStarted)>=2500 || settings.volume==0)) audio.stop();
    if(!audio.busy()) {startupAudioPending=false;feedback.dirty=true;}
  }
  if(!startupAudioPending && eki::elapsed(now,lastPoll)>=500) {
    lastPoll=now;updateNavigation();
    // An alert may have set lastWake AFTER this loop's original timestamp.
    // Re-sample or unsigned subtraction can turn off the LCD immediately.
    now=millis();
  }
  if(prefsDirty&&eki::elapsed(now,settingAt)>2000) saveSettings();
  if(menu&&eki::elapsed(now,lastWake)>30000)menu=false;
  if(screenOn&&!menu&&!gpsResetting&&!awaitingStation()&&acquisition.firstGood!=eki::GnssStart::waiting&&
     eki::elapsed(now,lastWake)>=settings.screenMs) {lcd.setBrightness(0);screenOn=false;}
  feedback.expire(now);
  serviceCard(stationCard,false,now);
  serviceCard(demoCard,true,now);
  now=millis();
  if(screenOn&&(feedback.dirty || ((!startupAudioPending || menu) && eki::elapsed(now,lastUi)>=500))) {
    lastUi=now;renderStatus();feedback.dirty=false;
  }
  delay(1);
}
