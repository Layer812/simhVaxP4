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
BOARD_CMAKE = "boards/risc-v/esp32p4/esp32p4-tab5/src/CMakeLists.txt"
CMAKE_ANCHOR = "if(CONFIG_ESP32P4_TAB5_LCD)\n"
CMAKE_SDCODE = "if(CONFIG_MMCSD_SPI)\n  list(APPEND SRCS esp32p4_sd_power.c)\nendif()\n\n"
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

def patch_board_cmake(text: str) -> str:
    # Upstream Make.defs includes esp32p4_sd_power.c but CMakeLists misses it.
    # The source itself is retained unchanged. Exact original source guard.
    if text.count(CMAKE_ANCHOR) != 1 or "esp32p4_sd_power.c" in text:
        raise ValueError("R15 pinned Tab5 board CMake SD anchor changed")
    if "set(SRCS esp32p4_boot.c esp32p4_bringup.c)" not in text:
        raise ValueError("R15 original CMake source roots changed")
    return text.replace(CMAKE_ANCHOR, CMAKE_SDCODE+CMAKE_ANCHOR,1)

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
    cp = nuttx / BOARD_CMAKE
    if not cp.is_file():
        raise FileNotFoundError(cp)
    cdirt = subprocess.check_output(
        ["git","-C",str(nuttx),"status","--porcelain","--",BOARD_CMAKE],
        text=True).strip()
    if cdirt:
        raise ValueError("R15 board CMake already modified; refuse overwrite")
    # Inspect and validate BOTH original files before changing either.
    patched_bringup = patch_text(p.read_text(encoding="utf-8"))
    patched_cmake = patch_board_cmake(cp.read_text(encoding="utf-8"))
    p.write_text(patched_bringup, encoding="utf-8")
    cp.write_text(patched_cmake, encoding="utf-8")
    print("R15_SD_POWER_CMAKE_REGISTERED_PINNED_BOARD_SOURCE")
    print("R15_BOARD_SD_SPI3_VFAT_READONLY_ONLY_PASS")
    print("R15_NUTTX_PINNED_SHA",head)
    print("NO_FLASH_NO_SD_WRITES")

if __name__ == "__main__":
    ap=argparse.ArgumentParser()
    ap.add_argument("--nuttx",required=True,type=Path)
    apply(ap.parse_args().nuttx)
