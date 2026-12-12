#!/usr/bin/env python3
"""Isolated, SHA-pinned NuttX Tab5 app registration. No flash/SD/COM access."""
from pathlib import Path
import argparse
import subprocess

NUTTX_SHA = "1eedefaeb0fd1b89a091c7f5b0860b4b624beb7b"
APPS_SHA = "5879808b8ee175d9a3e77954014c38aef8ee8019"
NEEDED = {
    "CONFIG_MM_KERNEL_HEAP":"y",
    "CONFIG_ARCH_SETJMP_H":"y",
    # R17 physical R16 boot: NXInit requires /etc/init.d/init.rc, absent
    # in our intentionally ROMFS-free image. Start native NSH directly.
    "CONFIG_INIT_ENTRYPOINT":'"nsh_main"',
    "CONFIG_SYSTEM_NXINIT":"n",
    "CONFIG_SYSTEM_NSH":"y",
    "CONFIG_NSH_CONSOLE":"y",
    # Pinned Tab5 native SPI3 SD wiring (NuttX upstream sdmmc_spi config).
    # Hardware writes are not enabled by the guest; the VFS mount is RO.
    "CONFIG_BOARD_LATE_INITIALIZE":"y",
    "CONFIG_ESPRESSIF_LDO":"y",
    "CONFIG_ESPRESSIF_SPI3":"y",
    "CONFIG_ESPRESSIF_SPI3_CLKPIN":"43",
    "CONFIG_ESPRESSIF_SPI3_CSPIN":"42",
    "CONFIG_ESPRESSIF_SPI3_MISOPIN":"39",
    "CONFIG_ESPRESSIF_SPI3_MOSIPIN":"44",
    "CONFIG_MMCSD":"y",
    "CONFIG_MMCSD_SPI":"y",
    "CONFIG_MMCSD_HAVE_CARDDETECT":"n",
    "CONFIG_MMCSD_HAVE_WRITEPROTECT":"n",
    "CONFIG_NSH_MMCSDSPIPORTNO":"3",
    "CONFIG_FS_FAT":"y",
    # A164 uses dedicated external I2C1, never the LCD I2C0 bus.
    "CONFIG_ESPRESSIF_I2C1":"y",
    "CONFIG_ESPRESSIF_I2C1_MASTER_MODE":"y",
    "CONFIG_ESPRESSIF_I2C1_SDAPIN":"0",
    "CONFIG_ESPRESSIF_I2C1_SCLPIN":"1",
    "CONFIG_I2C_DRIVER":"y",
    # R22: upstream ST7123 RGB565 framebuffer, USB remains console.
    "CONFIG_ESPRESSIF_MIPI_DSI":"y",
    "CONFIG_ESP32P4_TAB5_LCD_POWER":"y",
    "CONFIG_ESP32P4_TAB5_MIPI_DSI":"y",
    "CONFIG_ESP32P4_TAB5_LCD":"y",
    "CONFIG_ESP32P4_TAB5_LCD_ST7123":"y",
    "CONFIG_ESP32P4_TAB5_LCD_APO_TEST":"n",

    "CONFIG_ESPRESSIF_SPIRAM":"y",
    "CONFIG_ESPRESSIF_SPIRAM_USER_HEAP":"y",
    "CONFIG_ESPRESSIF_SPIRAM_ALLOW_BSS_SEG_EXTERNAL_MEMORY":"y",
    "CONFIG_EXAMPLES_SIMHP4_BSD":"y",
    "CONFIG_EXAMPLES_SIMHP4_BSD_PROGNAME":'"simhbsd"',
    "CONFIG_EXAMPLES_SIMHP4_BSD_PRIORITY":"100",
    "CONFIG_EXAMPLES_SIMHP4_BSD_STACKSIZE":"32768",
}
def prepare(repo, nuttx, apps):
    repo, nuttx, apps = [Path(x).resolve() for x in (repo,nuttx,apps)]
    if len({repo,nuttx,apps}) != 3:
        raise RuntimeError("R7 build requires three separate checkouts")
    for path,sha in ((nuttx,NUTTX_SHA),(apps,APPS_SHA)):
        actual = subprocess.check_output(["git","-C",str(path),"rev-parse","HEAD"],text=True).strip()
        if actual != sha:
            raise RuntimeError("R7 pinned Git revision mismatch: " + str(path))
    app = repo/"nuttx_bsd_singleuser/nuttx_app"
    base = nuttx/"boards/risc-v/esp32p4/esp32p4-tab5/configs/nsh/defconfig"
    out = base.parent.parent/"bsd_singleuser/defconfig"
    external = apps/"external"
    if not (app/"CMakeLists.txt").is_file() or not (app/"Kconfig").is_file():
        raise FileNotFoundError("R5 NuttX app missing")
    if not base.is_file():
        raise FileNotFoundError("pinned Tab5 base defconfig missing")
    if out.exists() or external.exists():
        raise FileExistsError("refuse to overwrite NuttX board/apps external")
    lines = base.read_text(encoding="utf-8").splitlines()
    for key,value in NEEDED.items():
        lines = [line for line in lines if not line.startswith(key+"=")
                 and line.strip()!="# "+key+" is not set"]
        if value == "n":
            lines.append("# "+key+" is not set")
        else:
            lines.append(key+"="+value)
    # The stock NSH board selects a ROMFS payload that is not supplied by
    # this isolated first-shell build, leaving romfs_img unresolved.
    # Keep the general filesystem driver available; only remove the
    # default /etc ROMFS startup image (not the read-only BSD SD disk).
    lines = [line for line in lines if not line.startswith("CONFIG_ETC_ROMFS=")
             and line.strip() != "# CONFIG_ETC_ROMFS is not set"]
    lines.append("# CONFIG_ETC_ROMFS is not set")
    out.parent.mkdir(parents=True)
    out.write_text("\n".join(lines)+"\n", encoding="utf-8")
    external.mkdir()
    (external/"simhbsd").symlink_to(app,target_is_directory=True)
    (external/"CMakeLists.txt").write_text(
        "nuttx_add_subdirectory()\n"
        'nuttx_generate_kconfig(MENUDESC "External applications")\n')
    print("R7_ISOLATED_APP_REGISTERED",out)
    print("NO_FLASH_NO_SD_WRITE")

def main():
    p=argparse.ArgumentParser()
    p.add_argument("--repo",type=Path,required=True)
    p.add_argument("--nuttx",type=Path,required=True)
    p.add_argument("--apps",type=Path,required=True)
    a=p.parse_args()
    prepare(a.repo,a.nuttx,a.apps)
if __name__=="__main__":
    main()
