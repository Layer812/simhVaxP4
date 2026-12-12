/* SPDX-License-Identifier: MIT
 * SIMH SCP has an optional SPAWN/SHELL host command that must never run
 * during the NuttX single-user BSD boot path. Per-TU CMake macro redirects
 * only scp.c's system() call to this explicit fail-closed implementation.
 * Guest 4.3BSD shell and VAX guest instructions are completely unrelated.
 */
#ifndef CONFIG_SIMHP4_NUTTX_VAX
#error "NuttX first-shell SCP isolation only"
#endif
#include <errno.h>
int simhp4_nuttx_system_disabled(const char *command)
{
  (void)command;
  errno = ENOSYS;
  return -1;
}
