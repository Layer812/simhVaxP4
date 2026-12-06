#ifndef SIM_DISK_H
#define SIM_DISK_H
#include "sim_defs.h"
typedef void (*DISK_PCALLBACK)(UNIT *,t_stat);
t_stat sim_disk_rdsect_a(UNIT *,t_lba,uint8 *,t_seccnt *,t_seccnt,DISK_PCALLBACK);
t_stat sim_disk_wrsect_a(UNIT *,t_lba,uint8 *,t_seccnt *,t_seccnt,DISK_PCALLBACK);
t_stat sim_disk_reset(UNIT *);
t_stat sim_disk_unload(UNIT *);
t_stat sim_disk_perror(UNIT *, const char *);
t_stat sim_disk_clearerr(UNIT *);
t_bool sim_disk_isavailable(UNIT *);
#endif
