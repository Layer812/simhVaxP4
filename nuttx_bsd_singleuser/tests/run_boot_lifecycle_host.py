#!/usr/bin/env python3
"""Real file+COW+startup FSM host integration. No device/Flash/SD access."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'src'
SIMH = ROOT / 'tests' / 'stubs'
with tempfile.TemporaryDirectory(prefix='simhp4_su_integrated_') as temp:
    disk = Path(temp) / 'QUASDISK.DSK'
    exe = Path(temp) / 'singleuser_test'
    command = ['cc', '-std=c11', '-O1', '-g', '-Wall', '-Wextra', '-Werror',
               '-Wconversion', '-pedantic', '-fno-omit-frame-pointer',
               '-fsanitize=address,undefined',
               '-I', str(SIMH), '-I', str(SOURCE),
               '-DBSD_RQ0_IMAGE_PATH="'+str(disk)+'"',
               *map(str, [SOURCE/'bsd_guest_session.c',
                          SOURCE/'bsd_vax_boot_port.c',
                          SOURCE/'simhp4_nuttx_singleuser.c',
                          SOURCE/'bsd_rq0_runtime.c',
                          SOURCE/'bsd_rq0_nuttx.c',
                          SOURCE/'bsd_ramcow.c',
                          ROOT/'tests/test_guest_session.c']),
               '-o', str(exe)]
    subprocess.run(command,check=True)
    subprocess.run([str(exe)],check=True)
