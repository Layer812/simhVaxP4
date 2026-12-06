#!/usr/bin/env python3
"""Host-only native disk-session regression (no SD/COM/Flash access)."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parent.parent
with tempfile.TemporaryDirectory(prefix="nuttx_bsd_disk_runtime_") as temp:
    disk = Path(temp) / "QUASDISK.DSK"
    binary = Path(temp) / "test_disk_runtime"
    cmd = [
        "cc", "-std=c11", "-Wall", "-Wextra", "-Werror", "-Wconversion",
        "-pedantic", "-fsanitize=address,undefined", "-fno-omit-frame-pointer",
        "-O1", "-g", "-I", str(ROOT / "tests/stubs"),
        "-I", str(ROOT / "src"),
        f'-DBSD_RQ0_IMAGE_PATH="{disk}"',
        str(ROOT / "src/bsd_rq0_runtime.c"),
        str(ROOT / "tests/test_rq0_runtime.c"),
        "-o", str(binary),
    ]
    subprocess.run(cmd, check=True)
    subprocess.run([str(binary)], check=True)
