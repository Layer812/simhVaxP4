/* SPDX-License-Identifier: MIT
 * NuttX-only SIMH SCP host/version spawn compatibility.
 * MicroVAX guest execution and 4.3BSD process semantics are unaffected;
 * popen/pclose are only OS-side SIMH management commands. There is no
 * equivalent ESP-IDF POSIX signal no-op; NuttX provides real POSIX signals.
 */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <errno.h>

#ifndef CONFIG_SIMHP4_NUTTX_VAX
#error "The SIMH spawn shim must only compile in the isolated NuttX build"
#endif

FILE *popen(const char *command, const char *type)
{
    (void)command;
    (void)type;
    errno=ENOSYS;
    return NULL;
}
int pclose(FILE *stream)
{
    (void)stream;
    errno=ENOSYS;
    return -1;
}
