#ifndef STUB_BSD_GUEST_SESSION_H
#define STUB_BSD_GUEST_SESSION_H
#include <stddef.h>
#include <stdint.h>
typedef void*(*bsd_external_alloc_t)(void *,size_t,size_t);
typedef void(*bsd_external_free_t)(void *,void*);
typedef struct {
 void *context;
 bsd_external_alloc_t external_alloc;
 bsd_external_free_t external_free;
 uint32_t max_dirty;
 uint32_t buckets;
} bsd_rq0_runtime_config;
typedef enum { BSD_GUEST_EMPTY=0, BSD_GUEST_DISK_READY=1,BSD_GUEST_RQ_ATTACHED=2,BSD_GUEST_BOOT_ARMED=3,BSD_GUEST_BOOT_SENT=4,BSD_GUEST_BOOT_FAILED=5,BSD_GUEST_STOPPED=6 } bsd_guest_state;
typedef struct { bsd_guest_state state; } bsd_guest_session;
int bsd_guest_prepare(bsd_guest_session *s,const bsd_rq0_runtime_config *c);
int bsd_guest_attach_rq0(bsd_guest_session *s);
int bsd_guest_arm_singleuser(bsd_guest_session *s);
int bsd_guest_shutdown(bsd_guest_session *s,int cpu_stopped);
#endif
