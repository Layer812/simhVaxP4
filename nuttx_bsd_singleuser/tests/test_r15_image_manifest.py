"""R15 artifact guard: success on both known signatures, fail on wrong CPU."""
from pathlib import Path
import importlib.util, tempfile
x=Path(__file__).resolve().parents[1]/"tools/make_r15_image_manifest.py"
spec=importlib.util.spec_from_file_location("r15manifest",x)
m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
with tempfile.TemporaryDirectory() as td:
    d=Path(td);e=d/"nuttx";b=d/"nuttx.bin"
    elf=bytearray(1024);elf[:6]=b"\x7fELF\x01\x01";elf[18:20]=(243).to_bytes(2,"little")
    bin=bytearray(1024);bin[:2]=b"\xe9\x05"
    e.write_bytes(elf);b.write_bytes(bin)
    a=m.inspect(e,b,"a"*40)
    assert a["sd_mode"]=="vfat MS_RDONLY" and not a["app_slot_verified"]
    elf[18:20]=(62).to_bytes(2,"little");e.write_bytes(elf)
    try: m.inspect(e,b,"a"*40);raise AssertionError("non-RISC-V image passed")
    except ValueError:pass
    e.write_bytes(b"NOT_ELF")
    try:m.inspect(e,b,"a"*40);raise AssertionError("wrong ELF magic passed")
    except ValueError:pass
print("PASS R15 ELF+BIN no-flash manifest guard")
