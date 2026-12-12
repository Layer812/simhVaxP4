/* SPDX-License-Identifier: MIT
 * Replacement for pinned TinyUSB ESP-IDF-only DWC2 adapter.
 * Retain the original ESP32-P4 DWC2 hardware descriptors.
 * NuttX owns the native IRQ and the HS UTMI clocks.
 */
#ifndef TUSB_DWC2_ESP32_H_
#define TUSB_DWC2_ESP32_H_
#define DWC2_EP_MAX 16
static const dwc2_controller_t _dwc2_controller[]={
  {.reg_base=0x50040000UL,.irqnum=103,.ep_count=7,.ep_in_count=5,.otg_dfifo_depth=256},
  {.reg_base=0x50000000UL,.irqnum=93,.ep_count=16,.ep_in_count=8,.otg_dfifo_depth=1024}
};
extern void bsd_usbhs_irq_set(bool enable);
extern void tusb_time_delay_ms_api(uint32_t ms);
TU_ATTR_ALWAYS_INLINE static inline void dwc2_clock_init(uint8_t rhport,tusb_role_t role)
{(void)rhport;(void)role;/* prepared before tuh_init */}
TU_ATTR_ALWAYS_INLINE static inline void dwc2_int_set(uint8_t rhport,tusb_role_t role,bool enabled)
{if(rhport==1&&role==TUSB_ROLE_HOST)bsd_usbhs_irq_set(enabled);}
TU_ATTR_ALWAYS_INLINE static inline void dwc2_remote_wakeup_delay(void)
{tusb_time_delay_ms_api(1);}
TU_ATTR_ALWAYS_INLINE static inline void dwc2_phy_init(dwc2_regs_t *d,uint8_t type)
{(void)d;(void)type;}
TU_ATTR_ALWAYS_INLINE static inline void dwc2_phy_deinit(dwc2_regs_t *d,uint8_t type)
{(void)d;(void)type;}
TU_ATTR_ALWAYS_INLINE static inline void dwc2_phy_update(dwc2_regs_t *d,uint8_t type)
{(void)d;(void)type;}
#endif
