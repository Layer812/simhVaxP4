#include "bsd_vax_keyboard_nuttx.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void)
{
    uint8_t byte = 0;
    assert(bsd_vax_keyboard_dequeue(&byte)==-1);
    assert(simhp4_vax_keyboard_enqueue('X')==0);
    assert(simhp4_vax_keyboard_init()==1);
    assert(simhp4_vax_keyboard_pending_count()==0);
    assert(simhp4_vax_keyboard_dequeue_count()==0);
    const char *command="BOOT/R5:2 DUA0\r";
    for(size_t i=0;i<15;i++) {
        assert(simhp4_vax_keyboard_enqueue((uint8_t)command[i])==1);
        assert(simhp4_vax_keyboard_pending_count()==1);
        assert(bsd_vax_keyboard_dequeue(&byte)==1 && byte==(uint8_t)command[i]);
        assert(simhp4_vax_keyboard_dequeue_count()==(uint32_t)(i+1u));
    }
    assert(bsd_vax_keyboard_dequeue(&byte)==0);
    for(unsigned i=0;i<BSD_VAX_KBD_CAPACITY;i++)assert(simhp4_vax_keyboard_enqueue((uint8_t)i)==1);
    assert(simhp4_vax_keyboard_pending_count()==BSD_VAX_KBD_CAPACITY);
    assert(simhp4_vax_keyboard_enqueue(0xff)==0);
    assert(simhp4_vax_keyboard_drop_count()==1);
    for(unsigned i=0;i<BSD_VAX_KBD_CAPACITY;i++) {
        assert(bsd_vax_keyboard_dequeue(&byte)==1);
        assert(byte==(uint8_t)i);
    }
    assert(simhp4_vax_keyboard_pending_count()==0);
    assert(simhp4_vax_keyboard_dequeue_count()==15u+BSD_VAX_KBD_CAPACITY);
    puts("PASS NuttX POSIX keyboard FIFO: 15 single-user bytes with ACK, 128-capacity, overflow guard");
    return 0;
}
