#include <assert.h>
#include <errno.h>
#include <stdio.h>
extern int simhp4_nuttx_system_disabled(const char *);
int main(void)
{
  errno = 0;
  assert(simhp4_nuttx_system_disabled("touch /") == -1);
  assert(errno == ENOSYS);
  assert(simhp4_nuttx_system_disabled(NULL) == -1);
  puts("PASS R12 host-SCP spawn denied");
  return 0;
}
