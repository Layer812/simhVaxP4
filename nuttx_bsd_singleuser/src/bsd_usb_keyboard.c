/* SPDX-License-Identifier: MIT
 * R26 EXPERIMENTAL USB-A direct boot HID host.
 * Actual TinyUSB host worker; no software keyboard and no USB-C PHY changes.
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
#include <stdbool.h>
#include "bsd_usb_keyboard.h"
#include "bsd_usb_hid_ascii.h"
#include "bsd_vax_monotonic.h"
#include "tusb.h"
extern int bsd_usbhs_prepare(void);
extern void bsd_usbhs_release(void);
extern bool bsd_usbhs_faulted(void);
enum {QSIZE=256};
static uint8_t queue[QSIZE];
static atomic_uint head,tail;
static atomic_int stop,armed;
static pthread_t thread;
static int started;
static int poisoned; /* failed TinyUSB lifecycle requires physical reset */
static int worker_result;
static uint8_t dev,hid_index;
static bool stalled;
static usb_kbd_keys keys;

static void nap(unsigned ms)
{
 struct timespec ts={.tv_sec=ms/1000,.tv_nsec=(long)(ms%1000)*1000000L};
 nanosleep(&ts,NULL);
}
uint32_t tusb_time_millis_api(void){return (uint32_t)(bsd_vax_monotonic_us()/1000);}
void tusb_time_delay_ms_api(uint32_t ms){nap(ms);}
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
/* PI4IOE5V6408 high address 0x44, P3 USB_5V_EN only.
 * Do not reset the chip or touch other latch/direction bits (PWROFF etc).
 * This is sole 0x44 writer in R26; future board service must serialize.
 */
static bool transfer(int fd,uint8_t reg,uint8_t *value,bool rd)
{
 uint8_t w[2]={reg,*value};
 struct i2c_msg_s m[2]={
  {.frequency=400000,.addr=0x44,.flags=rd?I2C_M_NOSTOP:0,.buffer=w,.length=rd?1:2},
  {.frequency=400000,.addr=0x44,.flags=I2C_M_READ,.buffer=value,.length=1}
 };
 struct i2c_transfer_s x={.msgv=m,.msgc=rd?2:1};
 return ioctl(fd,I2CIOC_TRANSFER,(unsigned long)(uintptr_t)&x)>=0;
}
static bool modify(int fd,uint8_t reg,bool set)
{
 uint8_t v=0;
 if(!transfer(fd,reg,&v,true))return false;
 uint8_t want=set?(v|8):(v&~8u);
 if(want!=v&&!transfer(fd,reg,&want,false))return false;
 return transfer(fd,reg,&v,true)&&((v&8)!=0)==set;
}
static bool vbus(int fd,bool on)
{
 if(!modify(fd,5,on))return false; /* output latch first */
 if(!on)return true;
 if(!modify(fd,7,false)||!modify(fd,3,true)){
   (void)modify(fd,5,false);return false;
 }
 return true;
}
void tuh_hid_mount_cb(uint8_t d,uint8_t i,const uint8_t *desc,uint16_t len)
{
 (void)desc;(void)len;
 if(dev||tuh_hid_interface_protocol(d,i)!=HID_ITF_PROTOCOL_KEYBOARD||
    tuh_hid_get_protocol(d,i)!=HID_PROTOCOL_BOOT)return;
 dev=d;hid_index=i;stalled=false;memset(&keys,0,sizeof(keys));
 printf("R26_USB_HID_KEYBOARD_READY addr=%u interface=%u\n",(unsigned)d,(unsigned)i);
 fflush(stdout);
}
void tuh_hid_umount_cb(uint8_t d,uint8_t i)
{
 if(d==dev&&i==hid_index){dev=0;stalled=false;memset(&keys,0,sizeof(keys));}
}
void tuh_hid_report_received_cb(uint8_t d,uint8_t i,const uint8_t *r,uint16_t len)
{
 if(d!=dev||i!=hid_index)return;
 uint8_t bytes[USB_KBD_MAX_BYTES];
 unsigned n=usb_kbd_report(&keys,r,len,bytes);
 if(n)push(bytes,n);
}
void tuh_hid_report_failed_cb(uint8_t d,uint8_t i,xfer_result_t result)
{
 if(d==dev&&i==hid_index&&result==XFER_RESULT_STALLED)stalled=true;
}
static void *worker(void *unused)
{
 (void)unused;
 worker_result=0;
 int fd=open("/dev/i2c0",O_RDWR);
 if(fd<0){fprintf(stderr,"R26_USB_VBUS_UNAVAILABLE\n");return NULL;}
 if(!vbus(fd,false)){
   fprintf(stderr,"R26_USB_VBUS_DISABLE_FAILED\n");close(fd);return NULL;
 }
 if(bsd_usbhs_prepare()){
   fprintf(stderr,"R26_USB_HS_PREPARE_FAILED\n");close(fd);return NULL;
 }
 const tusb_rhport_init_t init={.role=TUSB_ROLE_HOST,.speed=TUSB_SPEED_HIGH};
 bool host=tusb_rhport_init(1,&init);
 if(!host||bsd_usbhs_faulted()){poisoned=1;fprintf(stderr,"R26_USB_HOST_INIT_FAILED_USB_DISABLED\n");goto release;}
 if(!vbus(fd,true)){fprintf(stderr,"R26_USB_VBUS_ENABLE_FAILED\n");goto cleanup;}
 printf("R26_USB_A_HOST_READY\n");fflush(stdout);
 while(!atomic_load_explicit(&stop,memory_order_acquire)){
   if(bsd_usbhs_faulted())break;
   tuh_task_ext(0,false);
   if(bsd_usbhs_faulted())break;
   if(dev&&!stalled&&room()>=USB_KBD_MAX_BYTES&&tuh_hid_receive_ready(dev,hid_index))
     (void)tuh_hid_receive_report(dev,hid_index);
   nap(1);
 }
cleanup:
 if(!vbus(fd,false))worker_result=1;
 if(bsd_usbhs_faulted()){
   /* Partial class/endpoint allocation may be inconsistent. Avoid walking it.
    * Release resets only the USB HS controller; no restart this boot. */
   fprintf(stderr,"R26_FIX3_USB_ASSERT_ISOLATED_USB_DISABLED\n");
   worker_result=1;poisoned=1;
 } else if(!tuh_deinit(1)){worker_result=1;poisoned=1;}
release:
 bsd_usbhs_release();close(fd);dev=0;
 return NULL;
}
void bsd_usb_keyboard_start(void)
{
 if(started||poisoned)return;
 atomic_store(&head,0);atomic_store(&tail,0);
 atomic_store(&stop,0);atomic_store(&armed,0);
 dev=0;stalled=false;worker_result=0;memset(&keys,0,sizeof(keys));
 pthread_attr_t attr;
 if(pthread_attr_init(&attr))return;
 if(pthread_attr_setstacksize(&attr,8192)){pthread_attr_destroy(&attr);return;}
 started=pthread_create(&thread,&attr,worker,NULL)==0;
 pthread_attr_destroy(&attr);
 printf("R26_USB_WORKER_%s\n",started?"STARTED":"UNAVAILABLE");fflush(stdout);
}
int bsd_usb_keyboard_getc(void)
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
int bsd_usb_keyboard_stop(void)
{
 if(!started)return 0;
 atomic_store_explicit(&stop,1,memory_order_release);
 int rc=pthread_join(thread,NULL);
 if(rc)return rc;
 started=0;return worker_result;
}
