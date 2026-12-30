#include "CardPack.h"
#include <cassert>
#include <vector>
#include <fstream>
#include <iterator>

struct Source {
  std::vector<uint8_t> bytes;
  unsigned progressCount=0;
  bool readAt(uint32_t off,void* dst,size_t n) {
    if(off+n>bytes.size())return false;
    memcpy(dst,bytes.data()+off,n);return true;
  }
  void pump(){}
  void progress(unsigned i,unsigned count,const char *name){
    ++progressCount;
    assert(i==progressCount&&i<=count&&!strncmp(name,"cards/",6));
  }
};
int main(int argc,char** argv) {
  assert(argc==3);
  std::ifstream f(argv[1],std::ios::binary);
  Source src;
  src.bytes.assign(std::istreambuf_iterator<char>(f),{});
  eki::UsbSd sd(argv[2]);
  eki::CardPack pack;
  assert(pack.pending(src,0));
  assert(!pack.pending(src,pack.token));
  src.bytes.back()^=1;
  const char *error=pack.install(src,sd);
  assert(error&&!strcmp(error,"PACK CRC")&&!src.progressCount);
  src.bytes.back()^=1;
  error=pack.install(src,sd);
  if(error)fprintf(stderr,"%s\n",error);
  assert(!error&&src.progressCount==pack.count);
  printf("%u %u\n",pack.written,pack.kept);
}
