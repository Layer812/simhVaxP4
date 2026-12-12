/* SPDX-License-Identifier: MIT */
#include "bsd_ramcow.h"
#include <errno.h>
#include <limits.h>
#include <string.h>

static uint32_t bucket(uint32_t lba, uint32_t n)
{
    return (lba * UINT32_C(2654435761)) & (n - 1u);
}

/* Returns index position or UINT32_MAX when the key is absent. */
static uint32_t lookup(const bsd_ramcow *cow, uint32_t lba)
{
    uint32_t ix = bucket(lba, cow->buckets);
    uint32_t limit = cow->buckets;
    while (limit--) {
        const uint32_t key = cow->index[ix].lba;
        if (key == lba) return ix;
        if (key == BSD_RAMCOW_EMPTY_LBA) return UINT32_MAX;
        ix = (ix + 1u) & (cow->buckets - 1u);
    }
    return UINT32_MAX;
}

int bsd_ramcow_init(bsd_ramcow *cow, uint32_t sectors,
                     bsd_ramcow_base_read_fn base_read, void *opaque,
                     bsd_ramcow_index *index, uint32_t buckets,
                     uint8_t *dirty_data, uint32_t max_dirty)
{
    if (!cow || !base_read || !index || !dirty_data || !sectors || !max_dirty ||
        !buckets || (buckets & (buckets - 1u)) ||
        (uint64_t)buckets < 2ull * max_dirty ||
        (uint64_t)max_dirty * BSD_RAMCOW_SECTOR_SIZE > SIZE_MAX)
        return -EINVAL;
    memset(cow, 0, sizeof(*cow));
    cow->sectors = sectors;
    cow->max_dirty = max_dirty;
    cow->buckets = buckets;
    cow->index = index;
    cow->dirty_data = dirty_data;
    cow->base_read = base_read;
    cow->opaque = opaque;
    for (uint32_t i = 0; i < buckets; i++) {
        index[i].lba = BSD_RAMCOW_EMPTY_LBA;
        index[i].slot = BSD_RAMCOW_EMPTY_LBA;
    }
    return 0;
}

static int valid_range(const bsd_ramcow *cow, uint32_t lba, uint32_t count)
{
    return cow && cow->base_read && cow->index && cow->dirty_data &&
           count && lba < cow->sectors && count <= cow->sectors - lba;
}

int bsd_ramcow_read(bsd_ramcow *cow, uint32_t lba, uint32_t count,
                     uint8_t *out)
{
    if (!valid_range(cow, lba, count) || !out ||
        (uint64_t)count * BSD_RAMCOW_SECTOR_SIZE > SIZE_MAX)
        return -EINVAL;
    /* Only clean spans need SD reads. The old implementation always read
     * all sectors from SD before overlaying dirty RAM sectors; under a
     * read-only SDHOST that wasted I/O and stalled guest reads needlessly.
     *
     * Keep each clean span contiguous to minimize SD read calls, and let
     * the NuttX base_read adapter own DMA bounce and SDHOST locking.
     * This core deliberately has no SDIO register or scheduler access.
     */
    uint32_t i = 0;
    while (i < count) {
        const uint32_t ix = lookup(cow, lba + i);
        if (ix != UINT32_MAX) {
            const uint32_t slot = cow->index[ix].slot;
            if (slot >= cow->dirty) return -EIO;
            memcpy(out + (size_t)i * BSD_RAMCOW_SECTOR_SIZE,
                   cow->dirty_data + (size_t)slot * BSD_RAMCOW_SECTOR_SIZE,
                   BSD_RAMCOW_SECTOR_SIZE);
            ++i;
            continue;
        }
        const uint32_t start = i++;
        while (i < count && lookup(cow, lba + i) == UINT32_MAX)
            ++i;
        const int rc = cow->base_read(cow->opaque, lba + start, i - start,
                                      out + (size_t)start * BSD_RAMCOW_SECTOR_SIZE);
        if (rc) return rc; /* Never hide a failed clean-sector read. */
    }
    return 0;
}

int bsd_ramcow_write(bsd_ramcow *cow, uint32_t lba, uint32_t count,
                      const uint8_t *input)
{
    if (!valid_range(cow, lba, count) || !input ||
        (uint64_t)count * BSD_RAMCOW_SECTOR_SIZE > SIZE_MAX)
        return -EINVAL;
    /* Preflight is all-or-none for quota exhaustion, not partial guest writes. */
    uint32_t new_sectors = 0;
    for (uint32_t i = 0; i < count; ++i)
        new_sectors += lookup(cow, lba + i) == UINT32_MAX;
    if (new_sectors > cow->max_dirty - cow->dirty) return -ENOSPC;
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t key = lba + i;
        uint32_t ix = lookup(cow, key);
        if (ix == UINT32_MAX) {
            ix = bucket(key, cow->buckets);
            while (cow->index[ix].lba != BSD_RAMCOW_EMPTY_LBA)
                ix = (ix + 1u) & (cow->buckets - 1u);
            cow->index[ix].lba = key;
            cow->index[ix].slot = cow->dirty++;
        }
        memcpy(cow->dirty_data + (size_t)cow->index[ix].slot * BSD_RAMCOW_SECTOR_SIZE,
               input + (size_t)i * BSD_RAMCOW_SECTOR_SIZE,
               BSD_RAMCOW_SECTOR_SIZE);
    }
    return 0;
}

uint32_t bsd_ramcow_dirty_count(const bsd_ramcow *cow)
{
    return cow ? cow->dirty : 0;
}
