#!/usr/bin/env python3
"""Host pthread integration for actual POSIX/NuttX boot supervisor."""
from pathlib import Path
import subprocess
import tempfile

BASE=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory(prefix='simhp4_nuttx_supervisor_') as root:
    exe=Path(root)/'worker_test'
    src=BASE/'src'
    cmd=['cc','-std=c11','-Wall','-Wextra','-Werror','-Wconversion',
         '-pedantic','-O1','-g','-pthread','-fno-omit-frame-pointer',
         '-fsanitize=address,undefined','-I',str(BASE/'tests/stubs'),
         '-I',str(src),str(src/'bsd_guest_boot_worker.c'),
         str(src/'bsd_guest_session.c'),str(src/'bsd_vax_boot_port.c'),
         str(src/'simhp4_nuttx_singleuser.c'),
         str(src/'bsd_vax_keyboard_nuttx.c'),
         str(BASE/'tests/test_boot_worker.c'),'-o',str(exe)]
    subprocess.run(cmd,check=True)
    subprocess.run([str(exe)],check=True)
