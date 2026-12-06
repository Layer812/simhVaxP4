/* SPDX-License-Identifier: MIT
 * simhVaxP4: ROM-console single-user boot policy for NuttX.
 * No ESP-IDF/FreeRTOS dependencies. Guest sees BOOT/R5:2 DUA0 only.
 */
#ifndef SIMHP4_NUTTX_SINGLEUSER_H
#define SIMHP4_NUTTX_SINGLEUSER_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

enum simhp4_su_phase {
  SIMHP4_SU_ROM_DIAGNOSTIC = 0,
  SIMHP4_SU_SETTLE,
  SIMHP4_SU_FIFO_READY,
  SIMHP4_SU_WAIT_DEQUEUE,
  SIMHP4_SU_DONE,
  SIMHP4_SU_FAILED
};

struct simhp4_su_boot {
  enum simhp4_su_phase phase;
  uint8_t bdr_stage;
  uint8_t byte_index;
  uint32_t dequeue_before;
  uint64_t entered_ms;
  int error;
};

struct simhp4_su_sample {
  uint8_t ka_bdr_low_nibble;
  uint32_t fifo_pending;
  uint32_t fifo_dequeued;
  uint64_t monotonic_ms;
};

/* Called from the NuttX host worker ONLY (never a guest CPU/IRQ callback).
 * Must return 1 if queued, 0 if queue full, negative on fatal failure.
 */
typedef int (*simhp4_su_enqueue_fn)(void *opaque, uint8_t byte);

/* Returns 0 while working, 1 at completed injection, or negative errno.
 * Caller must never auto-fallback to a multi-user boot on error.
 */
void simhp4_su_reset(struct simhp4_su_boot *boot);
int simhp4_su_tick(struct simhp4_su_boot *boot,
                   const struct simhp4_su_sample *sample,
                   simhp4_su_enqueue_fn enqueue,
                   void *opaque);
const char *simhp4_su_boot_command(void);
const char *simhp4_su_phase_name(enum simhp4_su_phase phase);
#ifdef __cplusplus
}
#endif
#endif
