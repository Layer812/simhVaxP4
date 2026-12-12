from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory(prefix="r12_spawn_") as tmp:
    exe=Path(tmp)/"test"
    subprocess.run(["cc","-std=c11","-Wall","-Wextra","-Werror",
        "-DCONFIG_SIMHP4_NUTTX_VAX=1",
        str(root/"src/bsd_nuttx_spawn_disabled.c"),
        str(root/"tests/test_spawn_disabled.c"),"-o",str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
print("PASS R12 SCP system() disabled (not a guest shell change)")
