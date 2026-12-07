#!/usr/bin/env python3
"""Prepare pinned real TinyUSB HCD in isolated build workspace, NO FLASH."""
import argparse,subprocess
from pathlib import Path
TINY_SHA="67b2864fc64316545939631315237dd93b063cb6"
NUTTX_SHA="1eedefaeb0fd1b89a091c7f5b0860b4b624beb7b"
def git(d,*args):
    return subprocess.check_output(["git","-C",str(d),*args],text=True).strip()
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
    orig.write_text((a.repo/"nuttx_bsd_singleuser/src/dwc2_esp32_nuttx.h").read_text())
    arch.write_text(text)
    print("R26_PINNED_REAL_TINYUSB_NATIVE_GLUE_STAGED_NO_FLASH")
if __name__=="__main__":main()
