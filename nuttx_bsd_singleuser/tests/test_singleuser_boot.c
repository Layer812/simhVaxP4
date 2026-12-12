#include "../src/bsd_singleuser_boot.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void)
{
    static const unsigned char expected[] = "BOOT/R5:2 DUA0\r";
    size_t size = 0;
    const unsigned char *cmd = bsd_singleuser_boot_command(&size);
    assert(size == sizeof(expected) - 1);
    assert(memcmp(expected, cmd, size) == 0);
    assert(cmd[size - 1] == '\r');
    assert(bsd_singleuser_boot_command(NULL) == cmd);
    puts("PASS: KA630 single-user BOOT/R5:2 DUA0 CR, exact bytes");
    return 0;
}
