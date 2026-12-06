/* SPDX-License-Identifier: MIT
 * ESP32-P4 / NuttX external PSRAM binding for the isolated SIMH guest.
 * User heap is PSRAM only under the required NuttX heap configuration.
 * The mapped extent is queried from ESP PSRAM, never guessed from addresses.
 */
#include <nuttx/config.h>
#if !defined(CONFIG_ARCH_CHIP_ESP32P4) || !defined(CONFIG_BUILD_FLAT) || \
    !defined(CONFIG_ESPRESSIF_SPIRAM) || \
    !defined(CONFIG_ESPRESSIF_SPIRAM_USER_HEAP) || \
    !defined(CONFIG_MM_KERNEL_HEAP)
#  error "SIMH BSD needs ESP32-P4 flat NuttX with PSRAM-only user heap and separate kernel heap"
#endif

#include <errno.h>
#include <malloc.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
/* The upstream NuttX ESP32-P4 arch uses these exact three Espressif HAL
 * functions; their signatures were checked against the pinned
 * esp-hal-3rdparty cf95a27f2aa263d77c7a8d7f56007abfc899fc47 headers.
 * The public ESP-IDF headers transitively include sdkconfig.h, which is
 * intentionally NOT an NuttX app header. Avoid pulling ESP-IDF's configuration
 * into this isolated application. The symbols are provided by NuttX arch/HAL,
 * never replaced by local stubs in a physical build. */
extern bool esp_psram_is_initialized(void);
extern uintptr_t esp_psram_extram_vaddr_start(void);
extern uintptr_t esp_psram_extram_vaddr_end(void);
#include "bsd_board_psram.h"

static int mapped_psram(uintptr_t *lo, uintptr_t *hi)
{
  if (!esp_psram_is_initialized()) return 0;
  const uintptr_t start = esp_psram_extram_vaddr_start();
  const uintptr_t end = esp_psram_extram_vaddr_end();
  if (start == 0 || end <= start) return 0;
  *lo = start;
  *hi = end; /* exclusive upper bound */
  return 1;
}

static int board_external(void *ctx, const void *ptr, size_t bytes)
{
  (void)ctx;
  uintptr_t lo = 0;
  uintptr_t hi = 0;
  if (!ptr || bytes == 0 || !mapped_psram(&lo, &hi)) return 0;
  const uintptr_t addr = (uintptr_t)ptr;
  /* Check the entire span without end-address wraparound. */
  return addr >= lo && addr < hi && bytes <= hi - addr;
}

static void *board_alloc(void *ctx, size_t bytes, size_t align)
{
  (void)ctx;
  if (bytes == 0 || align < sizeof(void *) ||
      (align & (align - 1u)) != 0) return NULL;
  uintptr_t lo = 0;
  uintptr_t hi = 0;
  if (!mapped_psram(&lo, &hi) || bytes > hi - lo) return NULL;
  void *p = memalign(align, bytes); /* NuttX user heap, NOT kmm_malloc */
  if (!p) return NULL;
  if (!board_external(NULL, p, bytes)) {
    free(p);
    return NULL;
  }
  return p;
}

static void board_release(void *ctx, void *ptr)
{
  (void)ctx;
  free(ptr);
}

int simhp4_board_psram(struct simhp4_board_psram *out)
{
  if (!out) return -EINVAL;
  uintptr_t lo = 0;
  uintptr_t hi = 0;
  if (!mapped_psram(&lo, &hi)) return -ENODEV;
  /* Enough total mapped external RAM to host 16 MiB + COW + index.
   * Actual free contiguous space is checked by the individual allocations. */
  if (hi - lo < (size_t)(16u * 1024u * 1024u +
                          8u * 1024u * 1024u + 256u * 1024u))
    return -ENOMEM;
  out->context = NULL;
  out->alloc = board_alloc;
  out->release = board_release;
  out->external = board_external;
  return 0;
}
