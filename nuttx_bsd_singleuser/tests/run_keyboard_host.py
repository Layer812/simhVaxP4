#!/usr/bin/env python3
"""Compile the native NuttX POSIX FIFO core, with no FreeRTOS dependency."""
from pathlib import Path
import subprocess
import tempfile
ROOT=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory(prefix='simhp4_nuttx_kbd_') as folder:
    exe=Path(folder)/'kbd_test'
    cmd=['cc','-std=c11','-Wall','-Wextra','-Werror','-Wconversion',
         '-pedantic','-fsanitize=address,undefined','-pthread','-O1','-g',
         '-I',str(ROOT/'src'),str(ROOT/'src/bsd_vax_keyboard_nuttx.c'),
         str(ROOT/'tests/test_keyboard_nuttx.c'),'-o',str(exe)]
    subprocess.run(cmd,check=True)
    subprocess.run([str(exe)],check=True)
