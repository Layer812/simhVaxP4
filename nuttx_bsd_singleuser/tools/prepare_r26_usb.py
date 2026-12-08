#!/usr/bin/env python3
"""Prepare pinned real TinyUSB HCD in isolated build workspace, NO FLASH."""
import argparse,subprocess
from pathlib import Path
TINY_SHA="67b2864fc64316545939631315237dd93b063cb6"
NUTTX_SHA="1eedefaeb0fd1b89a091c7f5b0860b4b624beb7b"
def git(d,*args):
    return subprocess.check_output(["git","-C",str(d),*args],text=True).strip()
def replace_exact(text, old, new, count=1):
    if text.count(old)!=count:
        raise ValueError("R26 FIX2 anchor mismatch: "+old)
    return text.replace(old,new)

def bounded_init(root):
    """Only host build: make reset/FIFO/mode task-context waits return errors.
    Runtime ISR channel loops are not modified by this patch.
    """
    folder=root/"src/portable/synopsys/dwc2"
    pins={"dwc2_common.c":"0e38218e395b5d5b0aaa50f733fd5f5678e53cbc",
          "dwc2_common.h":"bbe180ac9c28a1718c268890a44f812d280bb40c",
          "hcd_dwc2.c":"4c19ffc23c7ee5eed1f15081abe72e663d0a998f"}
    for name,sha in pins.items():
        if git(root,"hash-object",str((folder/name).relative_to(root)))!=sha:
            raise ValueError("R26 FIX2 upstream blob mismatch: "+name)
    h=(folder/"dwc2_common.h").read_text()
    h=replace_exact(h,"void dwc2_core_deinit(uint8_t rhport);","bool dwc2_core_deinit(uint8_t rhport);")
    h=replace_exact(h,"TU_ATTR_ALWAYS_INLINE static inline void dfifo_flush_tx",
        """/* R26 FIX2: only used by host init/deinit task context. */
extern uint32_t tusb_time_millis_api(void);
extern void tusb_time_delay_ms_api(uint32_t ms);
static inline bool r26_wait_reg(volatile uint32_t *reg,uint32_t mask,uint32_t want)
{
  uint32_t start=tusb_time_millis_api();
  do {
    if((*reg & mask)==want)return true;
    tusb_time_delay_ms_api(1);
  } while((uint32_t)(tusb_time_millis_api()-start)<250u);
  return false;
}
TU_ATTR_ALWAYS_INLINE static inline bool dfifo_flush_tx""")
    h=replace_exact(h,"TU_ATTR_ALWAYS_INLINE static inline void dfifo_flush_rx","TU_ATTR_ALWAYS_INLINE static inline bool dfifo_flush_rx")
    h=replace_exact(h,"while (0 != (dwc2->grstctl & GRSTCTL_TXFFLSH_Msk)) {}","return r26_wait_reg(&dwc2->grstctl, GRSTCTL_TXFFLSH_Msk, 0);")
    h=replace_exact(h,"while (0 != (dwc2->grstctl & GRSTCTL_RXFFLSH_Msk)) {}","return r26_wait_reg(&dwc2->grstctl, GRSTCTL_RXFFLSH_Msk, 0);")
    c=(folder/"dwc2_common.c").read_text()
    c=replace_exact(c,"static void reset_core(","static bool reset_core(")
    c=replace_exact(c,"while (!(dwc2->grstctl & GRSTCTL_AHBIDL)) {\n  }","if (!r26_wait_reg(&dwc2->grstctl, GRSTCTL_AHBIDL, GRSTCTL_AHBIDL)) return false;")
    c=replace_exact(c,"while (dwc2->grstctl & GRSTCTL_CSRST) {}","if (!r26_wait_reg(&dwc2->grstctl, GRSTCTL_CSRST, 0)) return false;")
    c=replace_exact(c,"while (!(dwc2->grstctl & GRSTCTL_CSRST_DONE)) {}","if (!r26_wait_reg(&dwc2->grstctl, GRSTCTL_CSRST_DONE, GRSTCTL_CSRST_DONE)) return false;")
    c=replace_exact(c,"while (!(dwc2->grstctl & GRSTCTL_AHBIDL)) {} // wait for AHB master IDLE","return r26_wait_reg(&dwc2->grstctl, GRSTCTL_AHBIDL, GRSTCTL_AHBIDL);")
    for name in ("phy_fs_init","phy_hs_init"):
        c=replace_exact(c,"static void "+name+"(","static bool "+name+"(")
        c=replace_exact(c,"    "+name+"(dwc2);","    if (!"+name+"(dwc2)) return false;")
    c=replace_exact(c,"  reset_core(dwc2);","  if (!reset_core(dwc2)) return false;",3)
    for arg in ("GHWCFG2_HSPHY_NOT_SUPPORTED","ghwcfg2.hs_phy_type"):
        c=replace_exact(c,"  dwc2_phy_update(dwc2, "+arg+");","  dwc2_phy_update(dwc2, "+arg+");\n  return true;")
    c=replace_exact(c,"  dfifo_flush_tx(dwc2, 0x10); // all tx fifo\n  dfifo_flush_rx(dwc2);","  if (!dfifo_flush_tx(dwc2, 0x10) || !dfifo_flush_rx(dwc2)) return false;")
    c=replace_exact(c,"void dwc2_core_deinit(","bool dwc2_core_deinit(")
    c=replace_exact(c,"  dwc2_phy_deinit(dwc2, hs_phy_type);","  dwc2_phy_deinit(dwc2, hs_phy_type);\n  return true;")
    d=(folder/"hcd_dwc2.c").read_text()
    d=replace_exact(d,"while ((dwc2->gintsts & GINTSTS_CMOD) != GINTSTS_CMODE_HOST) {}","if (!r26_wait_reg(&dwc2->gintsts, GINTSTS_CMOD, GINTSTS_CMODE_HOST)) return false;")
    d=replace_exact(d,"  dwc2_core_deinit(rhport);\n  return true;","  return dwc2_core_deinit(rhport);")
    for name,body in (("dwc2_common.h",h),("dwc2_common.c",c),("hcd_dwc2.c",d)):
        (folder/name).write_text(body)
    print("R26_FIX2_BOUNDED_HOST_INIT_STAGED")

def keyboard_only(root):
    """This firmware owns a terminal keyboard, not general HID interfaces."""
    rel="src/class/hid/hid_host.c"
    if git(root,"hash-object",rel)!="532f759a9ba171bd9c61ec5a47e1bee09cfa1227":
        raise ValueError("R26 FIX3 HID source mismatch")
    p=root/rel
    c=p.read_text()
    c=replace_exact(c,"  TU_VERIFY(TUSB_CLASS_HID == desc_itf->bInterfaceClass, 0);",
        """  TU_VERIFY(TUSB_CLASS_HID == desc_itf->bInterfaceClass, 0);
  /* R26 FIX3: unsupported composite HID interfaces are skipped before
   * allocating a slot or opening endpoints. Only alternate 0 boot keyboards.
   * usbh enum_parse_configuration_desc already handles driver open=0. */
  TU_VERIFY(desc_itf->bInterfaceSubClass == HID_SUBCLASS_BOOT &&
            desc_itf->bInterfaceProtocol == HID_ITF_PROTOCOL_KEYBOARD &&
            desc_itf->bAlternateSetting == 0 &&
            desc_itf->bInterfaceNumber < CFG_TUH_INTERFACE_MAX, 0);""")
    c=replace_exact(c,"  TU_ASSERT(p_hid, 0); // not enough interface, try to increase CFG_TUH_HID",
        "  TU_VERIFY(p_hid, 0); // unsupported additional interface; do not trap")
    p.write_text(c)
    print("R26_FIX3_BOOT_KEYBOARD_CLASS_FILTER_STAGED")

def main():
    p=argparse.ArgumentParser()
    for key in ("repo","nuttx","tinyusb"):p.add_argument("--"+key,required=True,type=Path)
    a=p.parse_args()
    if git(a.nuttx,"rev-parse","HEAD")!=NUTTX_SHA or git(a.tinyusb,"rev-parse","HEAD")!=TINY_SHA:
        raise ValueError("R26 pinned source mismatch")
    rel="src/portable/synopsys/dwc2/dwc2_esp32.h"
    if git(a.tinyusb,"hash-object",rel)!="085b27f9b158e16e0243cbd0b41cc79c6e86dfb3":
        # Exact hash below is the upstream blob, no source drift accepted.
        raise ValueError("R26 TinyUSB ESP32 adapter mismatch")
    orig=a.tinyusb/rel
    arch=a.nuttx/"arch/risc-v/src/common/espressif/CMakeLists.txt"
    text=arch.read_text()
    anchor="target_sources(arch PRIVATE ${SRCS})"
    if text.count(anchor)!=1:raise ValueError("R26 native arch target anchor mismatch")
    text=text.replace(anchor,anchor+'\nif(DEFINED SIMHP4_TINYUSB_DIR)\n  target_sources(arch PRIVATE "${SIMHP4_NUTTX_REPO_DIR}/nuttx_bsd_singleuser/src/bsd_usbhs_nuttx.c")\nendif()\n')
    bounded_init(a.tinyusb)
    keyboard_only(a.tinyusb)
    orig.write_text((a.repo/"nuttx_bsd_singleuser/src/dwc2_esp32_nuttx.h").read_text())
    arch.write_text(text)
    print("R26_PINNED_REAL_TINYUSB_NATIVE_GLUE_STAGED_NO_FLASH")
if __name__=="__main__":main()
