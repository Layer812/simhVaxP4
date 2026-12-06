#include "../src/bsd_ramcow.h"
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <errno.h>
#include <assert.h>

static uint8_t immutable[16 * BSD_RAMCOW_SECTOR_SIZE];
static bsd_ramcow_index entries[16];
static uint8_t difference[8 * BSD_RAMCOW_SECTOR_SIZE];
static bsd_ramcow cow;
static int reads = 0;
static int fault = 0;
static int original_read(void *opaque, uint32_t lba, uint32_t count, uint8_t *out)
{
    (void)opaque;
    ++reads;
    if (fault) return -EIO;
    memcpy(out, immutable + (size_t)lba * BSD_RAMCOW_SECTOR_SIZE,
           (size_t)count * BSD_RAMCOW_SECTOR_SIZE);
    return 0;
}
int main(void)
{
    uint8_t out[3 * BSD_RAMCOW_SECTOR_SIZE], patch[3 * BSD_RAMCOW_SECTOR_SIZE];
    memset(immutable, 0x12, sizeof(immutable));
    memset(patch, 0xA5, sizeof(patch));
    assert(bsd_ramcow_init(&cow, 16, original_read, NULL, entries, 16,
                          difference, 8) == 0);
    assert(bsd_ramcow_read(&cow, 1, 3, out) == 0);
    assert(out[0] == 0x12 && reads == 1);
    assert(bsd_ramcow_write(&cow, 2, 3, patch) == 0);
    assert(bsd_ramcow_dirty_count(&cow) == 3);
    assert(bsd_ramcow_read(&cow, 1, 3, out) == 0);
    assert(out[0] == 0x12 && out[512] == 0xa5 && out[1024] == 0xa5);
    assert(reads == 2); /* only clean LBA1 fetched, not dirty LBA2/3 */
    assert(immutable[2 * 512] == 0x12); /* No base file writes */
    memset(patch, 0xBC, sizeof(patch));
    assert(bsd_ramcow_write(&cow, 2, 3, patch) == 0);
    assert(bsd_ramcow_dirty_count(&cow) == 3); /* repeated same LBAs reuse */
    assert(bsd_ramcow_read(&cow, 2, 1, out) == 0 && out[0] == 0xbc);
    assert(bsd_ramcow_write(&cow, 5, 3, patch) == 0);
    assert(bsd_ramcow_dirty_count(&cow) == 6);
    assert(bsd_ramcow_write(&cow, 8, 3, patch) == -ENOSPC);
    assert(bsd_ramcow_dirty_count(&cow) == 6); /* no partial commit */
    assert(bsd_ramcow_write(&cow, 15, 3, patch) == -EINVAL);
    assert(bsd_ramcow_read(&cow, UINT32_MAX, 1, out) == -EINVAL);
    /* A wholly dirty read never touches base SD, even if SD is unavailable. */
    fault = 1;
    const int reads_before_dirty = reads;
    assert(bsd_ramcow_read(&cow, 2, 1, out) == 0 && out[0] == 0xbc);
    assert(reads == reads_before_dirty);
    /* A clean read still reports actual media I/O failure. */
    assert(bsd_ramcow_read(&cow, 1, 1, out) == -EIO);
    fault = 0;
    assert(bsd_ramcow_read(&cow, 2, 1, out) == 0 && out[0] == 0xbc);
    assert(immutable[2 * 512] == 0x12);
    /* Dirty span LBA2..7 splits original LBA0..1 and LBA8 into two
     * contiguous reads, not nine individual SD reads. */
    uint8_t nine[9 * BSD_RAMCOW_SECTOR_SIZE];
    const int reads_before_runs = reads;
    assert(bsd_ramcow_read(&cow, 0, 9, nine) == 0);
    assert(reads == reads_before_runs + 2);
    assert(nine[0] == 0x12 && nine[1 * 512] == 0x12);
    assert(nine[2 * 512] == 0xbc && nine[7 * 512] == 0xbc);
    assert(nine[8 * 512] == 0x12);
    printf("PASS RAM COW: original immutable, coalesced clean SD reads, zero SD for dirty reads, overwrite, bounded quota, atomic ENOSPC, range/error gate\n");
    return 0;
}
