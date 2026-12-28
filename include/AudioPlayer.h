#pragma once
#include <Arduino.h>
#include <FS.h>
#include <SD_MMC.h>
#include <driver/i2s.h>
#include "Navigation.h"
#include "BoardPins.h"
#include "Feedback.h"
#include "StartupPcm.h"
class AudioPlayer {
  static constexpr i2s_port_t PORT=I2S_NUM_0;
  static constexpr uint32_t TONE_RATE=22050,TONE_SAMPLES=3*(TONE_RATE/5);
  File wave;
  eki::WavInfo info;
  uint32_t remaining=0,toneAt=0;
  static constexpr size_t titleLength=sizeof(eki::startupPcm)/sizeof(int16_t);
  size_t titleAt=titleLength;
  bool tone=false,ready=false;
  int16_t frames[256*2];
  size_t pending=0,sent=0;
  char nextPath[80]={};
  uint8_t volume=30;
  eki::KeyBeep keyBeep;
  uint32_t outputRate=TONE_RATE;
  int16_t scale(int32_t sample) const {
    return eki::scalePcm(sample,volume);
  }
  void clock(uint32_t rate) {
    if(rate!=outputRate && i2s_set_clk(PORT,rate,I2S_BITS_PER_SAMPLE_16BIT,I2S_CHANNEL_STEREO)==ESP_OK)
      outputRate=rate;
  }
  bool openWave(const char *path) {
    wave=SD_MMC.open(path,FILE_READ);
    if(!wave) return false;
    if(!eki::parseWav(wave,info)) {wave.close();return false;}
    if(!wave.seek(info.offset)) {wave.close();return false;}
    remaining=info.bytes;clock(info.rate);return true;
  }
public:
  bool begin() {
    i2s_config_t cfg={};cfg.mode=i2s_mode_t(I2S_MODE_MASTER|I2S_MODE_TX);
    cfg.sample_rate=TONE_RATE;cfg.bits_per_sample=I2S_BITS_PER_SAMPLE_16BIT;
    cfg.channel_format=I2S_CHANNEL_FMT_RIGHT_LEFT;
    cfg.communication_format=I2S_COMM_FORMAT_STAND_I2S;
    cfg.intr_alloc_flags=ESP_INTR_FLAG_LEVEL1;cfg.dma_buf_count=6;cfg.dma_buf_len=128;
    cfg.use_apll=false;cfg.tx_desc_auto_clear=true;
    if(i2s_driver_install(PORT,&cfg,0,nullptr)!=ESP_OK) return false;
    i2s_pin_config_t pinsConfig={};pinsConfig.mck_io_num=I2S_PIN_NO_CHANGE;
    pinsConfig.bck_io_num=pins::BCLK;pinsConfig.ws_io_num=pins::LRC;
    pinsConfig.data_out_num=pins::AUDIO_DATA;pinsConfig.data_in_num=I2S_PIN_NO_CHANGE;
    if(i2s_set_pin(PORT,&pinsConfig)!=ESP_OK) {i2s_driver_uninstall(PORT);return false;}
    i2s_zero_dma_buffer(PORT);ready=true;return true;
  }
  bool ok() const {return ready;}
  bool announcing() const {return tone || bool(wave) || nextPath[0];}
  bool busy() const {return titleAt<titleLength||tone||bool(wave)||pending||nextPath[0]||keyBeep.playing();}
  // Called once after the ANN switch and saved volume have been read.
  bool startTitle(bool announce) {
    if(!ready || !announce || !volume) return false;
    stop();clock(TONE_RATE);titleAt=0;
    return true;
  }
  void cardBeep() {if(ready && volume) keyBeep.start(true);}
  void confirmVolume() {
    if(ready && volume) keyBeep.start();
    else keyBeep.stop();
  }
  void setVolume(uint8_t v) {volume=v>100?100:v;}
  void stop() {
    keyBeep.stop();
    titleAt=titleLength;
    if(wave) wave.close();tone=false;remaining=0;pending=sent=0;nextPath[0]=0;
    if(ready) i2s_zero_dma_buffer(PORT);
  }
  bool request(bool chime,bool voice,uint32_t code,bool sdReady) {
    stop();if(!ready) return false;
    bool found=false;
    if(voice&&sdReady&&code) {
      char p[80];snprintf(p,sizeof(p),"/ekimemo/audio/%lu.wav",(unsigned long)code);
      // Validate before accepting, so malformed/missing audio never blocks display.
      File check=SD_MMC.open(p,FILE_READ);eki::WavInfo w;
      found=check&&eki::parseWav(check,w);
      if(check) check.close();
      if(found) strlcpy(nextPath,p,sizeof(nextPath));
    }
    if(chime) {tone=true;toneAt=0;clock(TONE_RATE);}
    else if(found) {char p[80];strlcpy(p,nextPath,sizeof(p));nextPath[0]=0;openWave(p);}
    return found;
  }
  void tick() {
    if(!ready) return;
    if(pending) {
      size_t wrote=0;
      if(i2s_write(PORT,reinterpret_cast<uint8_t*>(frames)+sent,pending-sent,&wrote,0)!=ESP_OK) {stop();return;}
      sent+=wrote;
      if(sent<pending) return;
      sent=pending=0;
    }
    if(!tone&&!wave&&nextPath[0]) {
      char p[80];strlcpy(p,nextPath,sizeof(p));nextPath[0]=0;openWave(p);
    }
    size_t count=0;
    if(titleAt<titleLength) {
      while(count<256 && titleAt<titleLength) {
        frames[2*count]=frames[2*count+1]=scale(eki::startupPcm[titleAt++]);
        ++count;
      }
    } else if(tone) {
      static const double notes[]={659.255,783.991,1046.502};
      while(count<256&&toneAt<TONE_SAMPLES) {
        uint32_t segment=TONE_RATE/5,part=toneAt/segment,inside=toneAt%segment;
        double env=std::min(1.,inside/(TONE_RATE*.008))*std::min(1.,(segment-inside)/(TONE_RATE*.04));
        double freq=notes[part<3?part:2];
        int16_t v=eki::scaleTone(int32_t(20000.*env*std::sin(2.*eki::kPi*freq*toneAt/TONE_RATE)),volume);
        frames[count*2]=v;frames[count*2+1]=v;++count;++toneAt;
      }
      if(toneAt>=TONE_SAMPLES) tone=false;
    } else if(wave) {
      uint8_t bytes[1024];size_t frameSize=info.channels*2;
      size_t want=std::min(size_t(remaining),size_t(256*frameSize));
      size_t got=wave.read(bytes,want);
      if(got!=want) {stop();return;}
      for(size_t i=0;i<got;i+=frameSize) {
        int32_t v=int16_t(eki::u16(bytes+i));
        if(info.channels==2) v=(v+int16_t(eki::u16(bytes+i+2)))/2;
        frames[count*2]=frames[count*2+1]=scale(v);++count;
      }
      remaining-=got;if(!remaining) wave.close();
    }
    if(keyBeep.playing()) {
      const size_t limit=count?count:256;
      size_t i=0;
      for(;i<limit && keyBeep.playing();++i) {
        const int16_t mixed=keyBeep.mix(count?frames[i*2]:0,outputRate,volume);
        frames[i*2]=frames[i*2+1]=mixed;
      }
      if(!count) count=i;
    }
    if(count) {
      eki::limitOutput(frames,count);
      pending=count*2*sizeof(int16_t);sent=0;
    }
  }
};
