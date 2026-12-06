/* SPDX-License-Identifier: MIT
 * No Ethernet/C6 for the first single-user KA630 boot.
 * The R80 sim_ether wrapper was intentionally kept in the 47-source closure.
 * Return no packet and no successful TX: never claim network connectivity.
 * Both declarations are taken verbatim from the R80 r71_guestnet.h ABI.
 */
#ifndef CONFIG_SIMHP4_NUTTX_VAX
#error "NuttX-only no-network guest adapter; R80 production remains intact"
#endif
#include "r71_guestnet.h"
bool r71_guestnet_write(const uint8_t *ethernet, size_t length)
{
  (void)ethernet; (void)length;
  return false;
}
size_t r71_guestnet_read(uint8_t *dst, size_t capacity)
{
  (void)dst; (void)capacity;
  return 0;
}
