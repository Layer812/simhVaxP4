from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
hdr=root.parent/"firmware/r80_fix28/full_project/third_party/simh_vax630_87eb"
assert (hdr/"sim_sock.h").is_file(), "R80 checkout needed"
with tempfile.TemporaryDirectory(prefix="simhbsd_r8_") as td:
  exe=Path(td)/"test"
  subprocess.run(["cc","-std=c11","-Wall","-Wextra","-Werror",
   "-DCONFIG_SIMHP4_NUTTX_VAX=1","-I"+str(hdr),
   str(root/"src/bsd_nuttx_sock_disabled.c"),
   str(root/"tests/test_sock_disabled.c"),"-o",str(exe)],check=True)
  subprocess.run([str(exe)],check=True)
print("PASS R8 no-network source ABI; not hardware boot")
