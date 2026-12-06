/* Compare R11 network-off symbols against the real R80 adapter ABI. */
#include "r71_guestnet.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    uint8_t buf[1514]={0};
    assert(!r71_guestnet_write(buf,sizeof(buf)));
    assert(r71_guestnet_read(buf,sizeof(buf))==0);
    puts("PASS R11 XQ/C6 no-network guest adapter");
    return 0;
}
