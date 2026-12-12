/* SPDX-License-Identifier: MIT
 * Fixed MicroVAX II KA630 console command for 4.3BSD Quasijarus.
 * Do not change R5=2 without changing the product boot contract.
 */
#ifndef BSD_SINGLEUSER_BOOT_H
#define BSD_SINGLEUSER_BOOT_H
#include <stddef.h>
#include <stdint.h>
const uint8_t *bsd_singleuser_boot_command(size_t *length);
#endif
