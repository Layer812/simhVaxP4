/* SPDX-License-Identifier: MIT
 * 4.3BSD Quasijarus 512-byte sector copy-on-write overlay.
 * Portable pure-C core; no SD write, no NuttX/ESP-IDF dependency.
 */
#ifndef BSD_RAMCOW_H
#define BSD_RAMCOW_H
#include <stddef.h>
#include <stdint.h>

#define BSD_RAMCOW_SECTOR_SIZE 512u
#define BSD_RAMCOW_EMPTY_LBA UINT32_MAX

typedef int (*bsd_ramcow_base_read_fn)(void *opaque, uint32_t lba,
                                       uint32_t count, uint8_t *out);

typedef struct {
    uint32_t lba;
    uint32_t slot;
} bsd_ramcow_index;

typedef struct {
    uint32_t sectors;
    uint32_t max_dirty;
    uint32_t dirty;
    uint32_t buckets;
    bsd_ramcow_index *index; /* caller-provided, power-of-two bucket count */
    uint8_t *dirty_data;     /* caller-provided max_dirty * 512 bytes */
    bsd_ramcow_base_read_fn base_read;
    void *opaque;
} bsd_ramcow;

/* Returns 0 or negative error code. Invariant: buckets >= 2*max_dirty.
 * Caller owns all memory and protects calls with a lock if multithreaded.
 * Store the pristine disk as read-only in the NuttX FAT mount.
 */
int bsd_ramcow_init(bsd_ramcow *cow, uint32_t sectors,
                     bsd_ramcow_base_read_fn base_read, void *opaque,
                     bsd_ramcow_index *index, uint32_t buckets,
                     uint8_t *dirty_data, uint32_t max_dirty);
int bsd_ramcow_read(bsd_ramcow *cow, uint32_t lba, uint32_t count,
                     uint8_t *out);
int bsd_ramcow_write(bsd_ramcow *cow, uint32_t lba, uint32_t count,
                      const uint8_t *input);
uint32_t bsd_ramcow_dirty_count(const bsd_ramcow *cow);
#endif
