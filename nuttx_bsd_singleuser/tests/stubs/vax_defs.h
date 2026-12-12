/* Host test only. Actual app compiles against pinned SIMH VAX headers. */
#ifndef STUB_VAX_DEFS_H
#define STUB_VAX_DEFS_H
#include <stdint.h>
typedef int32_t int32;
typedef uint8_t uint8;
typedef uint32_t uint32;
typedef int t_stat;
typedef int t_bool;
typedef struct { int dummy; } DEVICE;
#define NVRSIZE 128
#define TRUE 1
#define SCPE_OK 0
#define RU_BOOT 123
#define CONST const
int sim_ttinit(void);
int sim_ttclose(void);
#endif
