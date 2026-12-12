#!/usr/bin/env python3
"""R15 verify NuttX ELF + app-image BIN and emit source-pinned CI manifest.

Validation is build-only: never infer physical OTA/factory slot, never flash.
"""
from pathlib import Path
import argparse
import hashlib
import json
import struct

PINNED_NUTTX="1eedefaeb0fd1b89a091c7f5b0860b4b624beb7b"
PINNED_APPS="5879808b8ee175d9a3e77954014c38aef8ee8019"

def inspect(elf: Path, binary: Path, revision: str) -> dict:
    if len(revision)!=40 or any(c not in "0123456789abcdef" for c in revision):
        raise ValueError("R15 unverified source revision")
    e=elf.read_bytes()
    b=binary.read_bytes()
    if len(e)<1024 or e[:4]!=b"\x7fELF" or e[4]!=1 or e[5]!=1:
        raise ValueError("R15 expected nonempty 32-bit LE ELF")
    machine=struct.unpack_from("<H",e,18)[0]
    if machine!=243:
        raise ValueError("R15 ELF must target RISC-V e_machine=243")
    if len(b)<1024 or b[0]!=0xe9 or not(1<=b[1]<=16):
        raise ValueError("R15 expected esptool ESP image header, not raw ELF")
    return {
        "status":"NUTTX_RISCV_BUILD_ARTIFACT_ONLY_NO_FLASH",
        "revision":revision,"nuttx_sha":PINNED_NUTTX,"apps_sha":PINNED_APPS,
        "elf":{"name":elf.name,"bytes":len(e),"sha256":hashlib.sha256(e).hexdigest(),"machine":machine},
        "bin":{"name":binary.name,"bytes":len(b),"sha256":hashlib.sha256(b).hexdigest(),"header_magic":"0xE9","segments":b[1]},
        "board":"esp32p4-tab5","sd_mount":"/mnt","sd_mode":"vfat MS_RDONLY",
        "guest_disk":"/mnt/QUASDISK.DSK","guest_disk_open":"O_RDONLY",
        "flash":"FORBIDDEN_IN_CI","bootloader_included":False,
        "partition_table_included":False,
        "app_slot_verified":False,
        "real_tab5_boot_verified":False,
        "bsd_shell_verified":False
    }

def main():
    p=argparse.ArgumentParser()
    p.add_argument("--elf",required=True,type=Path)
    p.add_argument("--bin",required=True,type=Path)
    p.add_argument("--revision",required=True)
    p.add_argument("--output",required=True,type=Path)
    a=p.parse_args()
    data=inspect(a.elf,a.bin,a.revision)
    a.output.write_text(json.dumps(data,indent=2,sort_keys=True)+"\n",encoding="utf-8")
    print("R15_RISCV_ELF_AND_ESP_BIN_VERIFIED_NO_FLASH",
          data["elf"]["bytes"],data["bin"]["bytes"])
    print("R15_IMAGE_SHA256",data["bin"]["sha256"])

if __name__=="__main__":main()
