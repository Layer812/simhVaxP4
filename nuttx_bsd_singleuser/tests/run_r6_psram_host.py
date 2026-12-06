#!/usr/bin/env python3
"""R6 PSRAM board adapter host check; never builds/flashes hardware."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory(prefix="simhbsd_r6_host_") as out:
    command = [
        "cc", "-std=c11", "-Wall", "-Wextra", "-Werror", "-Wconversion",
        "-pedantic", "-fsanitize=address,undefined", "-fno-omit-frame-pointer",
        "-DCONFIG_ARCH_CHIP_ESP32P4=1", "-DCONFIG_BUILD_FLAT=1",
        "-DCONFIG_ESPRESSIF_SPIRAM=1", "-DCONFIG_ESPRESSIF_SPIRAM_USER_HEAP=1",
        "-DCONFIG_MM_KERNEL_HEAP=1",
        "-I" + str(root / "tests/stubs"), "-I" + str(root / "src"),
        str(root / "src/bsd_board_psram_nuttx.c"),
        str(root / "tests/test_board_psram_nuttx.c"), "-o", out + "/test",
    ]
    subprocess.run(command, check=True)
    subprocess.run([out + "/test"], check=True)
    # Wrong heap configuration MUST fail at compilation, not fall back to malloc.
    command = [x for x in command if x != "-DCONFIG_MM_KERNEL_HEAP=1"]
    command[-1] = out + "/invalid"
    invalid = subprocess.run(command, capture_output=True, text=True)
    assert invalid.returncode != 0
    assert "PSRAM-only user heap" in invalid.stderr
print("PASS R6 host psram guard (mocked ESP map, no NuttX cross-build)")
