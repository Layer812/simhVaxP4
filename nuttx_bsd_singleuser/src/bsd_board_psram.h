/* SPDX-License-Identifier: MIT
 * Board-facing contract: all guest and COW bytes must be external PSRAM.
 * A board implementation shall be linked only into the independent NuttX app.
 */
#ifndef BSD_BOARD_PSRAM_H
#define BSD_BOARD_PSRAM_H
#include "bsd_vax_guest_ram.h"

struct simhp4_board_psram {
  void *context;
  bsd_guest_alloc_fn alloc;
  bsd_guest_free_fn release;
  bsd_guest_verify_fn external; /* must check the entire allocation span */
};

/* Strong symbol provided by board code. Default weak definition refuses boot.
 * NO implicit NuttX-internal malloc fallback and NO DMA/SDHOST access. */
int simhp4_board_psram(struct simhp4_board_psram *out);
#endif
