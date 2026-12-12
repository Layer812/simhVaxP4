"""Host-checked R5 board ABI, NuttX app CMake and external VAX guest RAM.
No NuttX build, no SD, no serial or flash use.
"""
from pathlib import Path
import subprocess
import tempfile
import sys
here = Path(__file__).resolve().parent
root = here.parent
subprocess.run([sys.executable, str(here / 'test_nuttx_cmake.py')], check=True)
with tempfile.TemporaryDirectory(prefix='simhbsd_r5_host_') as td:
    common=['cc','-std=c11','-Wall','-Wextra','-Werror','-Wconversion','-pedantic',
            '-fno-omit-frame-pointer','-fsanitize=address,undefined','-I'+str(root/'src')]
    exe=Path(td)/'memory_test'
    subprocess.run(common+[str(root/'src/bsd_vax_guest_ram.c'),
                           str(here/'test_guest_ram.c'),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
    # NuttX applies the main alias to the first TU only.
    app_obj=Path(td)/'simhbsd_main.o'
    subprocess.run(common+['-I'+str(here/'stubs'), '-Dmain=simhbsd_main', '-c',
                  str(root/'nuttx_app/simhbsd_main.c'),'-o',str(app_obj)],check=True)
    exe=Path(td)/'app_test'
    subprocess.run(common+['-I'+str(here/'stubs'), str(app_obj),
               str(root/'src/bsd_vax_guest_ram.c'),str(here/'test_nuttx_main.c'),
               '-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
print('PASS R5 three host checks (not NuttX native cross-build)')
