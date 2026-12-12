/* SPDX-License-Identifier: MIT */
#define _POSIX_C_SOURCE 200809L
#include "bsd_rq0_runtime.h"
#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <sys/stat.h>

extern UNIT rq_unit[];
/* The real declarations are exported by the pinned R80 RQ translation unit.
 * Do not compile both the original and the staged RQ source. */
extern t_stat rq_attach(UNIT *unit, const char *path);
extern t_stat rq_detach(UNIT *unit);

static int disk_present(void)
{
    struct stat st;
    if (stat(BSD_RQ0_IMAGE_PATH, &st) != 0) return -ENOENT;
    if (!S_ISREG(st.st_mode) || st.st_size != (off_t)BSD_RQ0_IMAGE_BYTES)
        return -EINVAL;
    return 0;
}

static int valid_shape(uint32_t dirty, uint32_t buckets)
{
    if (!dirty || !buckets || (buckets & (buckets - 1u)) ||
        (uint64_t)buckets < 2ull * dirty ||
        (uint64_t)dirty * BSD_RAMCOW_SECTOR_SIZE > SIZE_MAX ||
        (uint64_t)buckets * sizeof(bsd_ramcow_index) > SIZE_MAX)
        return 0;
    return 1;
}

int bsd_rq0_runtime_prepare(bsd_rq0_runtime *rt,
                            const bsd_rq0_runtime_config *config)
{
    if (!rt || !config || !config->external_alloc || !config->external_free)
        return -EINVAL;
    if (rt->ready || rt->index || rt->dirty || rt->attached)
        return -EBUSY;
    const uint32_t dirty = config->max_dirty ? config->max_dirty : BSD_RQ0_DEFAULT_DIRTY;
    const uint32_t buckets = config->buckets ? config->buckets : BSD_RQ0_DEFAULT_BUCKETS;
    if (!valid_shape(dirty, buckets)) return -EINVAL;
    const int present = disk_present();
    if (present) return present; /* no costly PSRAM allocation for missing disk */

    bsd_ramcow_index *index = config->external_alloc(config->context,
                                                      (size_t)buckets * sizeof(*index), 64u);
    if (!index) return -ENOMEM;
    uint8_t *data = config->external_alloc(config->context,
                                           (size_t)dirty * BSD_RAMCOW_SECTOR_SIZE, 64u);
    if (!data) {
        config->external_free(config->context, index);
        return -ENOMEM;
    }
    if (((uintptr_t)index & 63u) || ((uintptr_t)data & 63u) || data == (uint8_t *)index) {
        config->external_free(config->context, data);
        config->external_free(config->context, index);
        return -EINVAL;
    }
    const int rc = bsd_rq0_configure(index, buckets, data, dirty);
    if (rc) {
        config->external_free(config->context, data);
        config->external_free(config->context, index);
        return rc;
    }
    rt->index = index;
    rt->dirty = data;
    rt->context = config->context;
    rt->external_free = config->external_free;
    rt->max_dirty = dirty;
    rt->buckets = buckets;
    rt->ready = 1;
    return 0;
}

int bsd_rq0_runtime_attach(bsd_rq0_runtime *rt)
{
    if (!rt || !rt->ready) return -EINVAL;
    if (rt->attached || bsd_rq0_isavailable(&rq_unit[0])) return -EBUSY;
    /* This calls the patched RQ attach, preserving original MSCP unit setup.
     * It subsequently delegates ONLY RQ0 host media to RAM-COW. */
    if (rq_attach(&rq_unit[0], BSD_RQ0_IMAGE_PATH) != SCPE_OK)
        return -EIO;
    if (!bsd_rq0_isavailable(&rq_unit[0])) {
        /* Should not happen; fail without assuming the UNIT is safe to free. */
        rt->attached = 1;
        return -EIO;
    }
    rt->attached = 1;
    return 0;
}

int bsd_rq0_runtime_shutdown(bsd_rq0_runtime *rt)
{
    if (!rt || !rt->ready) return -EINVAL;
    if (rt->attached || bsd_rq0_isavailable(&rq_unit[0])) {
        if (rq_detach(&rq_unit[0]) != SCPE_OK)
            return -EIO; /* keep buffers pinned, attachment may still exist */
        rt->attached = 0;
    }
    /* Prevent the adapter's persistent static references from becoming
     * dangling pointers after external PSRAM is released. */
    const int rc = bsd_rq0_unconfigure();
    if (rc) return rc;
    rt->external_free(rt->context, rt->dirty);
    rt->external_free(rt->context, rt->index);
    memset(rt, 0, sizeof(*rt));
    return 0;
}
