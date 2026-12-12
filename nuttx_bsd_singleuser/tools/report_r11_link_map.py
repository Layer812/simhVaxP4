"""R11 linker SRAM contributors, automatically called after normal CI build."""
from pathlib import Path
import re
p=Path("build/nuttx.map")
if not p.is_file():
    print("R11_LINKER_MAP_NOT_AVAILABLE")
    raise SystemExit(0)
data=p.read_text(errors="replace").splitlines()
print("R11_LINKER_MAP_TOP_LOW_SRAM_CONTRIBUTIONS")
pattern=re.compile(r"^\s+(\.[a-zA-Z_][\w.]*)\s+(0x[0-9a-fA-F]+)\s+(0x[0-9a-fA-F]+)\s+(\S.*)")
items=[]
for line in data:
    m=pattern.match(line)
    if not m: continue
    name,adr,nbytes,obj=m.groups()
    addr,size=int(adr,16),int(nbytes,16)
    if 0x4ff00000 <= addr <= 0x4ffb0000 and size > 0 and "LOAD" not in obj:
        items.append((size,name,obj[:140],addr))
for size,name,obj,addr in sorted(items,reverse=True)[:35]:
    print(f"R11_MEM 0x{addr:08x} {size:>9} {name:26s} {obj}")
print("R11_LINKER_MAP_LINES",len(data))
