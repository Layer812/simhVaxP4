/* SPDX-License-Identifier: MIT
 * File-backed RQ0 adapter: base opened O_RDONLY, guest writes only to RAM.
 * RQ0 completion callbacks are invoked synchronously on the SIMH Core0
 * thread, exactly like sim_disk_*sect_a without SIM_ASYNCH_IO enabled.
 * NEVER call these functions from an SDHOST interrupt or Core1 worker.
 */
#define _POSIX_C_SOURCE 200809L
#include "bsd_rq0_nuttx.h"
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

extern UNIT rq_unit[];

static bsd_ramcow s_cow;
static bsd_ramcow_index *s_index;
static uint8_t *s_storage;
static uint32_t s_buckets;
static uint32_t s_limit;
static int s_fd = -1;
static int s_configured;
static UNIT *s_attached;

static int read_pristine(void *opaque, uint32_t lba, uint32_t count,
                         uint8_t *output)
{
    (void)opaque;
    if (s_fd < 0 || !output || !count ||
        lba >= BSD_RQ0_IMAGE_SECTORS ||
        count > BSD_RQ0_IMAGE_SECTORS - lba)
        return -EINVAL;
    /* pread never mutates the shared VFS seek offset, so a future NuttX
     * reader/cache can share this file descriptor safely with locking. */
    const uint64_t start = (uint64_t)lba * BSD_RAMCOW_SECTOR_SIZE;
    size_t remaining = (size_t)count * BSD_RAMCOW_SECTOR_SIZE;
    size_t copied = 0;
    while (remaining) {
        /* Bound each syscall for NuttX DMA/driver adapters.  pread may
         * legally return fewer bytes; neither EOF nor a short read is OK. */
        const size_t n = remaining > 16384u ? 16384u : remaining;
        const ssize_t got = pread(s_fd, output + copied, n,
                                   (off_t)(start + copied));
        if (got < 0 && errno == EINTR) continue;
        if (got <= 0) return -EIO;
        remaining -= (size_t)got;
        copied += (size_t)got;
    }
    return 0;
}

int bsd_rq0_configure(bsd_ramcow_index *index, uint32_t buckets,
                      uint8_t *dirty_data, uint32_t max_dirty)
{
    if (s_configured || s_attached || s_fd >= 0) return -EBUSY;
    const int rc = bsd_ramcow_init(&s_cow, BSD_RQ0_IMAGE_SECTORS,
                                    read_pristine, NULL, index,
                                    buckets, dirty_data, max_dirty);
    if (rc) return rc;
    s_index = index;
    s_storage = dirty_data;
    s_buckets = buckets;
    s_limit = max_dirty;
    s_configured = 1;
    return 0;
}

/* Remove persistent pointers before releasing caller-owned external RAM. */
int bsd_rq0_unconfigure(void)
{
    if (s_attached || s_fd >= 0) return -EBUSY;
    if (!s_configured) return -EINVAL;
    memset(&s_cow, 0, sizeof(s_cow));
    s_index = NULL;
    s_storage = NULL;
    s_buckets = 0;
    s_limit = 0;
    s_configured = 0;
    return 0;
}

t_stat bsd_rq0_attach(UNIT *unit, const char *path)
{
    if (unit != &rq_unit[0]) return SCPE_ARG;
    if (!s_configured || !path || strcmp(path, BSD_RQ0_IMAGE_PATH))
        return SCPE_ARG;
    if (s_attached || s_fd >= 0 || (unit->flags & UNIT_ATT))
        return SCPE_ALATT;
    if (unit->filename || unit->fileref || unit->up8)
        return SCPE_IERR;
    const int fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) return SCPE_OPENERR;
    struct stat st;
    if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) ||
        st.st_size != (off_t)BSD_RQ0_IMAGE_BYTES) {
        close(fd);
        return SCPE_FMT;
    }
    char *name = malloc(strlen(path) + 1u);
    if (!name) { close(fd); return SCPE_MEM; }
    strcpy(name, path);
    /* Never obtain a writable host descriptor, not even during detach.
     * This UNIT has no sim_disk context; all RQ0 disk methods MUST be
     * routed to bsd_rq0_* by the strictly pinned RQ source patcher. */
    s_fd = fd;
    s_attached = unit;
    unit->filename = name;
    unit->fileref = NULL;
    unit->up8 = NULL;
    unit->flags = (unit->flags | UNIT_ATT) & ~(uint32_t)UNIT_RO;
    return SCPE_OK;
}

t_stat bsd_rq0_detach(UNIT *unit)
{
    if (unit != &rq_unit[0]) return SCPE_ARG;
    if (unit != s_attached) return SCPE_UNATT;
    close(s_fd);
    s_fd = -1;
    s_attached = NULL;
    unit->flags &= ~(uint32_t)(UNIT_ATT | UNIT_RO);
    free(unit->filename);
    unit->filename = NULL;
    /* Discard volatile guest writes on every detach. */
    if (s_configured && bsd_ramcow_init(&s_cow, BSD_RQ0_IMAGE_SECTORS,
                         read_pristine, NULL, s_index,
                         s_buckets, s_storage, s_limit) != 0)
        return SCPE_IERR;
    return SCPE_OK;
}

t_stat bsd_rq0_unload(UNIT *unit)
{
    if (unit == &rq_unit[0]) return bsd_rq0_detach(unit);
    return sim_disk_unload(unit);
}

t_stat bsd_rq0_perror(UNIT *unit, const char *message)
{
    if (unit == &rq_unit[0]) {
        sim_printf("RQ0 RAM-COW error: %s (pristine disk is read-only)\n",
                   message ? message : "I/O failed");
        return SCPE_OK;
    }
    return sim_disk_perror(unit, message);
}

t_stat bsd_rq0_clearerr(UNIT *unit)
{
    if (unit == &rq_unit[0]) return SCPE_OK; /* no FILE* exists to clear */
    return sim_disk_clearerr(unit);
}

t_stat bsd_rq0_reset(UNIT *unit)
{
    if (unit == &rq_unit[0]) return SCPE_OK;
    return sim_disk_reset(unit);
}

t_bool bsd_rq0_isavailable(UNIT *unit)
{
    if (unit == &rq_unit[0])
        return (unit == s_attached && s_fd >= 0 &&
                (unit->flags & UNIT_ATT)) ? TRUE : FALSE;
    return sim_disk_isavailable(unit);
}

static t_stat transfer(UNIT *unit, t_lba lba, uint8 *data,
                       t_seccnt *done, t_seccnt count,
                       DISK_PCALLBACK cb, int is_write)
{
    if (done) *done = 0;
    int rc = -ENODEV;
    if (unit == s_attached && s_fd >= 0 && data && count &&
        lba < BSD_RQ0_IMAGE_SECTORS &&
        count <= BSD_RQ0_IMAGE_SECTORS - lba)
        rc = is_write ? bsd_ramcow_write(&s_cow, lba, count, data)
                      : bsd_ramcow_read(&s_cow, lba, count, data);
    const t_stat status = rc == 0 ? SCPE_OK : SCPE_IOERR;
    if (rc == 0 && done) *done = count;
    /* RQ does not inspect the immediate return; it consumes io_status via
     * its supplied callback and schedules the bottom-half event. Exactly
     * one callback, including on I/O failure, is required. */
    if (cb) cb(unit, status);
    return status;
}

t_stat bsd_rq0_rdsect_a(UNIT *unit, t_lba lba, uint8 *data,
                         t_seccnt *done, t_seccnt count, DISK_PCALLBACK cb)
{
    if (unit != &rq_unit[0])
        return sim_disk_rdsect_a(unit, lba, data, done, count, cb);
    return transfer(unit, lba, data, done, count, cb, 0);
}

t_stat bsd_rq0_wrsect_a(UNIT *unit, t_lba lba, uint8 *data,
                         t_seccnt *done, t_seccnt count, DISK_PCALLBACK cb)
{
    if (unit != &rq_unit[0])
        return sim_disk_wrsect_a(unit, lba, data, done, count, cb);
    return transfer(unit, lba, data, done, count, cb, 1);
}

uint32_t bsd_rq0_dirty_count(void)
{
    return s_configured ? bsd_ramcow_dirty_count(&s_cow) : 0;
}
