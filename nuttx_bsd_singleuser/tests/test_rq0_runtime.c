#define _POSIX_C_SOURCE 200809L
#include "bsd_rq0_runtime.h"
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

UNIT rq_unit[1];
static int configured, attached, allocs, frees, fail_second, fail_detach, fail_attach;
static int alloc_attempts;
static int set_calls, unset_calls;
static bsd_ramcow_index *held_index;
static uint8_t *held_data;

int bsd_rq0_configure(bsd_ramcow_index *index,uint32_t buckets,uint8_t *data,uint32_t dirty)
{
    assert(!configured && buckets == 8 && dirty == 4);
    assert(index && data && index != (void *)data);
    held_index=index;held_data=data;
    configured=1;set_calls++;
    return 0;
}
int bsd_rq0_unconfigure(void)
{
    assert(configured && !attached);
    assert(held_index && held_data);
    configured=0;unset_calls++;
    held_index=NULL;held_data=NULL;
    return 0;
}
int bsd_rq0_isavailable(UNIT *unit) { assert(unit==&rq_unit[0]);return attached; }
t_stat rq_attach(UNIT *unit, const char *path)
{
    assert(unit==&rq_unit[0]);assert(strcmp(path,BSD_RQ0_IMAGE_PATH)==0);
    if(fail_attach) return -1;
    assert(configured && !attached);attached=1;return SCPE_OK;
}
t_stat rq_detach(UNIT *unit)
{
    assert(unit==&rq_unit[0]);assert(configured && attached);
    if(fail_detach) return -1;
    attached=0;return SCPE_OK;
}
static void *external_alloc(void *ctx,size_t bytes,size_t alignment)
{
    (void)ctx;assert(alignment == 64);
    alloc_attempts++;
    if(fail_second && alloc_attempts % 2==0)return NULL;
    void *p=NULL;
    if(posix_memalign(&p,alignment,bytes))return NULL;
    allocs++;
    return p;
}
static void external_free(void *ctx,void *ptr)
{
    (void)ctx;assert(ptr);frees++;free(ptr);
}
int main(void)
{
    const bsd_rq0_runtime_config conf={.external_alloc=external_alloc,
        .external_free=external_free,.max_dirty=4,.buckets=8};
    bsd_rq0_runtime rt={0};
    assert(bsd_rq0_runtime_prepare(&rt,&conf)==-ENOENT);
    assert(alloc_attempts==0);
    assert(bsd_rq0_runtime_attach(&rt)==-EINVAL);
    FILE *f=fopen(BSD_RQ0_IMAGE_PATH,"w");assert(f);
    assert(fclose(f)==0);
    assert(bsd_rq0_runtime_prepare(&rt,&conf)==-EINVAL);
    assert(alloc_attempts==0);
    int fd=open(BSD_RQ0_IMAGE_PATH,O_WRONLY);assert(fd>=0);
    assert(ftruncate(fd,(off_t)BSD_RQ0_IMAGE_BYTES)==0);assert(close(fd)==0);
    fail_second=1;
    assert(bsd_rq0_runtime_prepare(&rt,&conf)==-ENOMEM);
    assert(allocs==1 && frees==1 && !configured);
    fail_second=0;
    assert(bsd_rq0_runtime_prepare(&rt,&conf)==0);
    assert(rt.ready==1 && !rt.attached && configured && set_calls==1);
    assert(bsd_rq0_runtime_prepare(&rt,&conf)==-EBUSY);
    fail_attach=1;
    assert(bsd_rq0_runtime_attach(&rt)==-EIO && !rt.attached);
    fail_attach=0;
    assert(bsd_rq0_runtime_attach(&rt)==0 && rt.attached);
    assert(bsd_rq0_runtime_attach(&rt)==-EBUSY);
    fail_detach=1;
    assert(bsd_rq0_runtime_shutdown(&rt)==-EIO);
    assert(rt.ready && rt.attached && configured);
    assert(frees==1); /* no premature free on uncertain detach */
    fail_detach=0;
    assert(bsd_rq0_runtime_shutdown(&rt)==0);
    assert(!configured && !rt.ready && !rt.dirty && !rt.index);
    assert(frees==3 && unset_calls==1 && !attached);
    assert(bsd_rq0_runtime_prepare(&rt,&conf)==0);
    assert(bsd_rq0_runtime_shutdown(&rt)==0);
    assert(frees==5 && unset_calls==2);
    assert(unlink(BSD_RQ0_IMAGE_PATH)==0);
    puts("PASS Core0 NuttX disk runtime: missing/wrong image guard, PSRAM-only alloc, partial cleanup, attach/detach, no UAF, restart");
    return 0;
}
