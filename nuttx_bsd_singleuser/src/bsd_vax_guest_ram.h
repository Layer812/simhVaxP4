/* SPDX-License-Identifier: MIT
 * External RAM-only allocator for VAX physical memory, independent of NuttX.
 */
#ifndef BSD_VAX_GUEST_RAM_H
#define BSD_VAX_GUEST_RAM_H
#include <stddef.h>

typedef void *(*bsd_guest_alloc_fn)(void *ctx, size_t bytes, size_t align);
typedef void (*bsd_guest_free_fn)(void *ctx, void *ptr);
typedef int (*bsd_guest_verify_fn)(void *ctx, const void *ptr, size_t bytes);

/* Caller must prove that the full extent is physically external PSRAM.
 * Neither a generic malloc nor an address-range guess is accepted here. */
int bsd_vax_guest_ram_bind(void *ctx, bsd_guest_alloc_fn alloc,
                           bsd_guest_free_fn release, bsd_guest_verify_fn external);
void *bsd_vax_guest_ram_calloc(size_t count, size_t element_size);
int bsd_vax_guest_ram_free(void *ptr);
int bsd_vax_guest_ram_unbind(void);
size_t bsd_vax_guest_ram_live_bytes(void);
#endif
