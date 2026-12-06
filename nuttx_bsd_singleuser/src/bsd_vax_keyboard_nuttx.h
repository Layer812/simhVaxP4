/* SPDX-License-Identifier: MIT
 * NuttX/Core0 SIMH host keyboard FIFO. Producer: ROM boot supervisor and
 * later Tab5 touch keyboard; consumer: SIMH TTI poll in the guest CPU task.
 */
#ifndef BSD_VAX_KEYBOARD_NUTTX_H
#define BSD_VAX_KEYBOARD_NUTTX_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define BSD_VAX_KBD_CAPACITY 128u
/* R80 ABI, replacements for FreeRTOS queue functions in sim_console_esp. */
int simhp4_vax_keyboard_init(void);
int simhp4_vax_keyboard_enqueue(uint8_t byte);
uint32_t simhp4_vax_keyboard_pending_count(void);
uint32_t simhp4_vax_keyboard_dequeue_count(void);
uint32_t simhp4_vax_keyboard_drop_count(void);
/* Native NuttX SIMH TTI adapter calls this to consume one byte; return 1
 * on success, 0 empty, -1 if not initialized or mutex failure.
 */
int bsd_vax_keyboard_dequeue(uint8_t *out);
#ifdef __cplusplus
}
#endif
#endif
