/* SPDX-License-Identifier: MIT */
#define _POSIX_C_SOURCE 200809L
#include "bsd_guest_boot_worker.h"
#include "bsd_vax_boot_port.h"
#include <errno.h>
#include <stddef.h>
#include <time.h>

static void *boot_worker(void *ctx)
{
    bsd_guest_boot_worker *w = (bsd_guest_boot_worker *)ctx;
    struct timespec nap = { .tv_sec = 0, .tv_nsec = 10000000L };
    int final = -ECANCELED;
    while (!atomic_load_explicit(&w->cancel, memory_order_acquire)) {
        struct simhp4_su_sample sample;
        int rc = bsd_vax_boot_snapshot(&sample);
        if (rc == 0)
            rc = bsd_guest_boot_tick(w->session, &sample,
                                     bsd_vax_boot_enqueue, NULL);
        if (rc != 0) {
            final = rc;
            break;
        }
        /* OS worker sleeps, VAX core continues in its own NuttX task. */
        while (nanosleep(&nap, &nap) != 0 && errno == EINTR) { }
        nap.tv_sec = 0;
        nap.tv_nsec = 10000000L;
    }
    atomic_store_explicit(&w->result, final, memory_order_release);
    atomic_store_explicit(&w->finished, 1, memory_order_release);
    return NULL;
}

int bsd_guest_boot_worker_start(bsd_guest_boot_worker *w,
                                bsd_guest_session *s)
{
    if (!w || !s || w->started || s->state != BSD_GUEST_BOOT_ARMED)
        return -EINVAL;
    w->session = s;
    atomic_store(&w->cancel, 0);
    atomic_store(&w->result, 0);
    atomic_store(&w->finished, 0);
    int rc = pthread_create(&w->thread, NULL, boot_worker, w);
    if (rc) {
        w->session = NULL;
        return -rc;
    }
    w->started = 1;
    return 0;
}

int bsd_guest_boot_worker_status(const bsd_guest_boot_worker *w)
{
    if (!w || !w->started) return -EINVAL;
    return atomic_load_explicit(&w->finished, memory_order_acquire) ?
        atomic_load_explicit(&w->result, memory_order_acquire) : 0;
}

int bsd_guest_boot_worker_stop_join(bsd_guest_boot_worker *w)
{
    if (!w || !w->started) return -EINVAL;
    atomic_store_explicit(&w->cancel, 1, memory_order_release);
    const int rc = pthread_join(w->thread, NULL);
    if (rc) return -rc; /* keep started and session referenced on failure */
    w->started = 0;
    w->session = NULL;
    return 0;
}
