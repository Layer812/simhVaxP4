/* SPDX-License-Identifier: MIT
 * NuttX single-user RQ0, host read-only image and volatile RAM COW.
 * This header is included only by the NuttX SIMH build, not Pyxel.
 */
#ifndef BSD_RQ0_NUTTX_H
#define BSD_RQ0_NUTTX_H
#include "sim_defs.h"
#include "sim_disk.h"
#include "bsd_ramcow.h"

#ifndef BSD_RQ0_IMAGE_PATH
#define BSD_RQ0_IMAGE_PATH "/mnt/QUASDISK.DSK"
#endif
#define BSD_RQ0_IMAGE_BYTES UINT64_C(622932480)
#define BSD_RQ0_IMAGE_SECTORS UINT32_C(1216665)

/* Caller provides storage in NuttX-managed memory, ideally PSRAM, before
 * invoking SIMH's RQ attach. Only the SIMH Core0 thread may call these APIs.
 * Allocation, VFS mount and optional worker scheduling remain OS-owned.
 */
int bsd_rq0_configure(bsd_ramcow_index *index, uint32_t buckets,
                      uint8_t *dirty_data, uint32_t max_dirty);

/* After RQ detach, clear static pointers before caller PSRAM free. */
int bsd_rq0_unconfigure(void);

t_stat bsd_rq0_attach(UNIT *unit, const char *path);
t_stat bsd_rq0_detach(UNIT *unit);
t_stat bsd_rq0_reset(UNIT *unit);
t_stat bsd_rq0_unload(UNIT *unit);
t_stat bsd_rq0_perror(UNIT *unit, const char *message);
t_stat bsd_rq0_clearerr(UNIT *unit);
t_bool bsd_rq0_isavailable(UNIT *unit);
t_stat bsd_rq0_rdsect_a(UNIT *unit, t_lba lba, uint8 *data,
                        t_seccnt *done, t_seccnt count, DISK_PCALLBACK cb);
t_stat bsd_rq0_wrsect_a(UNIT *unit, t_lba lba, uint8 *data,
                        t_seccnt *done, t_seccnt count, DISK_PCALLBACK cb);
uint32_t bsd_rq0_dirty_count(void);
#endif
