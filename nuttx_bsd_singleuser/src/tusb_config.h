#ifndef SIMHP4_TUSB_CONFIG_H
#define SIMHP4_TUSB_CONFIG_H
#define CFG_TUSB_MCU OPT_MCU_ESP32P4
#define CFG_TUSB_OS OPT_OS_NONE
#define CFG_TUSB_DEBUG 0
#define CFG_TUSB_RHPORT1_MODE (OPT_MODE_HOST | OPT_MODE_HIGH_SPEED)
#define CFG_TUH_ENABLED 1
#define CFG_TUD_ENABLED 0
#define CFG_TUH_DEVICE_MAX 1
#define CFG_TUH_HUB 0
#define CFG_TUH_HID 4
/* Share the same interface bound with host core and HID class. */
#define CFG_TUH_INTERFACE_MAX 8
/* Never emit RISC-V ebreak for a recoverable USB protocol assertion. */
#define CFG_TUSB_DEBUG_BREAKPOINT r26_usb_assert_fault
#define CFG_TUH_HID_EPIN_BUFSIZE 64
#define CFG_TUH_HID_EPOUT_BUFSIZE 64
#define CFG_TUH_ENUMERATION_BUFSIZE 512
#define CFG_TUH_DWC2_DMA_ENABLE 0
#define CFG_TUH_DWC2_SLAVE_ENABLE 1
#define CFG_TUH_MEM_DCACHE_ENABLE 0
#define CFG_TUSB_MEM_ALIGN __attribute__((aligned(4)))
#endif
