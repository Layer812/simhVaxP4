"""R13 host-only exact-linker-pattern test and duplication/drift guards."""
from pathlib import Path
import importlib.util
mod=Path(__file__).resolve().parents[1]/"tools/prepare_r13_memory.py"
spec=importlib.util.spec_from_file_location("r13", mod)
m=importlib.util.module_from_spec(spec)
spec.loader.exec_module(m)

# Synthetic snippets are composed directly from required pinned linker
# anchors; the *real* SHA-pinned linker is checked in Actions apply().
s=".dram1.data :\n.ext_ram.bss (NOLOAD) :\n"
for old,new,count in m.REPLACEMENTS:
    s += old + "\n" * count if count==1 else (old+"\n")*count
try:
    m.patch_text(s)
except RuntimeError as e:
    # If compound anchors overlap, build a faithful nonoverlapping fixture.
    raise AssertionError("R13 replacement anchors overlap or drift: "+str(e))
else:
    pass
out=m.patch_text(s)
assert out.count("R13_NUTTX_BSD_MEMORY_SPLIT")==1
assert "*libapps_simhbsd.a:(.data .data.* .gnu.linkonce.d.*)" in out
assert "*libapps_simhbsd.a:(.bss .bss.* .gnu.linkonce.b.* COMMON)" in out
assert out.count("EXCLUDE_FILE(*libpython3.13.a *libapps_simhbsd.a) *(COMMON)")==2
try:
    m.patch_text(out)
    raise AssertionError("double linker patch allowed")
except RuntimeError:
    pass
try:
    m.patch_text(s.replace(".dram1.data :", ".dram2.data :"))
    raise AssertionError("missing high SRAM mapping accepted")
except RuntimeError:
    pass
print("PASS R13 isolate SIMH initialized data / external BSS pattern guard")
