/* SPDX-License-Identifier: MIT
 * NuttX POSIX monotonic clock adapter for R80 VAX host-event observation.
 * It never modifies the guest clock, instruction count, or MSCP IRQ.
 */
#ifndef BSD_VAX_MONOTONIC_H
#define BSD_VAX_MONOTONIC_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
int64_t bsd_vax_monotonic_us(void);
#ifdef __cplusplus
}
#endif
#endif
