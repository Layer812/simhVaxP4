/* SPDX-License-Identifier: MIT
 * Native NuttX arch glue for ESP32-P4 rev < 3 HS UTMI only.
 * Do NOT touch the USB FS/Serial-JTAG controller.
 * Clock/reset sequence from pinned Espressif usb_utmi_hal.c.
 */
#include <nuttx/config.h>
#include <nuttx/arch.h>
#include <nuttx/irq.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdatomic.h>
#include "esp_irq.h"
#include "esp_private/periph_ctrl.h"
#include "hal/usb_utmi_ll.h"
#include "soc/usb_utmi_struct.h"
#if defined(CONFIG_SMP)
#error "R26 TinyUSB single-owner worker requires the R25 single-core configuration"
#endif
#if !defined(CONFIG_ESP32P4_SELECTS_REV_LESS_V3)
#error "R26 HS UTMI glue is restricted to ESP32-P4 rev < 3"
#endif
extern void hcd_int_handler(uint8_t rhport,bool in_isr);
static int cpuint=-1;
static atomic_int usb_fault;
bool bsd_usbhs_faulted(void){return atomic_load_explicit(&usb_fault,memory_order_acquire)!=0;}
/* TinyUSB TU_ASSERT hook; callable in interrupt context. No printf or locks. */
void r26_usb_assert_fault(void)
{
  atomic_store_explicit(&usb_fault,1,memory_order_release);
  if(cpuint>=0)up_disable_irq(ESP_IRQ_USB_OTG);
}
static int usbhs_isr(int irq,void *context,void *arg)
{
  (void)irq;(void)context;(void)arg;
  hcd_int_handler(1,true);
  return 0;
}
void bsd_usbhs_irq_set(bool enable)
{
  if(cpuint<0)return;
  if(enable&&!bsd_usbhs_faulted())up_enable_irq(ESP_IRQ_USB_OTG);
  else up_disable_irq(ESP_IRQ_USB_OTG);
}
int bsd_usbhs_prepare(void)
{
  if(cpuint>=0)return 0;
  atomic_store(&usb_fault,0);
  PERIPH_RCC_ATOMIC(){
    _usb_utmi_ll_enable_bus_clock(true);
    _usb_utmi_ll_reset_register();
  }
  usb_utmi_ll_enable_precise_detection(true);
  usb_utmi_ll_configure_ls(&USB_UTMI,true);
  int irq=esp_setup_irq(USB_OTG_INTR_SOURCE,ESP_IRQ_PRIORITY_DEFAULT,
                        ESP_IRQ_TRIGGER_LEVEL,usbhs_isr,0);
  if(irq<0){
    PERIPH_RCC_ATOMIC(){_usb_utmi_ll_enable_bus_clock(false);}
    return irq;
  }
  cpuint=irq;up_disable_irq(ESP_IRQ_USB_OTG);
  return 0;
}
void bsd_usbhs_release(void)
{
  if(cpuint<0)return;
  up_disable_irq(ESP_IRQ_USB_OTG);
  esp_teardown_irq(USB_OTG_INTR_SOURCE,cpuint);
  cpuint=-1;
  /* Stop HS controller even after a partially completed TinyUSB init. */
  PERIPH_RCC_ATOMIC(){_usb_utmi_ll_reset_register();_usb_utmi_ll_enable_bus_clock(false);}
}
