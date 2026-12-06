/* SPDX-License-Identifier: MIT
 * Exact R80 KA630 BDR and keyboard FIFO contract, NuttX/POSIX clock.
 * Link this ONLY after real SIMH KA630 + NuttX console implementations exist.
 */
#ifndef BSD_VAX_BOOT_PORT_H
#define BSD_VAX_BOOT_PORT_H
#include "simhp4_nuttx_singleuser.h"
int bsd_vax_boot_snapshot(struct simhp4_su_sample *out);
int bsd_vax_boot_enqueue(void *unused, uint8_t byte);
#endif
