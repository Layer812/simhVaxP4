/* SPDX-License-Identifier: MIT */
#define _POSIX_C_SOURCE 200809L
#include "../src/bsd_vax_guest_ram.h"
#include <assert.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int count, frees, allow_external = 1;
static void *alloc_ext(void *ctx, size_t bytes, size_t align)
{
  (void)ctx;
  void *p = NULL;
  if (posix_memalign(&p, align, bytes)) return NULL;
  memset(p, 0xa5, bytes);
  count++;
  return p;
}
static void free_ext(void *ctx, void *p)
{ (void)ctx; frees++; free(p); }
static int verify_ext(void *ctx, const void *p, size_t bytes)
{ (void)ctx; return p && bytes && allow_external; }

int main(void)
{
  assert(bsd_vax_guest_ram_calloc(1, 4) == NULL); /* no silent internal fallback */
  assert(bsd_vax_guest_ram_bind(NULL, alloc_ext, free_ext, NULL)==-EINVAL);
  assert(bsd_vax_guest_ram_bind(NULL, alloc_ext, free_ext, verify_ext)==0);
  assert(bsd_vax_guest_ram_bind(NULL, alloc_ext, free_ext, verify_ext)==-EBUSY);
  assert(bsd_vax_guest_ram_calloc(SIZE_MAX, 2)==NULL);
  allow_external=0;
  assert(bsd_vax_guest_ram_calloc(1, 1024)==NULL);
  assert(count==1 && frees==1 && bsd_vax_guest_ram_live_bytes()==0);
  allow_external=1;
  uint32_t *first = bsd_vax_guest_ram_calloc(4096, sizeof(uint32_t));
  assert(first && first[0]==0 && first[4095]==0);
  first[7] = 0x12345678;
  uint32_t *second = bsd_vax_guest_ram_calloc(8192, sizeof(uint32_t));
  assert(second && second[7]==0);
  assert(bsd_vax_guest_ram_live_bytes() == (4096u+8192u)*4u);
  assert(bsd_vax_guest_ram_calloc(1,128)==NULL); /* fail closed if all slots occupied */
  assert(bsd_vax_guest_ram_unbind()==-EBUSY);
  assert(bsd_vax_guest_ram_free((void *)(uintptr_t)0x12340000)==-EINVAL);
  assert(bsd_vax_guest_ram_free(second)==0);
  assert(first[7]==0x12345678);
  assert(bsd_vax_guest_ram_free(first)==0);
  assert(bsd_vax_guest_ram_live_bytes()==0);
  assert(bsd_vax_guest_ram_unbind()==0);
  assert(bsd_vax_guest_ram_unbind()==-EINVAL);
  assert(frees==3);
  puts("PASS external RAM-only guest memory allocator, reject internal fallback, overflow, resize lifetime and unbind");
  return 0;
}
