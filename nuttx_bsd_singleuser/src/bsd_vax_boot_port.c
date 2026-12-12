/* SPDX-License-Identifier: MIT */
#define _POSIX_C_SOURCE 200809L
#include "bsd_vax_boot_port.h"
#include <errno.h>
#include <stdint.h>
#include <time.h>

/* Actual R80 symbols confirmed in sysdev_esp_r14h.c and
 * sim_console_esp_v14c.c; ESP-IDF/FreeRTOS implementation MUST be replaced
 * with native NuttX FIFO, preserving these three C ABIs. Never stub these in
 * production, and never run this function from Core1 or an ISR. */
extern volatile int32_t ka_bdr;
extern uint32_t simhp4_vax_keyboard_pending_count(void);
extern uint32_t simhp4_vax_keyboard_dequeue_count(void);
extern int simhp4_vax_keyboard_enqueue(uint8_t byte);

int bsd_vax_boot_snapshot(struct simhp4_su_sample *out)
{
    if (!out) return -EINVAL;
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0 || ts.tv_sec < 0 ||
        ts.tv_nsec < 0 || ts.tv_nsec >= 1000000000L)
        return -EIO;
    out->monotonic_ms = (uint64_t)ts.tv_sec * 1000ULL +
                        (uint64_t)ts.tv_nsec / 1000000ULL;
    /* Hardware BDR is a guest-visible status register, never write to it. */
    out->ka_bdr_low_nibble = (uint8_t)((uint32_t)ka_bdr & 0x0fu);
    out->fifo_pending = simhp4_vax_keyboard_pending_count();
    out->fifo_dequeued = simhp4_vax_keyboard_dequeue_count();
    return 0;
}

int bsd_vax_boot_enqueue(void *unused, uint8_t byte)
{
    (void)unused;
    return simhp4_vax_keyboard_enqueue(byte) ? 1 : 0;
}
