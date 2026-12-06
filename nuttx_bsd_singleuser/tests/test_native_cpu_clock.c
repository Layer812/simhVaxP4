#include "../src/bsd_vax_monotonic.h"
#include <assert.h>
#include <inttypes.h>
#include <stdio.h>
#include <time.h>
int main(void)
{
    int64_t last=bsd_vax_monotonic_us();
    assert(last>0);
    for (int n=0;n<10000;n++) {
        const int64_t now=bsd_vax_monotonic_us();
        assert(now>=last);
        last=now;
    }
    printf("PASS native VAX portable monotonic clock: %" PRId64 " us\n",last);
    return 0;
}
