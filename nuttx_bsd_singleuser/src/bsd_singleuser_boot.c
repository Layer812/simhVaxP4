/* SPDX-License-Identifier: MIT */
#include "bsd_singleuser_boot.h"

/* KA630 ROM: R5=2 requests RB_SINGLE from the 4.3BSD boot chain.
 * TTY/host-console injection is the caller's responsibility, only after
 * the observed ROM diagnostic sequence 5,4,3,8 and FIFO readiness.
 */
static const uint8_t k_boot[] = {
    0x42,0x4f,0x4f,0x54,0x2f,0x52,0x35,0x3a,
    0x32,0x20,0x44,0x55,0x41,0x30,0x0d
};
_Static_assert(sizeof(k_boot) == 15u, "single-user KA630 boot command changed");

const uint8_t *bsd_singleuser_boot_command(size_t *length)
{
    if (length != NULL) *length = sizeof(k_boot);
    return k_boot;
}
