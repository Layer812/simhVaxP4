"""Host-only CMake configure regression for independent NuttX application.
No NuttX toolchain and no flash/SD. A fake nuttx_add_application checks sources.
"""
from pathlib import Path
import tempfile
import subprocess
import shutil

source = Path(__file__).resolve().parents[1] / 'nuttx_app' / 'CMakeLists.txt'
assert 'SIMHP4_NUTTX_REPO_DIR' in source.read_text()
with tempfile.TemporaryDirectory() as td:
    d = Path(td)
    # Fake only the exact HAL include topology used by pinned NuttX CMake.
    hal = d / 'build/arch/risc-v/src/common/espressif/esp-hal-3rdparty/components'
    for sub in ('esp_psram/include/esp_psram.h',
                'esp_psram/include/esp_private/esp_psram_extram.h',
                'esp_common/include/esp_err.h'):
        p = hal / sub
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_text('/* R9 host-only path fixture */\n')
    root = d / 'repo'
    app = root / 'nuttx_bsd_singleuser' / 'nuttx_app'
    app.mkdir(parents=True)
    shutil.copyfile(source, app / 'CMakeLists.txt')
    mem = root / 'nuttx_bsd_singleuser' / 'src'
    mem.mkdir()
    (mem / 'bsd_board_psram.h').write_text('/*fixture*/\n')
    main = app / 'simhbsd_main.c'
    main.write_text('int main(void){return 0;}\n')
    scp = root / 'firmware/r80_fix28/full_project/third_party/simh_vax630_87eb/scp.c'
    scp.parent.mkdir(parents=True)
    scp.write_text('int main(void){return 1;}\n')
    pre = root / 'firmware/r80_fix28/full_project/components/simh_pdp7_probe/simhp4_vax630_esp_preinclude.h'
    pre.parent.mkdir(parents=True)
    pre.write_text('/*fixture*/\n')
    stage = d/'stage'
    stage.mkdir()
    (stage/'rq_nuttx.c').write_text('/*fixture*/\n')
    (stage/'NUTTX_VAX_SOURCE_CLOSURE.cmake').write_text(
        'set(SIMHP4_NUTTX_VAX_SOURCES "'+str(scp)+'" "'+str(stage/'rq_nuttx.c')+'")\n'
        'set(SIMHP4_NUTTX_VAX_INCLUDE_DIRS "'+str(stage)+'")\n')
    top = d/'CMakeLists.txt'
    top.write_text('''cmake_minimum_required(VERSION 3.16)
project(simhbsd_gate C)
set(NUTTX_BINARY_DIR ${CMAKE_BINARY_DIR})
set(CONFIG_EXAMPLES_SIMHP4_BSD ON)
set(CONFIG_BUILD_FLAT ON)
set(CONFIG_MM_KERNEL_HEAP ON)
set(CONFIG_ESPRESSIF_SPIRAM ON)
set(CONFIG_ESPRESSIF_SPIRAM_USER_HEAP ON)
set(CONFIG_EXAMPLES_SIMHP4_BSD_PROGNAME simhbsd)
set(CONFIG_EXAMPLES_SIMHP4_BSD_STACKSIZE 32768)
set(CONFIG_EXAMPLES_SIMHP4_BSD_PRIORITY 100)
function(nuttx_add_application)
  cmake_parse_arguments(A "" "NAME;STACKSIZE;PRIORITY;MODULE"
    "SRCS;INCLUDE_DIRECTORIES;DEFINITIONS;COMPILE_FLAGS" ${ARGN})
  if(NOT A_NAME STREQUAL "simhbsd")
    message(FATAL_ERROR "app name changed")
  endif()
  list(GET A_SRCS 0 first)
  if(NOT first MATCHES "simhbsd_main.c$")
    message(FATAL_ERROR "main must be first")
  endif()
  if(NOT "${_simhbsd_psram_include}" IN_LIST A_INCLUDE_DIRECTORIES OR
     NOT "${_simhbsd_espcommon_include}" IN_LIST A_INCLUDE_DIRECTORIES)
    message(FATAL_ERROR "Missing pinned ESP HAL app include directories")
  endif()
  list(LENGTH A_SRCS n)
  if(NOT n EQUAL 19)
    message(FATAL_ERROR "expected two dummy SIMH and 17 app C sources: ${n}")
  endif()
  if(NOT "VM_VAX" IN_LIST A_DEFINITIONS OR
     NOT "CONFIG_SIMHP4_NUTTX_VAX=1" IN_LIST A_DEFINITIONS)
    message(FATAL_ERROR "VAX source compile definitions missing")
  endif()
  if(NOT "-include" IN_LIST A_COMPILE_FLAGS)
    message(FATAL_ERROR "RISC-V SIMH preinclude missing")
  endif()
  get_source_file_property(scp_def "${_simhbsd_scp}" COMPILE_DEFINITIONS)
  if(NOT "cmd_time=simhp4_scp_cmd_time" IN_LIST scp_def)
    message(FATAL_ERROR "SCP cmd_time collides with NuttX NSH cmd_time")
  endif()
  if(NOT "system=simhp4_nuttx_system_disabled" IN_LIST scp_def)
    message(FATAL_ERROR "SCP host system() escape must be disabled")
  endif()
  if(NOT "main=simhp4_scp_host_main" IN_LIST scp_def)
    message(FATAL_ERROR "SIMH scp.c entry name would collide with NuttX")
  endif()
  get_source_file_property(rq_def "${SIMHP4_NUTTX_STAGE_DIR}/rq_nuttx.c" COMPILE_DEFINITIONS)
  if(NOT "RQ_NUMCT=1" IN_LIST rq_def)
    message(FATAL_ERROR "RQ single-controller setting missing")
  endif()
endfunction()
add_subdirectory(repo/nuttx_bsd_singleuser/nuttx_app)
''')
    cmd = ['cmake','-S',str(d),'-B',str(d/'build'),
           '-DSIMHP4_NUTTX_REPO_DIR='+str(root),'-DSIMHP4_NUTTX_STAGE_DIR='+str(stage)]
    proc = subprocess.run(cmd, capture_output=True,text=True)
    assert proc.returncode == 0, proc.stdout+'\n'+proc.stderr
    print('PASS NuttX app CMake gate: main first, RQ_NUMCT, VM_VAX, scp main alias, source closure and RISC-V preinclude')
