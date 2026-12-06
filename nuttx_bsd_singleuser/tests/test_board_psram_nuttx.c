/* SPDX-License-Identifier: MIT
 * Simulates the ESP-PSRAM map; this is not a physical Tab5 test.
 */
#include <assert.h>
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include "bsd_board_psram.h"

static bool initialized;
static uintptr_t region_begin;
static uintptr_t region_end;
bool esp_psram_is_initialized(void) { return initialized; }
uintptr_t esp_psram_extram_vaddr_start(void) { return region_begin; }
uintptr_t esp_psram_extram_vaddr_end(void) { return region_end; }

int main(void)
{
  struct simhp4_board_psram api = {0};
  assert(simhp4_board_psram(NULL) == -EINVAL);
  assert(simhp4_board_psram(&api) == -ENODEV);
  initialized = true;
  region_begin = 100;
  region_end = 99;
  assert(simhp4_board_psram(&api) == -ENODEV);
  region_begin = 1;
  region_end = 1024;
  assert(simhp4_board_psram(&api) == -ENOMEM);
  region_end = UINTPTR_MAX; /* host fake virtual map */
  assert(simhp4_board_psram(&api) == 0);
  assert(api.alloc && api.release && api.external);
  assert(api.alloc(api.context, 10, 3) == NULL);
  assert(api.alloc(api.context, 0, 64) == NULL);
  void *p = api.alloc(api.context, 4096, 64);
  assert(p);
  assert(((uintptr_t)p & 63u) == 0);
  assert(api.external(api.context, p, 4096) == 1);
  assert(api.external(api.context, p, 0) == 0);
  assert(api.external(api.context, NULL, 1) == 0);
  assert(api.external(api.context, p, SIZE_MAX) == 0);
  region_begin = (uintptr_t)p + 1u;
  assert(api.external(api.context, p, 1) == 0);
  region_end = region_begin + 4095u;
  assert(api.alloc(api.context, 4096, 64) == NULL);
  region_begin = 1;
  region_end = (uintptr_t)p + 4095u;
  assert(api.external(api.context, p, 4096) == 0);
  api.release(api.context, p);
  initialized = false;
  assert(api.external(api.context, p, 1) == 0);
  puts("PASS R6 board PSRAM mocked mapping, allocation, range rejection");
  return 0;
}
