#!/usr/bin/env python3
"""R13: relocate ONLY isolated SIMH archive data/BSS in SHA-pinned NuttX link.

This modifies a freshly checked-out *temporary* NuttX workspace after its
Git SHA was validated in R7. Never run on any persistent/production NuttX.
No device, flash, SD or OTA access.
"""
from pathlib import Path
import argparse
import subprocess

NUTTX_SHA = "1eedefaeb0fd1b89a091c7f5b0860b4b624beb7b"
SCRIPT = "boards/risc-v/esp32p4/common/scripts/esp32p4_sections.ld"
LIB = "*libapps_simhbsd.a"

# The NuttX linker already supports .dram1.data (high internal SRAM)
# and .ext_ram.bss (PSRAM BSS with startup zeroing / heap exclusion).
# Only move archive-owned sections; kernel / bootloader data stay in
# their original low-SRAM locations.
REPLACEMENTS = (
    ("EXCLUDE_FILE(*libpython3.13.a) *(.data)",
     "EXCLUDE_FILE(*libpython3.13.a *libapps_simhbsd.a) *(.data)", 1),
    ("EXCLUDE_FILE(*libpython3.13.a) *(.data.*)",
     "EXCLUDE_FILE(*libpython3.13.a *libapps_simhbsd.a) *(.data.*)", 1),
    ("EXCLUDE_FILE(*libpython3.13.a) *(.gnu.linkonce.d.*)",
     "EXCLUDE_FILE(*libpython3.13.a *libapps_simhbsd.a) *(.gnu.linkonce.d.*)", 1),
    ("*libpython3.13.a:(.data .data.* .gnu.linkonce.d.*)\n",
     "*libpython3.13.a:(.data .data.* .gnu.linkonce.d.*)\n"
     "    *libapps_simhbsd.a:(.data .data.* .gnu.linkonce.d.*)\n", 1),
    ("EXCLUDE_FILE(*libpython3.13.a) *(.bss)",
     "EXCLUDE_FILE(*libpython3.13.a *libapps_simhbsd.a) *(.bss)", 1),
    ("EXCLUDE_FILE(*libpython3.13.a) *(.bss.*)",
     "EXCLUDE_FILE(*libpython3.13.a *libapps_simhbsd.a) *(.bss.*)", 1),
    ("EXCLUDE_FILE(*libpython3.13.a) *(.gnu.linkonce.b.*)",
     "EXCLUDE_FILE(*libpython3.13.a *libapps_simhbsd.a) *(.gnu.linkonce.b.*)", 1),
    ("EXCLUDE_FILE(*libpython3.13.a) *(.bss .bss.*)",
     "EXCLUDE_FILE(*libpython3.13.a *libapps_simhbsd.a) *(.bss .bss.*)", 1),
    ("EXCLUDE_FILE(*libpython3.13.a) *(COMMON)",
     "EXCLUDE_FILE(*libpython3.13.a *libapps_simhbsd.a) *(COMMON)", 2),
    ("*libpython3.13.a:(.bss .bss.*)\n",
     "*libpython3.13.a:(.bss .bss.*)\n"
     "    *libapps_simhbsd.a:(.bss .bss.* .gnu.linkonce.b.* COMMON)\n", 1),
)

def patch_text(s: str) -> str:
    if "R13_NUTTX_BSD_MEMORY_SPLIT" in s:
        raise RuntimeError("R13 refuses repeated linker rewrite")
    if ".ext_ram.bss (NOLOAD)" not in s or ".dram1.data :" not in s:
        raise RuntimeError("NuttX high SRAM / external BSS sections absent")
    for before, after, count in REPLACEMENTS:
        actual = s.count(before)
        if actual != count:
            raise RuntimeError(
                f"R13_PINNED_LINKER_ANCHOR_CHANGED expected={count} got={actual} {before!r}")
        s = s.replace(before, after)
    return "/* R13_NUTTX_BSD_MEMORY_SPLIT: isolated build; original preserved in Git */\n" + s

def apply(nuttx: Path) -> None:
    nuttx = nuttx.resolve()
    head = subprocess.check_output(
        ["git", "-C", str(nuttx), "rev-parse", "HEAD"], text=True).strip()
    if head != NUTTX_SHA:
        raise RuntimeError(f"R13 wrong NuttX revision: {head}")
    path = nuttx / SCRIPT
    if not path.is_file():
        raise FileNotFoundError(path)
    # Refuse to touch a previously modified linker (R7 changes only other paths).
    dirty = subprocess.check_output(
        ["git","-C",str(nuttx),"status","--porcelain","--",SCRIPT],text=True).strip()
    if dirty:
        raise RuntimeError("R13 linker file already dirty; refuse overwrite")
    result = patch_text(path.read_text(encoding="utf-8"))
    path.write_text(result, encoding="utf-8")
    print("R13_ISOLATED_SIMH_DATA_HIGH_SRAM_AND_BSS_PSRAM_PASS")
    print("R13_ORIGINAL_NUTTX_GIT_REVISION_INTACT", head)
    print("NO_FLASH_NO_SD_WRITE")

if __name__ == "__main__":
    a = argparse.ArgumentParser()
    a.add_argument("--nuttx", type=Path, required=True)
    args = a.parse_args()
    apply(args.nuttx)
