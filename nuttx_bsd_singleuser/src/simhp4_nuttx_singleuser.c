/* SPDX-License-Identifier: MIT */
#include "simhp4_nuttx_singleuser.h"
#include <errno.h>
#include <stddef.h>
#include <string.h>

/* Historical MicroVAX II KA630 BOOT/R5:2 DUA0 bytes; the R5 value 2 is
 * RB_SINGLE, independent of NuttX's own login/console policy.
 * Do not let a config file, UI, or an automatic retry override this string.
 */
static const uint8_t k_boot[] = {
  0x42,0x4f,0x4f,0x54,0x2f,0x52,0x35,0x3a,
  0x32,0x20,0x44,0x55,0x41,0x30,0x0d
};
_Static_assert(sizeof(k_boot) == 15, "single-user KA630 command changed");

const char *simhp4_su_boot_command(void) { return "BOOT/R5:2 DUA0\r"; }
const char *simhp4_su_phase_name(enum simhp4_su_phase p)
{
  switch (p) {
  case SIMHP4_SU_ROM_DIAGNOSTIC: return "ROM_DIAG";
  case SIMHP4_SU_SETTLE: return "ROM_SETTLE";
  case SIMHP4_SU_FIFO_READY: return "FIFO_READY";
  case SIMHP4_SU_WAIT_DEQUEUE: return "FIFO_ACK";
  case SIMHP4_SU_DONE: return "SINGLE_USER_COMMAND_SENT";
  default: return "FAILED_NO_FALLBACK";
  }
}
void simhp4_su_reset(struct simhp4_su_boot *b)
{
  if (b) memset(b, 0, sizeof(*b));
}
static int fail(struct simhp4_su_boot *b, int code)
{
  b->error = -code;
  b->phase = SIMHP4_SU_FAILED;
  return -code;
}
static int timeout(struct simhp4_su_boot *b, uint64_t now)
{
  /* Assume the monotonic source must not jump backwards. */
  if (now < b->entered_ms) return fail(b, EINVAL);
  if (now - b->entered_ms >= 10000ULL) return fail(b, ETIMEDOUT);
  return 0;
}
int simhp4_su_tick(struct simhp4_su_boot *b,
                   const struct simhp4_su_sample *s,
                   simhp4_su_enqueue_fn push, void *ctx)
{
  if (!b || !s || !push) return -EINVAL;
  if (b->phase == SIMHP4_SU_FAILED) return b->error;
  if (b->phase == SIMHP4_SU_DONE) return 1;
  if (b->phase == SIMHP4_SU_ROM_DIAGNOSTIC) {
    unsigned code = s->ka_bdr_low_nibble & 0x0f;
    /* Original verified diagnostic progression 5 -> 4 -> 3 -> 8.
     * Unrelated transitions do not advance or fire a boot command.
     */
    if      (b->bdr_stage == 0 && code == 5) b->bdr_stage = 1;
    else if (b->bdr_stage == 1 && code == 4) b->bdr_stage = 2;
    else if (b->bdr_stage == 2 && code == 3) b->bdr_stage = 3;
    else if (b->bdr_stage == 3 && code == 8) {
      b->phase = SIMHP4_SU_SETTLE;
      b->entered_ms = s->monotonic_ms;
    }
    return 0;
  }
  if (b->phase == SIMHP4_SU_SETTLE) {
    if (s->monotonic_ms < b->entered_ms) return fail(b, EINVAL);
    if (s->monotonic_ms - b->entered_ms < 250ULL) return 0;
    b->phase = SIMHP4_SU_FIFO_READY;
    b->entered_ms = s->monotonic_ms;
  }
  if (b->phase == SIMHP4_SU_FIFO_READY) {
    if (s->fifo_pending != 0) return timeout(b, s->monotonic_ms);
    if (b->byte_index >= sizeof(k_boot)) return fail(b, EINVAL);
    b->dequeue_before = s->fifo_dequeued;
    int ok = push(ctx, k_boot[b->byte_index]);
    if (ok < 0) return fail(b, EIO);
    if (ok == 0) return timeout(b, s->monotonic_ms);
    b->phase = SIMHP4_SU_WAIT_DEQUEUE;
    b->entered_ms = s->monotonic_ms;
    return 0;
  }
  if (b->phase == SIMHP4_SU_WAIT_DEQUEUE) {
    if (s->fifo_dequeued == b->dequeue_before)
      return timeout(b, s->monotonic_ms);
    b->byte_index++;
    if (b->byte_index == sizeof(k_boot)) {
      b->phase = SIMHP4_SU_DONE;
      return 1;
    }
    b->phase = SIMHP4_SU_FIFO_READY;
    b->entered_ms = s->monotonic_ms;
  }
  return 0;
}
