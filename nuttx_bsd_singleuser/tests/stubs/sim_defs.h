#ifndef SIM_DEFS_H
#define SIM_DEFS_H
#include <stdint.h>
#include <stdio.h>
typedef int t_stat;
typedef int t_bool;
typedef uint8_t uint8;
typedef uint32_t t_lba;
typedef uint32_t t_seccnt;
typedef struct sim_unit {
    unsigned flags;
    char *filename;
    FILE *fileref;
    void *up8;
} UNIT;
#define UNIT_ATT 0000020
#define UNIT_RO 0000002
#define TRUE 1
#define FALSE 0
#define SCPE_OK 0
int sim_printf(const char *, ...);
#define SCPE_IERR 2
#define SCPE_MEM 3
#define SCPE_UNATT 4
#define SCPE_ARG 5
#define SCPE_ALATT 6
#define SCPE_OPENERR 7
#define SCPE_FMT 8
#define SCPE_IOERR 9
#endif
