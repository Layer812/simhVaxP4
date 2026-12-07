"""Host fixture: read-only mount and pinned upstream two-attempt guards."""
from pathlib import Path
import importlib.util
path=Path(__file__).resolve().parents[1]/"tools/prepare_r15_sd_readonly.py"
spec=importlib.util.spec_from_file_location("r15sd",path)
m=importlib.util.module_from_spec(spec)
spec.loader.exec_module(m)
src=("#include <sys/types.h>\n#ifdef CONFIG_MMCSD_SPI\n"
     + m.OLD + "\n" + m.OLD + "\n#endif\n")
out=m.patch_text(src)
assert src.count(m.OLD)==2 and out.count(m.NEW)==2
assert out.count(m.OLD)==0 and "#include <sys/mount.h>" in out
try:
    m.patch_text(out)
    raise AssertionError("repeat board patch allowed")
except ValueError: pass
try:
    m.patch_text(src.replace(m.OLD,"mount_nosuch()",1))
    raise AssertionError("missing second read-only mount detection")
except ValueError: pass
csrc = ("set(SRCS esp32p4_boot.c esp32p4_bringup.c)\n"
        "if(CONFIG_ESP32P4_TAB5_LCD)\n  list(APPEND SRCS display.c)\nendif()\n")
cpatch = m.patch_board_cmake(csrc)
assert cpatch.count("esp32p4_sd_power.c") == 1
assert cpatch.count("if(CONFIG_MMCSD_SPI)") == 1
try:
    m.patch_board_cmake(cpatch)
    raise AssertionError("repeated CMake source insert allowed")
except ValueError: pass
print("PASS R15 two-attempt SD read-only mount guard")
