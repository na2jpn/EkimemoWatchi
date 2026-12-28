#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <errno.h>
#include "Navigation.h"

namespace eki {
// The PC waits for NEXT <offset> before each binary block. No simultaneous
// SD access from navigation or the WAV player while this session owns the SD.
class UsbSd {
  static constexpr unsigned block=2048;
  const char *root;
  char temp[96],journal[96],dest[128],backup[144];
  uint8_t data[block];
  unsigned long code=0;
  bool card=false;
  static bool exists(const char* p) {struct stat st;return stat(p,&st)==0;}
  static bool erase(const char* p) {return remove(p)==0 || errno==ENOENT;}
  static bool directory(const char* p) {
    struct stat st;
    if(stat(p,&st)==0) return S_ISDIR(st.st_mode);
    return mkdir(p,0755)==0;
  }
  bool target(const char *name) {
    card=!strncmp(name,"cards/",6);
    code=0;
    if(card || !strncmp(name,"audio/",6)) {
      const char *p=name+6;
      if(*p<'1'||*p>'9')return false;
      uint64_t id=0;
      while(*p>='0'&&*p<='9') {
        id=id*10+(*p++-'0');
        if(id>UINT32_MAX)return false;
      }
      if(card?(strcmp(p,".ekc")&&strcmp(p,"_2.ekc")):strcmp(p,".wav"))return false;
      code=id;
    } else if(strcmp(name,"stations.csv") && strcmp(name,"config.ini"))return false;
    snprintf(dest,sizeof dest,"%s/%s",root,name);
    snprintf(backup,sizeof backup,"%s.ewbak",dest);
    return true;
  }
  // Standard reflected CRC-32, initial and final complement (same as zlib).
  static uint32_t crc32(uint32_t crc,const uint8_t *p,size_t len) {
    static const uint32_t t[]={0,0x1db71064,0x3b6e20c8,0x26d930ac,
      0x76dc4190,0x6b6b51f4,0x4db26158,0x5005713c,0xedb88320,0xf00f9344,
      0xd6d6a3e8,0xcb61b38c,0x9b64c2b0,0x86d3d2d4,0xa00ae278,0xbdbdf21c};
    crc=~crc;
    while(len--){crc^=*p++;crc=(crc>>4)^t[crc&15];crc=(crc>>4)^t[crc&15];}
    return ~crc;
  }
  struct Reader {
    FILE *f;size_t len;
    size_t size(){return len;}
    bool seek(size_t pos){return fseek(f,pos,SEEK_SET)==0;}
    size_t read(uint8_t *p,size_t n){return fread(p,1,n,f);}
  };
  template<class IO>
  bool matches(IO &io,const char *path,unsigned long len,uint32_t expected) {
    struct stat st;
    if(stat(path,&st)||!S_ISREG(st.st_mode)||st.st_size!=long(len))return false;
    FILE *f=fopen(path,"rb");if(!f)return false;
    uint32_t crc=0,hash=2166136261u,pixels=0;
    bool ok=true;
    for(unsigned long pos=0;pos<len;) {
      size_t n=len-pos;if(n>block)n=block;
      if(fread(data,1,n,f)!=n){ok=false;break;}
      if(card) {
        if(!pos) {
          if(u32(data)!=0x31434b45u||u32(data+4)!=code){ok=false;break;}
          pixels=u32(data+8);
        }
        for(size_t i=pos?0:12;i<n;i++)hash=(hash^data[i])*16777619u;
      }
      crc=crc32(crc,data,n);pos+=n;
      if(!(pos%32768))io.pump();
    }
    if(ok&&code&&!card){Reader reader{f,len};WavInfo wave;ok=parseWav(reader,wave);}
    fclose(f);
    return ok && crc==expected && (!card||pixels==hash);
  }
  bool publish(const char *name) {
    if(exists(backup))return false;
    // Persist the intended name before moving the old file out of the way.
    FILE *log=fopen(journal,"wb");if(!log)return false;
    size_t n=strlen(name)+1;
    bool saved=fwrite(name,1,n,log)==n;
    if(fclose(log)||!saved)return false;
    if(exists(dest)&&rename(dest,backup))return false;
    if(rename(temp,dest))return false;
    return erase(backup)&&erase(journal);
  }
  template<class IO>
  const char *put(IO &io,const char *line) {
    char name[48],extra;
    unsigned long len,crc;
    if(sscanf(line,"PUT %47s %lu %lx %c",name,&len,&crc,&extra)!=3||
       !target(name)||!len||len>4000000UL||(card&&len!=90444)||
       (!strcmp(name,"config.ini")&&len>65536))return "REQUEST";
    if(code) {
      char sub[96];snprintf(sub,sizeof sub,"%s/%s",root,card?"cards":"audio");
      if(!directory(sub))return "DIRECTORY";
    }
    io.progress(name);
    if(matches(io,dest,len,crc)){io.reply("SAME");return nullptr;}
    FILE *f=fopen(temp,"wb");if(!f)return "OPEN";
    const char *error=nullptr;
    for(unsigned long pos=0;pos<len;) {
      size_t n=len-pos;if(n>block)n=block;
      char next[32];snprintf(next,sizeof next,"NEXT %lu",pos);
      io.reply(next);
      if(!io.receive(data,n)){error="TIMEOUT";break;}
      if(fwrite(data,1,n,f)!=n){error="WRITE";break;}
      pos+=n;io.pump();
    }
    if(fclose(f)&&!error)error="WRITE";
    if(error)return error;
    if(!matches(io,temp,len,crc))return "VERIFY";
    if(!publish(name))return "RENAME";
    io.reply("DONE");
    return nullptr;
  }
public:
  // Use the same verified SD writer with a local source (no serial framing).
  template<class IO>
  const char *installCard(IO &io,const char *name,uint32_t crc) {
    if(!target(name)||!card)return "NAME";
    if(!directory(root)||!recover())return "SD";
    char line[96];
    snprintf(line,sizeof line,"PUT %s 90444 %08lx",name,(unsigned long)crc);
    auto result=put(io,line);
    if(result)recover();
    return result;
  }
  static uint32_t checksum(uint32_t old,const uint8_t *p,size_t size) {
    return crc32(old,p,size);
  }
  explicit UsbSd(const char *where="/sdcard/ekimemo"):root(where) {
    snprintf(temp,sizeof temp,"%s/ew26.tmp",root);
    snprintf(journal,sizeof journal,"%s/ew26.txn",root);
  }
  bool recover() {
    if(exists(journal)){
      FILE *f=fopen(journal,"rb");if(!f)return false;
      char name[48];size_t n=fread(name,1,sizeof name,f);bool fail=ferror(f);fclose(f);
      if(fail)return false;
      if(n&&name[n-1]==0&&strlen(name)==n-1&&target(name)&&exists(backup)){
        if(exists(dest)){if(!erase(backup))return false;}
        else if(rename(backup,dest))return false;
      }
      if(!erase(journal))return false;
    }
    return !exists(temp)||erase(temp);
  }
  template<class IO>
  bool session(IO &io) {
    if(!directory(root)||!recover()){io.reply("ERR SD");return false;}
    io.reply("READY 2048");
    for(;;){
      char line[96];size_t used=0;
      for(;;) {
        uint8_t c;
        if(!io.receive(&c,1)){io.reply("ERR TIMEOUT");return false;}
        if(c=='\n')break;
        if(c<32||c>126||used>=sizeof(line)-1){io.reply("ERR COMMAND");return false;}
        line[used++]=c;
      }
      line[used]=0;
      if(!strcmp(line,"END")){io.reply("BYE");return true;}
      if(!strcmp(line,"EKISD1")){io.reply("READY 2048");continue;}
      if(!used)continue;
      const char *err=put(io,line);
      if(err) {
        recover();
        char msg[36];snprintf(msg,sizeof msg,"ERR %s",err);io.reply(msg);
        return false;
      }
    }
  }
};
}
