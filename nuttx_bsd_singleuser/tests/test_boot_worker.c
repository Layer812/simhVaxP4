#define _POSIX_C_SOURCE 200809L
#include "bsd_guest_boot_worker.h"
#include <assert.h>
#include <errno.h>
#include <stdint.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

volatile int32_t ka_bdr;
static atomic_uint pending, dequeue_count, outlen;
static uint8_t output[32];
uint32_t simhp4_vax_keyboard_pending_count(void) { return atomic_load(&pending); }
uint32_t simhp4_vax_keyboard_dequeue_count(void) { return atomic_load(&dequeue_count); }
int simhp4_vax_keyboard_enqueue(uint8_t byte)
{
    if (atomic_load(&pending)) return 0;
    unsigned n=atomic_load(&outlen);
    if(n>=sizeof(output)) return 0;
    output[n]=byte;
    atomic_store(&outlen,n+1);
    atomic_store(&pending,1);
    return 1;
}
/* Provide fake RQ runtime only; boot-thread logic uses real state machine. */
int bsd_rq0_runtime_prepare(bsd_rq0_runtime*rt,const bsd_rq0_runtime_config*cfg)
{(void)cfg;rt->ready=1;return 0;}
int bsd_rq0_runtime_attach(bsd_rq0_runtime*rt) { rt->attached=1;return 0; }
int bsd_rq0_runtime_shutdown(bsd_rq0_runtime*rt) { rt->ready=rt->attached=0;return 0; }
static void nap_ms(long ms)
{struct timespec t={.tv_sec=0,.tv_nsec=ms*1000000L};nanosleep(&t,NULL);}

int main(void)
{
    bsd_guest_session guest={0};
    bsd_rq0_runtime_config cfg={0};
    assert(bsd_guest_prepare(&guest,&cfg)==0);
    assert(bsd_guest_attach_rq0(&guest)==0);
    assert(bsd_guest_arm_singleuser(&guest)==0);
    bsd_guest_boot_worker w={0};
    assert(bsd_guest_boot_worker_start(&w,&guest)==0);
    assert(bsd_guest_boot_worker_start(&w,&guest)==-EINVAL);
    nap_ms(20);
    assert(atomic_load(&outlen)==0);
    int diag[]={5,4,3,8};
    for(int i=0;i<4;i++){ka_bdr=diag[i];nap_ms(35);}
    for(int k=0;k<500;k++) {
        if(atomic_exchange(&pending,0))atomic_fetch_add(&dequeue_count,1);
        if(bsd_guest_boot_worker_status(&w)==1)break;
        nap_ms(10);
    }
    assert(bsd_guest_boot_worker_status(&w)==1);
    assert(atomic_load(&outlen)==15);
    assert(memcmp(output,"BOOT/R5:2 DUA0\r",15)==0);
    assert(bsd_guest_boot_worker_stop_join(&w)==0);
    assert(bsd_guest_boot_worker_status(&w)==-EINVAL);
    assert(bsd_guest_shutdown(&guest,1)==0);
    puts("PASS actual pthread supervisor: 5-4-3-8, 15 FIFO ACKs, join and cleanup");
    return 0;
}
