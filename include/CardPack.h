#pragma once
#include "UsbSd.h"

namespace eki {
// Reserved tail of the 7 MiB app0 slot, after the executable. Read-only
// on device. A new upload has a new token even if the images are identical.
struct CardPack {
  static constexpr uint32_t address=0x380000, capacity=0x710000-address;
  static constexpr uint32_t cardBytes=90444, entryBytes=32+4+cardBytes;
  uint64_t token=0;
  uint32_t count=0, expected=0, written=0, kept=0, pos=0;
  struct Header {
    char magic[8];
    uint64_t token;
    uint32_t count,crc;
  };
  static_assert(sizeof(Header)==24,"pack header");
  template<class Source>
  bool pending(Source &src,uint64_t done) {
    Header h{};
    if(!src.readAt(0,&h,sizeof h)||memcmp(h.magic,"EKICARD1",8)||
       !h.token||h.token==done||!h.count||h.count>(capacity-sizeof h)/entryBytes)return false;
    token=h.token;count=h.count;expected=h.crc;
    return true;
  }
  template<class Source>
  struct Input {
    CardPack &pack;
    Source &src;
    uint32_t cursor;
    void progress(const char *name){src.progress(pack.pos+1,pack.count,name);}
    void pump(){src.pump();}
    void reply(const char *s){
      if(!strcmp(s,"SAME"))++pack.kept;
      else if(!strcmp(s,"DONE"))++pack.written;
    }
    bool receive(uint8_t *data,size_t n){
      if(!src.readAt(cursor,data,n))return false;
      cursor+=n;return true;
    }
  };
  template<class Source>
  const char *install(Source &src,UsbSd &sd) {
    // Reject interrupted flash uploads before changing a single SD file.
    uint32_t crc=0;
    uint8_t buf[1024];
    const uint32_t end=sizeof(Header)+count*entryBytes;
    for(uint32_t off=0;off<end;) {
      uint32_t n=end-off;if(n>sizeof buf)n=sizeof buf;
      if(!src.readAt(off,buf,n))return "FLASH";
      if(!off)memset(buf+20,0,4);
      crc=UsbSd::checksum(crc,buf,n);off+=n;
      if(!(off%32768))src.pump();
    }
    if(crc!=expected)return "PACK CRC";
    written=kept=0;
    for(pos=0;pos<count;++pos) {
      uint32_t off=sizeof(Header)+pos*entryBytes;
      uint8_t meta[36];
      if(!src.readAt(off,meta,sizeof meta)||meta[31])return "INDEX";
      Input<Source> io{*this,src,off+36};
      const char *error=sd.installCard(io,(const char*)meta,u32(meta+32));
      if(error)return error;
    }
    return written+kept==count?nullptr:"COUNT";
  }
};
}
