from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
hdr=root.parent/"firmware/r80_fix28/full_project/third_party/simh_vax630_87eb"
assert (hdr/"r71_guestnet.h").is_file()
with tempfile.TemporaryDirectory(prefix="simhbsd_r11_") as td:
    exe=Path(td)/"test"
    subprocess.run(["cc","-std=c11","-Wall","-Wextra","-Werror",
      "-DCONFIG_SIMHP4_NUTTX_VAX=1","-I"+str(hdr),
      str(root/"src/bsd_nuttx_guestnet_disabled.c"),
      str(root/"tests/test_guestnet_disabled.c"),"-o",str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
print("PASS R11 exact R80 network adapter ABI host fixture; no NuttX link claim")
