#pragma once
#include <stdint.h>
#include <string.h>
namespace eki {
// A GSV cycle may span several messages. Never mix half a new cycle
// with the previous one, or count satellites with blank C/N0 as tracked.
struct SatView {
  enum { GP, BD, GL, Systems };
  struct Counts {
    unsigned seen[Systems]={}, heard[Systems]={};
    bool valid[Systems]={};
    unsigned total=0,at30=0,at40=0,peak=0;
    bool available() const {return valid[GP]||valid[BD]||valid[GL];}
  };
  struct Block {
    uint16_t id[32]={};
    uint8_t level[32]={};
    unsigned n=0;
    void add(uint16_t sv,uint8_t cn) {
      for(unsigned i=0;i<n;++i) if(id[i]==sv) {
        if(cn>level[i]) level[i]=cn;
        return;
      }
      if(n<32) {id[n]=sv;level[n]=cn;++n;}
    }
  };
  struct Group {
    Block pending,last;
    uint32_t since=0,stamp=0;
    unsigned next=0,pages=0,visible=0;
    bool complete=false;
  } groups[Systems];
  static int number(const char *&p,bool blank=false) {
    if(*p==',' || *p=='*') return blank?0:-1;
    int value=0;
    while(*p>='0' && *p<='9') {
      value=value*10+(*p++-'0');
      if(value>999) return -1;
    }
    return *p==',' || *p=='*' ? value:-1;
  }
  // line is a complete, checksum-validated $xxGSV sentence.
  void observe(const char *line,uint32_t now) {
    int sys=!strncmp(line+1,"GP",2)?GP:!strncmp(line+1,"GL",2)?GL:
      (!strncmp(line+1,"BD",2)||!strncmp(line+1,"GB",2))?BD:-1;
    if(sys<0) return;
    const char *p=line+7;
    int pages=number(p);if(pages<1||pages>8||*p++!=',') return;
    int page=number(p);if(page<1||page>pages||*p++!=',') return;
    int visible=number(p);
    if(visible<0||visible>32||pages!=(visible?(visible+3)/4:1)) return;
    Group &g=groups[sys];
    if(page==1) {
      g.pending.n=0;g.since=now;g.pages=pages;g.visible=visible;g.next=1;
    }
    if(g.next!=unsigned(page)||g.pages!=unsigned(pages)||g.visible!=unsigned(visible)||now-g.since>=2500) {
      g.next=0;return;
    }
    g.next=0;
    for(int i=0;i<4 && (page-1)*4+i<visible;++i) {
      if(*p++!=',') return;
      int sv=number(p);
      if(sv<=0||*p++!=',') return;
      int elevation=number(p,true);if(elevation<0 || *p++!=',') return;
      int azimuth=number(p,true);if(azimuth<0 || *p++!=',') return;
      int cn=number(p,true);if(cn<0||cn>99) return;
      g.pending.add(sv,cn);
    }
    if(page<pages) {g.next=page+1;return;}
    g.last=g.pending;g.stamp=now;g.complete=true;
  }
  Counts counts(uint32_t now) const {
    Counts s;
    for(int k=0;k<Systems;++k) {
      const Group &g=groups[k];
      if(!g.complete || now-g.stamp>=8000) continue;
      s.valid[k]=true;s.seen[k]=g.last.n;
      for(unsigned j=0;j<g.last.n;++j) {
        unsigned cn=g.last.level[j];
        if(!cn) continue;
        ++s.heard[k];++s.total;
        if(cn>=30) ++s.at30;
        if(cn>=40) ++s.at40;
        if(cn>s.peak) s.peak=cn;
      }
    }
    return s;
  }
};
}
