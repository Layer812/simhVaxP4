#define _POSIX_C_SOURCE 200809L
#include "bsd_guest_boot_worker.h"
#include "bsd_vax_keyboard_nuttx.h"
#include <assert.h>
#include <errno.h>
#include <stdint.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

volatile int32_t ka_bdr;
static uint8_t output[32];
static unsigned outlen;
/* Provide fake RQ runtime only; boot-thread logic uses real state machine. */
int bsd_rq0_runtime_prepare(bsd_rq0_runtime*rt,const bsd_rq0_runtime_config*cfg)
{(void)cfg;rt->ready=1;return 0;}
int bsd_rq0_runtime_attach(bsd_rq0_runtime*rt) { rt->attached=1;return 0; }
int bsd_rq0_runtime_shutdown(bsd_rq0_runtime*rt) { rt->ready=rt->attached=0;return 0; }
static void nap_ms(long ms)
{struct timespec t={.tv_sec=0,.tv_nsec=ms*1000000L};nanosleep(&t,NULL);}

int main(void)
{
    assert(simhp4_vax_keyboard_init()==1);
    bsd_guest_session guest={0};
    bsd_rq0_runtime_config cfg={0};
    assert(bsd_guest_prepare(&guest,&cfg)==0);
    assert(bsd_guest_attach_rq0(&guest)==0);
    assert(bsd_guest_arm_singleuser(&guest)==0);
    bsd_guest_boot_worker w={0};
    assert(bsd_guest_boot_worker_start(&w,&guest)==0);
    assert(bsd_guest_boot_worker_start(&w,&guest)==-EINVAL);
    nap_ms(20);
    assert(outlen==0);
    int diag[]={5,4,3,8};
    for(int i=0;i<4;i++){ka_bdr=diag[i];nap_ms(35);}
    for(int k=0;k<500;k++) {
        uint8_t byte=0;
        if (bsd_vax_keyboard_dequeue(&byte)==1) output[outlen++]=byte;
        if(bsd_guest_boot_worker_status(&w)==1)break;
        nap_ms(10);
    }
    assert(bsd_guest_boot_worker_status(&w)==1);
    assert(outlen==15 && simhp4_vax_keyboard_dequeue_count()==15);
    assert(memcmp(output,"BOOT/R5:2 DUA0\r",15)==0);
    assert(bsd_guest_boot_worker_stop_join(&w)==0);
    assert(bsd_guest_boot_worker_status(&w)==-EINVAL);
    assert(bsd_guest_shutdown(&guest,1)==0);
    puts("PASS POSIX supervisor + REAL NuttX FIFO: 5-4-3-8, 15 consumed bytes, join and cleanup");
    return 0;
}
