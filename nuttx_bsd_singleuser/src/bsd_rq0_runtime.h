/* SPDX-License-Identifier: MIT
 * One Core0/NuttX-owned RQ0 session with explicit external-PSRAM allocation.
 * Never grants host SD write access. Does not initialize SDHOST/ROM/VAX CPU.
 */
#ifndef BSD_RQ0_RUNTIME_H
#define BSD_RQ0_RUNTIME_H
#include <stddef.h>
#include <stdint.h>
#include "bsd_rq0_nuttx.h"

#define BSD_RQ0_DEFAULT_DIRTY 16384u /* 8 MiB volatile guest writes */
#define BSD_RQ0_DEFAULT_BUCKETS 32768u /* 256 KiB index */

struct bsd_rq0_runtime;
typedef void *(*bsd_external_alloc_t)(void *ctx, size_t bytes, size_t alignment);
typedef void (*bsd_external_free_t)(void *ctx, void *ptr);

typedef struct {
    void *context;
    bsd_external_alloc_t external_alloc; /* MUST supply external PSRAM; no malloc fallback */
    bsd_external_free_t external_free;
    uint32_t max_dirty; /* zero -> BSD_RQ0_DEFAULT_DIRTY */
    uint32_t buckets;   /* zero -> BSD_RQ0_DEFAULT_BUCKETS */
} bsd_rq0_runtime_config;

typedef struct bsd_rq0_runtime {
    bsd_ramcow_index *index;
    uint8_t *dirty;
    void *context;
    bsd_external_free_t external_free;
    uint32_t max_dirty;
    uint32_t buckets;
    int ready;
    int attached;
} bsd_rq0_runtime;

/* Call after the known-good NuttX SDMMC FIX10 mounted /mnt read-only,
 * and before RQ0 attach. Both callbacks must use verified external PSRAM.
 * A zero-initialized session is required. No host file is opened for write.
 * Return 0 or negative errno; all failures free partial allocations.
 */
int bsd_rq0_runtime_prepare(bsd_rq0_runtime *rt,
                            const bsd_rq0_runtime_config *config);

/* Call AFTER native SIMH RQ context/UNIT initialization and sim_finit().
 * Uses the RQ source patcher-generated rq_attach; not a direct UNIT hack.
 */
int bsd_rq0_runtime_attach(bsd_rq0_runtime *rt);

/* Stop on Core0 only. If guest disk cannot detach, buffers remain allocated
 * to avoid use-after-free. Releasing the session discards volatile writes.
 */
int bsd_rq0_runtime_shutdown(bsd_rq0_runtime *rt);
#endif
