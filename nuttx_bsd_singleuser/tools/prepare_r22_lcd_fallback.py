#!/usr/bin/env python3
"""Keep SD startup even if optional display power/host init fails."""
import argparse
from pathlib import Path
from prepare_r15_sd_readonly import SCRIPT, NEW
def patch(text):
    start=text.index("#ifdef CONFIG_ESP32P4_TAB5_IOEXPANDER",text.index("int esp_bringup(void)"))
    end=text.index("#if defined(CONFIG_ESPRESSIF_SPI) && defined(CONFIG_MMCSD_SPI)",start)
    block=text[start:end]
    if block.count("return ret;")!=4 or text.count(NEW)!=2:
        raise ValueError("R22 board bringup/readonly anchor mismatch")
    return text[:start]+block.replace("return ret;","goto r22_sd_continue;")+"r22_sd_continue:\n  ;\n"+text[end:]
if __name__=="__main__":
    p=argparse.ArgumentParser();p.add_argument("--nuttx",type=Path,required=True)
    f=p.parse_args().nuttx/SCRIPT
    f.write_text(patch(f.read_text()))
    print("R22_OPTIONAL_LCD_SD_FALLBACK_PASS")
