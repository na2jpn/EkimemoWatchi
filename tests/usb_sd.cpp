// POSIX serial peer for the real firmware receiver, driven by usb_sd.py.
#include "UsbSd.h"
#include <poll.h>
#include <unistd.h>
#include <stdlib.h>
struct Port {
  int fd;
  void pump() {}
  void progress(const char*) {}
  void reply(const char *s) {dprintf(fd,"EKISD1 %s\n",s);}
  bool receive(uint8_t *p,size_t n) {
    while(n) {
      pollfd f{fd,POLLIN,0};
      if(poll(&f,1,3000)<=0)return false;
      auto got=read(fd,p,n);
      if(got<=0)return false;
      n-=got;p+=got;
    }
    return true;
  }
};
int main(int argc,char **argv) {
  if(argc!=3)return 2;
  Port io{atoi(argv[1])};
  eki::UsbSd sd(argv[2]);
  uint8_t request[8];
  if(!io.receive(request,8)||memcmp(request,"\nEKISD1\n",8))return 3;
  dprintf(io.fd,"GNSS: requested mode 3\n");
  return sd.session(io)?0:1;
}
