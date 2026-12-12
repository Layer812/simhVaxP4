/* Host-only: build the real NuttX app entrypoint against a SIMH ABI mock. */
#define _POSIX_C_SOURCE 200809L
#include "../src/bsd_board_psram.h"
#include "../src/bsd_vax_guest_ram.h"
#include "stubs/vax_defs.h"
#include "stubs/bsd_guest_session.h"
#include "stubs/bsd_guest_boot_worker.h"
#include <assert.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int simhbsd_main(int argc,char**argv);
DEVICE nvr_dev;
uint8 *nvr;
uint8 nvr_empty_valid[NVRSIZE];
t_bool ka_hltenab;
uint32 *M;
static uint8 nvrram[NVRSIZE];
static int calls, frees, bad, should_fail_board;
static void* cow_ptr;
static void* alloc_ext(void *ctx,size_t bytes,size_t align)
{(void)ctx;void *p=NULL;int rc=posix_memalign(&p,align,bytes);if(rc)return NULL;memset(p,0x66,bytes);calls++;return p;}
static void free_ext(void *ctx,void*p)
{(void)ctx;frees++;free(p);}
static int verify_ext(void *ctx,const void *p,size_t n)
{(void)ctx;return p&&n&&!bad;}
int simhp4_board_psram(struct simhp4_board_psram *out)
{
 if(should_fail_board)return -ENOSYS;
 out->context=NULL;out->alloc=alloc_ext;out->release=free_ext;out->external=verify_ext;
 return 0;
}
int bsd_guest_prepare(bsd_guest_session *s,const bsd_rq0_runtime_config *c)
{
 cow_ptr=c->external_alloc(c->context,4096,64);
 if(!cow_ptr)return -ENOMEM;
 s->state=BSD_GUEST_DISK_READY;
 return 0;
}
int bsd_guest_attach_rq0(bsd_guest_session *s)
{s->state=BSD_GUEST_RQ_ATTACHED;return 0;}
int bsd_guest_arm_singleuser(bsd_guest_session *s)
{s->state=BSD_GUEST_BOOT_ARMED;return 0;}
int bsd_guest_shutdown(bsd_guest_session *s,int stopped)
{assert(stopped);assert(cow_ptr);free_ext(NULL,cow_ptr);cow_ptr=NULL;s->state=BSD_GUEST_STOPPED;return 0;}
int bsd_guest_boot_worker_start(bsd_guest_boot_worker *w,bsd_guest_session *s)
{assert(s->state==BSD_GUEST_BOOT_ARMED);w->started=1;return 0;}
int bsd_guest_boot_worker_status(const bsd_guest_boot_worker *w)
{assert(w->started);return 1;}
int bsd_guest_boot_worker_stop_join(bsd_guest_boot_worker *w)
{assert(w->started);w->started=0;return 0;}
int32 sim_finit(void){return 1;}
int sim_timer_init(void){return 0;}
int sim_ttinit(void){return SCPE_OK;}
int sim_ttclose(void){return SCPE_OK;}
t_stat nvr_reset(DEVICE *p){assert(p==&nvr_dev);nvr=nvrram;return SCPE_OK;}
void wtc_set_valid(void){}
int simhp4_vax_keyboard_init(void){return 1;}
t_stat run_cmd(int32 flag,const char*arg)
{
 assert(flag==RU_BOOT&&strcmp(arg,"CPU")==0);assert(ka_hltenab==TRUE);
 assert(nvr[0]==0x55 && nvr[127]==0x55);
 M=bsd_vax_guest_ram_calloc(1024,sizeof(uint32));
 assert(M && M[0]==0);
 return SCPE_OK;
}
int main(void)
{
 memset(nvr_empty_valid,0x55,sizeof(nvr_empty_valid));
 char*args[]={"simhbsd",NULL};
 assert(simhbsd_main(2,args)==2);
 should_fail_board=1;
 assert(simhbsd_main(1,args)==3);
 assert(calls==0 && frees==0);
 should_fail_board=0;
 bad=1; /* board fails to attest COW memory */
 assert(simhbsd_main(1,args)==1);
 assert(calls==1 && frees==1); /* rejected before any guest VAX start */
 bad=0;
 assert(simhbsd_main(1,args)==0);
 assert(cow_ptr==NULL && M==NULL);
 assert(calls==3 && frees==3); /* initial COW reject, valid COW and RAM */
 puts("PASS real NuttX entrypoint against host SIMH ABI: external-memory-only guard, NVR, RQ0/ROM startup and joined shutdown");
 return 0;
}
