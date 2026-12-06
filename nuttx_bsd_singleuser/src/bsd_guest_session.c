/* SPDX-License-Identifier: MIT */
#include "bsd_guest_session.h"
#include <errno.h>
#include <string.h>

int bsd_guest_prepare(bsd_guest_session *s,
                      const bsd_rq0_runtime_config *cfg)
{
    if (!s || !cfg) return -EINVAL;
    if (s->state != BSD_GUEST_EMPTY || s->disk.ready || s->disk.attached)
        return -EBUSY;
    const int rc = bsd_rq0_runtime_prepare(&s->disk, cfg);
    if (rc) return rc;
    simhp4_su_reset(&s->injector);
    s->boot_error = 0;
    s->state = BSD_GUEST_DISK_READY;
    return 0;
}

int bsd_guest_attach_rq0(bsd_guest_session *s)
{
    if (!s || s->state != BSD_GUEST_DISK_READY) return -EINVAL;
    const int rc = bsd_rq0_runtime_attach(&s->disk);
    if (rc) return rc; /* unchanged state permits cleanup, not an auto-retry */
    s->state = BSD_GUEST_RQ_ATTACHED;
    return 0;
}

int bsd_guest_arm_singleuser(bsd_guest_session *s)
{
    if (!s || s->state != BSD_GUEST_RQ_ATTACHED) return -EINVAL;
    simhp4_su_reset(&s->injector);
    s->state = BSD_GUEST_BOOT_ARMED;
    return 0;
}

int bsd_guest_boot_tick(bsd_guest_session *s,
                        const struct simhp4_su_sample *sample,
                        simhp4_su_enqueue_fn enqueue, void *opaque)
{
    if (!s || !sample || !enqueue) return -EINVAL;
    if (s->state == BSD_GUEST_BOOT_SENT) return 1;
    if (s->state == BSD_GUEST_BOOT_FAILED) return s->boot_error;
    if (s->state != BSD_GUEST_BOOT_ARMED) return -EINVAL;
    const int rc = simhp4_su_tick(&s->injector, sample, enqueue, opaque);
    if (rc < 0) {
        s->boot_error = rc;
        s->state = BSD_GUEST_BOOT_FAILED;
    } else if (rc == 1) {
        s->state = BSD_GUEST_BOOT_SENT;
    }
    return rc;
}

int bsd_guest_shutdown(bsd_guest_session *s, int cpu_stopped)
{
    if (!s || (s->state != BSD_GUEST_DISK_READY &&
               s->state != BSD_GUEST_RQ_ATTACHED &&
               s->state != BSD_GUEST_BOOT_ARMED &&
               s->state != BSD_GUEST_BOOT_SENT &&
               s->state != BSD_GUEST_BOOT_FAILED))
        return -EINVAL;
    if (!cpu_stopped) return -EBUSY;
    /* This MUST happen before releasing any COW memory. If the RQ detach
     * fails, the NuttX PSRAM remains owned by the session.
     */
    const int rc = bsd_rq0_runtime_shutdown(&s->disk);
    if (rc) return rc;
    simhp4_su_reset(&s->injector);
    s->boot_error = 0;
    s->state = BSD_GUEST_STOPPED;
    return 0;
}
