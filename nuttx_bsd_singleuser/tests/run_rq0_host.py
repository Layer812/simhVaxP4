#!/usr/bin/env python3
"""Build and run the RQ adapter against a SIMH ABI stub, no target modification."""
from pathlib import Path
import subprocess
import tempfile

ROOT=Path(__file__).resolve().parent.parent
with tempfile.TemporaryDirectory(prefix='rq0_nuttx_test_') as d:
    exe=Path(d)/'rq0_test'
    disk=Path(d)/'QUASDISK.DSK'
    command=['cc','-std=c11','-Wall','-Wextra','-Werror','-Wconversion',
             '-fsanitize=address,undefined','-fno-omit-frame-pointer','-O1','-g',
             '-I',str(ROOT/'tests/stubs'),'-I',str(ROOT/'src'),
             
             '-DBSD_RQ0_IMAGE_PATH="'+str(disk)+'"',
             str(ROOT/'src/bsd_rq0_nuttx.c'),
             str(ROOT/'src/bsd_ramcow.c'),
             str(ROOT/'tests/test_rq0_nuttx.c'),'-o',str(exe)]
    subprocess.run(command,check=True)
    subprocess.run([str(exe)],check=True)
