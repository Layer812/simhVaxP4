#ifndef STUB_BSD_GUEST_BOOT_WORKER_H
#define STUB_BSD_GUEST_BOOT_WORKER_H
#include "bsd_guest_session.h"
typedef struct {int started;} bsd_guest_boot_worker;
int bsd_guest_boot_worker_start(bsd_guest_boot_worker *w,bsd_guest_session *s);
int bsd_guest_boot_worker_status(const bsd_guest_boot_worker *w);
int bsd_guest_boot_worker_stop_join(bsd_guest_boot_worker *w);
#endif
