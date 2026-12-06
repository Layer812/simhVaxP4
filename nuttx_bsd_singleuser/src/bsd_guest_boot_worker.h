/* SPDX-License-Identifier: MIT
 * POSIX/NuttX Core0 supervisor for the KA630 single-user command.
 */
#ifndef BSD_GUEST_BOOT_WORKER_H
#define BSD_GUEST_BOOT_WORKER_H
#include "bsd_guest_session.h"
#include <pthread.h>
#include <stdatomic.h>

typedef struct {
    pthread_t thread;
    bsd_guest_session *session;
    atomic_int cancel;
    atomic_int result; /* 0 pending; 1 BOOT sent; negative errno on failure */
    atomic_int finished;
    int started;
} bsd_guest_boot_worker;

/* Start only AFTER bsd_guest_arm_singleuser and BEFORE guest ROM CPU runs.
 * Caller must provide a zero-initialized structure. Does not start SIMH.
 */
int bsd_guest_boot_worker_start(bsd_guest_boot_worker *worker,
                                bsd_guest_session *session);
/* Cancel (if still running) and join before any guest shutdown or restart.
 * This is not safe from IRQ/Core1; call on the NuttX owner task only.
 */
int bsd_guest_boot_worker_stop_join(bsd_guest_boot_worker *worker);
/* Race-free status sampling. 0 waiting, 1 success, negative on failure. */
int bsd_guest_boot_worker_status(const bsd_guest_boot_worker *worker);
#endif
