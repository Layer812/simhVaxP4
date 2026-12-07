/* SPDX-License-Identifier: MIT
 * A164 ExtPort1, I2C1 (GPIO0 SDA/GPIO1 SCL), address 0x6d.
 * Poll the actual Normal-mode event register. USB serial is independent.
 * One worker owns I2C, one VAX executor consumes the atomic SPSC queue.
 */
#include <nuttx/config.h>
#include <nuttx/i2c/i2c_master.h>
#include <sys/ioctl.h>
#include <fcntl.h>
#include <unistd.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "bsd_a164_keyboard.h"
#include "bsd_a164_ascii.h"

enum { QSIZE=128 };
static uint8_t queue[QSIZE];
static atomic_uint head,tail;
static atomic_int stop,armed;
static pthread_t thread;
static int started;
static void nap(unsigned ms)
{
  struct timespec ts={.tv_sec=ms/1000,.tv_nsec=(long)(ms%1000)*1000000L};
  nanosleep(&ts,NULL);
}
static int transfer(int fd,uint8_t reg,uint8_t *value,int rd)
{
  uint8_t writebuf[2]={reg,*value};
  struct i2c_msg_s msg[2]={
    {.frequency=400000,.addr=0x6d,.flags=rd?I2C_M_NOSTOP:0,
     .buffer=writebuf,.length=rd?1:2},
    {.frequency=400000,.addr=0x6d,.flags=I2C_M_READ,
     .buffer=value,.length=1}
  };
  struct i2c_transfer_s x={.msgv=msg,.msgc=rd?2:1};
  return ioctl(fd,I2CIOC_TRANSFER,(unsigned long)(uintptr_t)&x)>=0;
}
static int wr(int fd,uint8_t reg,uint8_t value){return transfer(fd,reg,&value,0);}
static int rd(int fd,uint8_t reg,uint8_t *value){*value=0;return transfer(fd,reg,value,1);}
static int configure(int fd)
{
  uint8_t fw,mode,cfg;
  if(!rd(fd,0xfe,&fw)||!wr(fd,0x10,0))return 0;
  nap(10);
  if(!wr(fd,0x01,0)||!wr(fd,0x02,0)||!wr(fd,0x00,1)||
     !rd(fd,0x10,&mode)||mode!=0||!rd(fd,0x00,&cfg)||!(cfg&1))return 0;
  printf("R25_A164_READY fw=0x%02x\n",(unsigned)fw);
  fflush(stdout);
  return 1;
}
static unsigned room(void)
{
  unsigned h=atomic_load_explicit(&head,memory_order_acquire);
  unsigned t=atomic_load_explicit(&tail,memory_order_relaxed);
  return QSIZE-1-((t-h)&(QSIZE-1));
}
static void push(const uint8_t *bytes,unsigned n)
{
  if(!atomic_load_explicit(&armed,memory_order_acquire)||n>room())return;
  unsigned t=atomic_load_explicit(&tail,memory_order_relaxed);
  for(unsigned i=0;i<n;i++){queue[t]=bytes[i];t=(t+1)&(QSIZE-1);}
  atomic_store_explicit(&tail,t,memory_order_release);
}
static void *worker(void *unused)
{
  (void)unused;
  int fd=-1,present=0;
  a164_keys keys={0};
  while(!atomic_load_explicit(&stop,memory_order_acquire)){
    if(fd<0)fd=open("/dev/i2c1",O_RDWR);
    if(fd>=0&&!present){
      present=configure(fd);
      if(present)memset(&keys,0,sizeof(keys));
    }
    if(!present){nap(250);continue;}
    unsigned hit=0;
    for(unsigned i=0;i<32&&room()>=4;++i){
      uint8_t raw,bytes[4];
      if(!rd(fd,0x20,&raw)){present=0;break;}
      if(raw==255)break;
      ++hit;
      unsigned n=a164_event(&keys,raw,bytes);
      if(n)push(bytes,n);
    }
    if(hit&&present&&!wr(fd,0x01,0))present=0;
    if(!present){memset(&keys,0,sizeof(keys));close(fd);fd=-1;}
    nap(10);
  }
  if(fd>=0)close(fd);
  return NULL;
}
void bsd_a164_start(void)
{
  if(started)return;
  atomic_store(&head,0);atomic_store(&tail,0);
  atomic_store(&stop,0);atomic_store(&armed,0);
  int rc=pthread_create(&thread,NULL,worker,NULL);
  started=(rc==0);
  printf("R25_A164_WORKER_%s\n",started?"STARTED":"UNAVAILABLE");
  fflush(stdout);
}
int bsd_a164_getc(void)
{
  if(!started)return -1;
  atomic_store_explicit(&armed,1,memory_order_release);
  unsigned h=atomic_load_explicit(&head,memory_order_relaxed);
  unsigned t=atomic_load_explicit(&tail,memory_order_acquire);
  if(h==t)return -1;
  int c=queue[h];
  atomic_store_explicit(&head,(h+1)&(QSIZE-1),memory_order_release);
  return c;
}
int bsd_a164_stop(void)
{
  if(!started)return 0;
  atomic_store_explicit(&stop,1,memory_order_release);
  int rc=pthread_join(thread,NULL);
  if(!rc)started=0;
  return rc;
}
