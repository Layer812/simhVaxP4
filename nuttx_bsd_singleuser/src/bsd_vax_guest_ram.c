/* SPDX-License-Identifier: MIT */
#include "bsd_vax_guest_ram.h"
#include <errno.h>
#include <stdint.h>
#include <string.h>

/* One active 16MiB machine, with one temporary replacement on CPU SET MEM.
 * Calls are from the single Core0 SIMH executor, not IRQ or the boot worker. */
typedef struct { void *ptr; size_t bytes; } ram_slot;
static struct {
  void *ctx;
  bsd_guest_alloc_fn alloc;
  bsd_guest_free_fn release;
  bsd_guest_verify_fn external;
  ram_slot slot[2];
} s_ram;

int bsd_vax_guest_ram_bind(void *ctx, bsd_guest_alloc_fn alloc,
                           bsd_guest_free_fn release, bsd_guest_verify_fn external)
{
  if (!alloc || !release || !external) return -EINVAL;
  if (s_ram.alloc || s_ram.slot[0].ptr || s_ram.slot[1].ptr) return -EBUSY;
  s_ram.ctx = ctx;
  s_ram.alloc = alloc;
  s_ram.release = release;
  s_ram.external = external;
  return 0;
}

void *bsd_vax_guest_ram_calloc(size_t count, size_t element_size)
{
  if (!s_ram.alloc || !count || !element_size || count > SIZE_MAX / element_size)
    return NULL;
  const size_t bytes = count * element_size;
  int slot = -1;
  for (int i = 0; i < 2; i++) if (!s_ram.slot[i].ptr) { slot = i; break; }
  if (slot < 0) return NULL;
  void *p = s_ram.alloc(s_ram.ctx, bytes, 64u);
  if (!p) return NULL;
  /* Verify alignment AND both the start and end of the full allocation;
   * the verification callback is responsible for the complete extent. */
  if (((uintptr_t)p & 63u) != 0 || !s_ram.external(s_ram.ctx, p, bytes)) {
    s_ram.release(s_ram.ctx, p);
    return NULL;
  }
  memset(p, 0, bytes);
  s_ram.slot[slot].ptr = p;
  s_ram.slot[slot].bytes = bytes;
  return p;
}

int bsd_vax_guest_ram_free(void *ptr)
{
  if (!ptr) return 0;
  for (int i = 0; i < 2; i++) {
    if (s_ram.slot[i].ptr == ptr) {
      s_ram.release(s_ram.ctx, ptr);
      s_ram.slot[i].ptr = NULL;
      s_ram.slot[i].bytes = 0;
      return 0;
    }
  }
  return -EINVAL;
}

size_t bsd_vax_guest_ram_live_bytes(void)
{
  return s_ram.slot[0].bytes + s_ram.slot[1].bytes;
}

int bsd_vax_guest_ram_unbind(void)
{
  if (!s_ram.alloc) return -EINVAL;
  if (bsd_vax_guest_ram_live_bytes()) return -EBUSY;
  memset(&s_ram, 0, sizeof(s_ram));
  return 0;
}
