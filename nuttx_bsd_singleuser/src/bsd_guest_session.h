/* SPDX-License-Identifier: MIT
 * NuttX/Core0 lifecycle for 4.3BSD Quasijarus single-user MicroVAX II.
 * No SDHOST / GPU / CPU register access. One SIMH instance, one RQ0.
 */
#ifndef BSD_GUEST_SESSION_H
#define BSD_GUEST_SESSION_H
#include "bsd_rq0_runtime.h"
#include "simhp4_nuttx_singleuser.h"

typedef enum {
    BSD_GUEST_EMPTY = 0,
    BSD_GUEST_DISK_READY,
    BSD_GUEST_RQ_ATTACHED,
    BSD_GUEST_BOOT_ARMED,
    BSD_GUEST_BOOT_SENT,
    BSD_GUEST_BOOT_FAILED,
    BSD_GUEST_STOPPED
} bsd_guest_state;

typedef struct {
    bsd_rq0_runtime disk;
    struct simhp4_su_boot injector;
    bsd_guest_state state;
    int boot_error;
} bsd_guest_session;

/* Require zero-initialized session and the native NuttX read-only SD mount.
 * Does not initialize SIMH or alter the SD filesystem.
 */
int bsd_guest_prepare(bsd_guest_session *session,
                      const bsd_rq0_runtime_config *config);
/* Must be called after SIMH / RQ devices / sim_finit are initialized,
 * but before entering the VAX CPU's long-running execution loop.
 */
int bsd_guest_attach_rq0(bsd_guest_session *session);
/* Arm after guest keyboard FIFO is initialized. Start ROM execution only
 * after this succeeds. The ROM's observed BDR 5 -> 4 -> 3 -> 8 is required.
 */
int bsd_guest_arm_singleuser(bsd_guest_session *session);
/* Called from a NuttX supervisor task (not SD IRQ, not Core1), preferably
 * every ~10ms while the VAX CPU executes in its own NuttX task.
 * Returns 1 once all 15 bytes were consumed, 0 while pending, -errno on
 * fatal failure. Never silently retries or boots multi-user.
 */
int bsd_guest_boot_tick(bsd_guest_session *session,
                        const struct simhp4_su_sample *sample,
                        simhp4_su_enqueue_fn enqueue, void *opaque);
/* Caller MUST first stop and join the VAX engine and boot supervisor.
 * cpu_stopped must truthfully confirm there are no in-flight RQ callbacks.
 * A false value and all detach failures preserve backing PSRAM.
 */
int bsd_guest_shutdown(bsd_guest_session *session, int cpu_stopped);
#endif
