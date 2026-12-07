#!/usr/bin/env python3
"""R15: read-only SD card mount in SHA-pinned isolated NuttX build tree.

The upstream ESP32-P4 Tab5 SPI SD board support supplies power and
/dev/mmcsd0. Its NSH reference mounts VFAT read-write; first guest boot
MUST instead mount /mnt read-only. Apply ONLY to disposable GitHub Actions
checkout after checking pinned NuttX Git SHA. No device interaction.
"""
from pathlib import Path
import argparse
import subprocess

NUTTX_SHA = "1eedefaeb0fd1b89a091c7f5b0860b4b624beb7b"
SCRIPT = "boards/risc-v/esp32p4/esp32p4-tab5/src/esp32p4_bringup.c"
OLD = 'nx_mount("/dev/mmcsd0", "/mnt", "vfat", 0, NULL);'
NEW = 'nx_mount("/dev/mmcsd0", "/mnt", "vfat", MS_RDONLY, NULL);'
HEADER = "#include <sys/types.h>\n"

def patch_text(source: str) -> str:
    if "R15_SIMH_BSD_READONLY_MOUNT" in source:
        raise ValueError("R15 board mount already altered")
    if source.count(OLD) != 2 or source.count(HEADER) != 1:
        raise ValueError("R15 pinned upstream Tab5 SPI mount source changed")
    if source.count("#ifdef CONFIG_MMCSD_SPI") != 1:
        raise ValueError("R15 expected MMCSD_SPI board initialization missing")
    source = source.replace(HEADER, HEADER + "#include <sys/mount.h>\n", 1)
    source = source.replace(OLD, NEW)
    if source.count(NEW) != 2 or source.count(OLD) != 0:
        raise ValueError("R15 cannot enforce mount RO on both attempts")
    return "/* R15_SIMH_BSD_READONLY_MOUNT: isolated NuttX checkout only */\n" + source

def apply(nuttx: Path) -> None:
    nuttx = nuttx.resolve()
    head = subprocess.check_output(
        ["git","-C",str(nuttx),"rev-parse","HEAD"],text=True).strip()
    if head != NUTTX_SHA:
        raise ValueError("R15 wrong pinned NuttX checkout SHA "+head)
    p = nuttx / SCRIPT
    if not p.is_file():
        raise FileNotFoundError(p)
    dirty = subprocess.check_output(
        ["git","-C",str(nuttx),"status","--porcelain","--",SCRIPT],
        text=True).strip()
    if dirty:
        raise ValueError("R15 refuses to overwrite modified board")
    p.write_text(patch_text(p.read_text(encoding="utf-8")),
                 encoding="utf-8")
    print("R15_BOARD_SD_SPI3_VFAT_READONLY_ONLY_PASS")
    print("R15_NUTTX_PINNED_SHA",head)
    print("NO_FLASH_NO_SD_WRITES")

if __name__ == "__main__":
    ap=argparse.ArgumentParser()
    ap.add_argument("--nuttx",required=True,type=Path)
    apply(ap.parse_args().nuttx)
