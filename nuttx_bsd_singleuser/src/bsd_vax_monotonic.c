/* SPDX-License-Identifier: MIT */
#define _POSIX_C_SOURCE 200809L
#include "bsd_vax_monotonic.h"
#include <time.h>

int64_t bsd_vax_monotonic_us(void)
{
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0 || ts.tv_sec < 0 ||
        ts.tv_nsec < 0 || ts.tv_nsec >= 1000000000L)
        return 0; /* measurement only: never modify guest timing */
    return (int64_t)ts.tv_sec * 1000000LL + ts.tv_nsec / 1000LL;
}
