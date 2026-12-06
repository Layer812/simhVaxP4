#define _POSIX_C_SOURCE 200809L
#include "bsd_guest_session.h"
#include "bsd_vax_boot_port.h"
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

UNIT rq_unit[2];
volatile int32_t ka_bdr;
static uint8_t fifo[32];
static unsigned queued, pending, dequeued, callbacks, read_failures;
static unsigned allocs, frees;
static int failed_detach;

uint32_t simhp4_vax_keyboard_pending_count(void) { return pending; }
uint32_t simhp4_vax_keyboard_dequeue_count(void) { return dequeued; }
int simhp4_vax_keyboard_enqueue(uint8_t byte)
{
    if (pending || queued >= sizeof(fifo)) return 0;
    fifo[queued++] = byte;
    pending = 1;
    return 1;
}
static void consumed(void) { if (pending) { pending = 0; dequeued++; } }
static void done(UNIT *u, t_stat code) { assert(u == &rq_unit[0]); assert(code == SCPE_OK); callbacks++; }
int sim_printf(const char *fmt, ...) {(void)fmt; return 0;}

t_stat rq_attach(UNIT *u, const char *s) { return bsd_rq0_attach(u, s); }
t_stat rq_detach(UNIT *u) { return failed_detach ? SCPE_IOERR : bsd_rq0_detach(u); }
t_stat sim_disk_rdsect_a(UNIT*u,t_lba l,uint8*b,t_seccnt*d,t_seccnt n,DISK_PCALLBACK c) { (void)u;(void)l;(void)b;(void)d;(void)n;(void)c;return SCPE_IOERR; }
t_stat sim_disk_wrsect_a(UNIT*u,t_lba l,uint8*b,t_seccnt*d,t_seccnt n,DISK_PCALLBACK c) { (void)u;(void)l;(void)b;(void)d;(void)n;(void)c;return SCPE_IOERR; }
t_stat sim_disk_reset(UNIT*u) {(void)u;return SCPE_OK;}
t_stat sim_disk_unload(UNIT*u) {(void)u;return SCPE_OK;}
t_stat sim_disk_perror(UNIT*u,const char*m) {(void)u;(void)m;return SCPE_OK;}
t_stat sim_disk_clearerr(UNIT*u) {(void)u;return SCPE_OK;}
t_bool sim_disk_isavailable(UNIT*u) {(void)u;return FALSE;}

static void *xalloc(void *ctx, size_t n, size_t align)
{
    (void)ctx;
    void *p=NULL;
    if (posix_memalign(&p,align,n)!=0) return NULL;
    allocs++;
    return p;
}
static void xfree(void *ctx, void *p) { (void)ctx; frees++; free(p); }
static bsd_rq0_runtime_config cfg={.external_alloc=xalloc,.external_free=xfree,.max_dirty=8,.buckets=16};
static int enqueue_fault(void *opaque, uint8_t byte) {(void)opaque;(void)byte;return -1;}

int main(void)
{
    int fd=open(BSD_RQ0_IMAGE_PATH,O_WRONLY|O_CREAT|O_EXCL,0600);
    assert(fd>=0);
    assert(ftruncate(fd,(off_t)BSD_RQ0_IMAGE_BYTES)==0);
    uint8_t block[512];memset(block,0x56,sizeof(block));
    assert(pwrite(fd,block,sizeof(block),512)==512);
    assert(close(fd)==0);
    bsd_guest_session s={0};
    assert(bsd_guest_arm_singleuser(&s)==-EINVAL);
    assert(bsd_guest_attach_rq0(&s)==-EINVAL);
    assert(bsd_guest_prepare(&s,&cfg)==0);
    assert(s.state==BSD_GUEST_DISK_READY && allocs==2);
    assert(bsd_guest_prepare(&s,&cfg)==-EBUSY);
    assert(bsd_guest_boot_tick(&s,&(struct simhp4_su_sample){0},bsd_vax_boot_enqueue,NULL)==-EINVAL);
    assert(bsd_guest_attach_rq0(&s)==0);
    assert(s.state==BSD_GUEST_RQ_ATTACHED && bsd_rq0_isavailable(&rq_unit[0]));
    assert(bsd_guest_shutdown(&s,0)==-EBUSY);
    assert(bsd_guest_arm_singleuser(&s)==0);
    assert(bsd_guest_arm_singleuser(&s)==-EINVAL); /* exactly one injection */
    struct simhp4_su_sample sample={.monotonic_ms=100};
    for(unsigned i=0;i<30;i++) {sample.ka_bdr_low_nibble=7;sample.monotonic_ms+=10;
        assert(bsd_guest_boot_tick(&s,&sample,bsd_vax_boot_enqueue,NULL)==0);}
    assert(queued==0);
    const uint8_t seq[]={5,4,3,8};
    for(unsigned i=0;i<4;i++) {sample.ka_bdr_low_nibble=seq[i];sample.monotonic_ms+=10;
        assert(bsd_guest_boot_tick(&s,&sample,bsd_vax_boot_enqueue,NULL)==0);}
    sample.monotonic_ms+=260;
    assert(bsd_guest_boot_tick(&s,&sample,bsd_vax_boot_enqueue,NULL)==0);
    assert(queued==1);
    int rc=0;
    for(int tries=0;tries<100 && rc!=1;tries++) {
        consumed();sample.fifo_pending=pending;sample.fifo_dequeued=dequeued;sample.monotonic_ms+=10;
        rc=bsd_guest_boot_tick(&s,&sample,bsd_vax_boot_enqueue,NULL);
        if(rc==0) {sample.monotonic_ms+=10;rc=bsd_guest_boot_tick(&s,&sample,bsd_vax_boot_enqueue,NULL);}
        assert(rc>=0);
    }
    assert(rc==1 && queued==15 && memcmp(fifo,"BOOT/R5:2 DUA0\r",15)==0);
    assert(bsd_guest_boot_tick(&s,&sample,bsd_vax_boot_enqueue,NULL)==1 && queued==15);
    /* Real Linux host syscall and real COW logic, no media write. */
    t_seccnt n=0;
    uint8_t write_sector[512],read_sector[512];memset(write_sector,0xa3,sizeof(write_sector));
    assert(bsd_rq0_wrsect_a(&rq_unit[0],1,write_sector,&n,1,done)==SCPE_OK && n==1);
    assert(bsd_rq0_rdsect_a(&rq_unit[0],1,read_sector,&n,1,done)==SCPE_OK);
    assert(read_sector[0]==0xa3 && callbacks==2);
    fd=open(BSD_RQ0_IMAGE_PATH,O_RDONLY);assert(fd>=0);
    assert(pread(fd,read_sector,sizeof(read_sector),512)==512 && read_sector[0]==0x56);
    assert(close(fd)==0);
    assert(bsd_rq0_dirty_count()==1);
    failed_detach=1;
    assert(bsd_guest_shutdown(&s,1)==-EIO && frees==0 && s.disk.ready);
    failed_detach=0;
    assert(bsd_guest_shutdown(&s,1)==0 && frees==2);
    assert(s.state==BSD_GUEST_STOPPED && s.disk.ready==0);
    assert(bsd_guest_prepare(&s,&cfg)==-EBUSY);
    /* A new guest session is a fresh boot and a fresh COW arena. */
    bsd_guest_session another={0};
    queued=pending=dequeued=0;
    assert(bsd_guest_prepare(&another,&cfg)==0);
    assert(bsd_guest_attach_rq0(&another)==0);
    assert(bsd_rq0_dirty_count()==0);
    assert(bsd_guest_arm_singleuser(&another)==0);
    memset(&sample,0,sizeof(sample));sample.monotonic_ms=1000;
    for(unsigned i=0;i<4;i++) {sample.ka_bdr_low_nibble=seq[i];sample.monotonic_ms+=10;
        assert(bsd_guest_boot_tick(&another,&sample,bsd_vax_boot_enqueue,NULL)==0);}
    sample.monotonic_ms+=250;
    assert(bsd_guest_boot_tick(&another,&sample,enqueue_fault,NULL)==-EIO);
    assert(bsd_guest_boot_tick(&another,&sample,bsd_vax_boot_enqueue,NULL)==-EIO);
    assert(queued==0); /* no mult-user fallback; no retry */
    assert(bsd_guest_shutdown(&another,1)==0 && frees==4);
    ka_bdr=0x1238;
    struct simhp4_su_sample snap={0};
    assert(bsd_vax_boot_snapshot(&snap)==0 && snap.ka_bdr_low_nibble==8 && snap.monotonic_ms>0);
    assert(bsd_vax_boot_snapshot(NULL)==-EINVAL);
    assert(unlink(BSD_RQ0_IMAGE_PATH)==0);
    assert(!read_failures);
    puts("PASS integrated NuttX guest session: RQ0 O_RDONLY+COW, ROM BDR 5-4-3-8, 15 ACKed boot bytes, no fallback, safe PSRAM lifecycle");
    return 0;
}
