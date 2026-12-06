#ifndef BSD_RQ0_NUTTX_H
#define BSD_RQ0_NUTTX_H
#include <stdint.h>
#include <stddef.h>
#define BSD_RAMCOW_SECTOR_SIZE 512u
#define BSD_RQ0_IMAGE_BYTES UINT64_C(622932480)
#define BSD_RQ0_IMAGE_SECTORS UINT32_C(1216665)
#ifndef BSD_RQ0_IMAGE_PATH
#define BSD_RQ0_IMAGE_PATH "/mnt/QUASDISK.DSK"
#endif
typedef struct {uint32_t lba; uint32_t slot;} bsd_ramcow_index;
typedef struct {unsigned flags;} UNIT;
typedef int t_stat;
#define SCPE_OK 0
int bsd_rq0_configure(bsd_ramcow_index *,uint32_t,uint8_t *,uint32_t);
int bsd_rq0_unconfigure(void);
int bsd_rq0_isavailable(UNIT *);
#endif
