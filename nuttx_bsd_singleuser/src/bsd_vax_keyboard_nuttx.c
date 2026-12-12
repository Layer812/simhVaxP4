/* SPDX-License-Identifier: MIT */
#include "bsd_vax_keyboard_nuttx.h"
#include <pthread.h>
#include <stddef.h>
#include <string.h>

static pthread_mutex_t s_lock = PTHREAD_MUTEX_INITIALIZER;
static uint8_t s_bytes[BSD_VAX_KBD_CAPACITY];
static uint32_t s_head, s_size, s_dequeued, s_dropped;
static int s_ready;

/* Must run before the VAX CPU and boot supervisor start. Not a live reset. */
int simhp4_vax_keyboard_init(void)
{
    if (pthread_mutex_lock(&s_lock) != 0) return 0;
    memset(s_bytes, 0, sizeof(s_bytes));
    s_head = s_size = s_dequeued = s_dropped = 0;
    s_ready = 1;
    pthread_mutex_unlock(&s_lock);
    return 1;
}

int simhp4_vax_keyboard_enqueue(uint8_t byte)
{
    if (pthread_mutex_lock(&s_lock) != 0) return 0;
    int result = 0;
    if (s_ready && s_size < BSD_VAX_KBD_CAPACITY) {
        s_bytes[(s_head + s_size) % BSD_VAX_KBD_CAPACITY] = byte;
        ++s_size;
        result = 1;
    } else {
        ++s_dropped;
    }
    pthread_mutex_unlock(&s_lock);
    return result;
}

int bsd_vax_keyboard_dequeue(uint8_t *out)
{
    if (!out || pthread_mutex_lock(&s_lock) != 0) return -1;
    int result = 0;
    if (!s_ready) result = -1;
    else if (s_size) {
        *out = s_bytes[s_head];
        s_head = (s_head + 1u) % BSD_VAX_KBD_CAPACITY;
        --s_size;
        ++s_dequeued;
        result = 1;
    }
    pthread_mutex_unlock(&s_lock);
    return result;
}

uint32_t simhp4_vax_keyboard_pending_count(void)
{
    if (pthread_mutex_lock(&s_lock) != 0) return 0;
    const uint32_t n = s_size;
    pthread_mutex_unlock(&s_lock);
    return n;
}
uint32_t simhp4_vax_keyboard_dequeue_count(void)
{
    if (pthread_mutex_lock(&s_lock) != 0) return 0;
    const uint32_t n = s_dequeued;
    pthread_mutex_unlock(&s_lock);
    return n;
}
uint32_t simhp4_vax_keyboard_drop_count(void)
{
    if (pthread_mutex_lock(&s_lock) != 0) return 0;
    const uint32_t n = s_dropped;
    pthread_mutex_unlock(&s_lock);
    return n;
}
