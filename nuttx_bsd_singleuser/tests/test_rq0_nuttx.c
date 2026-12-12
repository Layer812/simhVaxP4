#define _POSIX_C_SOURCE 200809L
#include "../src/bsd_rq0_nuttx.h"
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
UNIT rq_unit[2];
static int callbacks, last_status, fallbacks;
int sim_printf(const char *fmt, ...)
{ (void)fmt; return 0; }
t_stat sim_disk_unload(UNIT *u) { (void)u; fallbacks++; return SCPE_OK; }
t_stat sim_disk_perror(UNIT *u, const char *m) { (void)u;(void)m; fallbacks++; return SCPE_OK; }
t_stat sim_disk_clearerr(UNIT *u) { (void)u; fallbacks++; return SCPE_OK; }
static void done(UNIT *u, t_stat status)
{
    assert(u == &rq_unit[0]);
    ++callbacks;
    last_status = status;
}
t_stat sim_disk_rdsect_a(UNIT*u,t_lba l,uint8*b,t_seccnt*d,t_seccnt n,DISK_PCALLBACK c)
{ (void)u;(void)l;(void)b;(void)d;(void)n;(void)c;fallbacks++;return SCPE_OK; }
t_stat sim_disk_wrsect_a(UNIT*u,t_lba l,uint8*b,t_seccnt*d,t_seccnt n,DISK_PCALLBACK c)
{ (void)u;(void)l;(void)b;(void)d;(void)n;(void)c;fallbacks++;return SCPE_OK; }
t_stat sim_disk_reset(UNIT *u){(void)u;fallbacks++;return SCPE_OK;}
t_bool sim_disk_isavailable(UNIT *u){(void)u;fallbacks++;return TRUE;}
static bsd_ramcow_index entries[16];
static uint8_t differences[8*512];
int main(void)
{
    int fd = open(BSD_RQ0_IMAGE_PATH, O_CREAT|O_EXCL|O_RDWR, 0600);
    assert(fd >= 0);
    assert(ftruncate(fd,(off_t)BSD_RQ0_IMAGE_BYTES)==0);
    uint8_t pattern[3*512];
    memset(pattern,0x12,sizeof(pattern));
    assert(pwrite(fd,pattern,sizeof(pattern),0)==(ssize_t)sizeof(pattern));
    memset(pattern,0x34,sizeof(pattern));
    assert(pwrite(fd,pattern,sizeof(pattern), (off_t)(99*512))==(ssize_t)sizeof(pattern));
    assert(close(fd)==0);
    assert(bsd_rq0_configure(entries,16,differences,8)==0);
    assert(bsd_rq0_attach(&rq_unit[0],"/no/other/path")==SCPE_ARG);
    assert(bsd_rq0_attach(&rq_unit[0],BSD_RQ0_IMAGE_PATH)==SCPE_OK);
    assert(bsd_rq0_unconfigure()==-EBUSY);
    assert(bsd_rq0_configure(entries,16,differences,8)==-EBUSY);
    assert((rq_unit[0].flags & UNIT_ATT)!=0);
    assert((rq_unit[0].flags & UNIT_RO)==0);
    assert(rq_unit[0].fileref==NULL && rq_unit[0].up8==NULL);
    assert(bsd_rq0_isavailable(&rq_unit[0]));
    assert(bsd_rq0_attach(&rq_unit[0],BSD_RQ0_IMAGE_PATH)==SCPE_ALATT);
    t_seccnt n=0;
    uint8_t sample[3*512];
    memset(sample,0,sizeof(sample));
    assert(bsd_rq0_rdsect_a(&rq_unit[0],0,sample,&n,3,done)==SCPE_OK);
    assert(callbacks==1 && last_status==SCPE_OK && n==3 && sample[0]==0x12);
    memset(sample,0xa5,sizeof(sample));
    assert(bsd_rq0_wrsect_a(&rq_unit[0],1,sample,&n,3,done)==SCPE_OK);
    assert(callbacks==2 && last_status==SCPE_OK && n==3);
    memset(sample,0,sizeof(sample));
    assert(bsd_rq0_rdsect_a(&rq_unit[0],1,sample,&n,3,done)==SCPE_OK);
    assert(callbacks==3 && sample[0]==0xa5 && sample[1024]==0xa5);
    /* The host fd was opened only O_RDONLY: backing disk is unchanged. */
    fd=open(BSD_RQ0_IMAGE_PATH,O_RDONLY);assert(fd>=0);
    memset(sample,0,sizeof(sample));
    assert(pread(fd,sample,3*512,0)==3*512);
    assert(sample[512]==0x12 && sample[1024]==0x12);
    assert(close(fd)==0);
    assert(bsd_rq0_rdsect_a(&rq_unit[0],BSD_RQ0_IMAGE_SECTORS,sample,&n,1,done)==SCPE_IOERR);
    assert(callbacks==4 && last_status==SCPE_IOERR && n==0);
    assert(bsd_rq0_rdsect_a(&rq_unit[1],0,sample,&n,1,NULL)==SCPE_OK);
    assert(bsd_rq0_wrsect_a(&rq_unit[1],0,sample,&n,1,NULL)==SCPE_OK);
    assert(bsd_rq0_reset(&rq_unit[1])==SCPE_OK);
    assert(bsd_rq0_isavailable(&rq_unit[1]));
    assert(fallbacks==4);
    assert(bsd_rq0_reset(&rq_unit[0])==SCPE_OK);
    assert(bsd_rq0_dirty_count()==3);
    assert(bsd_rq0_perror(&rq_unit[0], "test I/O error")==SCPE_OK);
    assert(bsd_rq0_clearerr(&rq_unit[0])==SCPE_OK);
    assert(bsd_rq0_unload(&rq_unit[1])==SCPE_OK);
    assert(bsd_rq0_perror(&rq_unit[1], "delegated")==SCPE_OK);
    assert(bsd_rq0_clearerr(&rq_unit[1])==SCPE_OK);
    assert(fallbacks==7);
    assert(bsd_rq0_unload(&rq_unit[0])==SCPE_OK);
    assert(!bsd_rq0_isavailable(&rq_unit[0]));
    assert(bsd_rq0_dirty_count()==0);
    assert(bsd_rq0_detach(&rq_unit[0])==SCPE_UNATT);
    assert(bsd_rq0_attach(&rq_unit[0],BSD_RQ0_IMAGE_PATH)==SCPE_OK);
    assert(bsd_rq0_rdsect_a(&rq_unit[0],1,sample,&n,1,done)==SCPE_OK);
    assert(sample[0]==0x12 && bsd_rq0_dirty_count()==0);
    assert(bsd_rq0_detach(&rq_unit[0])==SCPE_OK);
    assert(bsd_rq0_unconfigure()==0);
    assert(bsd_rq0_unconfigure()==-EINVAL);
    assert(bsd_rq0_attach(&rq_unit[0],BSD_RQ0_IMAGE_PATH)==SCPE_ARG);
    assert(bsd_rq0_configure(entries,16,differences,8)==0);
    assert(bsd_rq0_unconfigure()==0);
    assert(unlink(BSD_RQ0_IMAGE_PATH)==0);
    puts("PASS real RQ0 ABI shim: pristine O_RDONLY, RAM-COW, one callback, errors, delegate, reset/detach");
    return 0;
}
