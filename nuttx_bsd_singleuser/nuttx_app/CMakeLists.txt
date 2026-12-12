# SPDX-License-Identifier: MIT
# External NuttX app. Must be registered in an ISOLATED NuttX apps workspace.
if(CONFIG_EXAMPLES_SIMHP4_BSD)
  if(NOT CONFIG_BUILD_FLAT)
    message(FATAL_ERROR "SIMHP4 BSD needs NuttX flat build for in-process SIMH guest")
  endif()
  # NuttX esp_allocateheap.c maps only PSRAM into the flat user heap
  # when these options are enabled; kernel heap remains internal.
  if(NOT CONFIG_MM_KERNEL_HEAP OR NOT CONFIG_ESPRESSIF_SPIRAM OR
     NOT CONFIG_ESPRESSIF_SPIRAM_USER_HEAP)
    message(FATAL_ERROR "SIMHP4 BSD requires NuttX PSRAM-only user heap (MM_KERNEL_HEAP + ESPRESSIF_SPIRAM + ESPRESSIF_SPIRAM_USER_HEAP)")
  endif()
  if(NOT DEFINED SIMHP4_NUTTX_STAGE_DIR OR
     NOT EXISTS "${SIMHP4_NUTTX_STAGE_DIR}/NUTTX_VAX_SOURCE_CLOSURE.cmake")
    message(FATAL_ERROR "Run SHA-pinned stage_native_vax.py; supply SIMHP4_NUTTX_STAGE_DIR")
  endif()
  if(NOT DEFINED SIMHP4_NUTTX_REPO_DIR OR NOT EXISTS
     "${SIMHP4_NUTTX_REPO_DIR}/nuttx_bsd_singleuser/src/bsd_board_psram.h")
    message(FATAL_ERROR "Set SIMHP4_NUTTX_REPO_DIR to the separate simhVaxP4 checkout")
  endif()
  include("${SIMHP4_NUTTX_STAGE_DIR}/NUTTX_VAX_SOURCE_CLOSURE.cmake")
  set(_simhbsd_port_root "${SIMHP4_NUTTX_REPO_DIR}/nuttx_bsd_singleuser/src")
  set(_simhbsd_sources
    "${SIMHP4_NUTTX_REPO_DIR}/nuttx_bsd_singleuser/nuttx_app/simhbsd_main.c" # main first
    ${SIMHP4_NUTTX_VAX_SOURCES}
    "${_simhbsd_port_root}/bsd_ramcow.c"
    "${_simhbsd_port_root}/bsd_rq0_nuttx.c"
    "${_simhbsd_port_root}/bsd_rq0_runtime.c"
    "${_simhbsd_port_root}/bsd_guest_session.c"
    "${_simhbsd_port_root}/bsd_guest_boot_worker.c"
    "${_simhbsd_port_root}/bsd_vax_boot_port.c"
    "${_simhbsd_port_root}/bsd_vax_keyboard_nuttx.c"
    "${_simhbsd_port_root}/simhp4_nuttx_singleuser.c"
    "${_simhbsd_port_root}/bsd_singleuser_boot.c"
    "${_simhbsd_port_root}/bsd_vax_monotonic.c"
    "${_simhbsd_port_root}/bsd_vax_guest_ram.c"
    "${_simhbsd_port_root}/bsd_board_psram_nuttx.c"
    "${_simhbsd_port_root}/bsd_nuttx_guestnet_disabled.c"
    "${_simhbsd_port_root}/bsd_nuttx_spawn_disabled.c"
    "${_simhbsd_port_root}/bsd_lcd_terminal.c"
    "${_simhbsd_port_root}/bsd_a164_keyboard.c"
  )
  # R26 opt-in USB experiment, actual pinned TinyUSB sources, not stub HID.
  set(_simhbsd_usb_defs "")
  set(_simhbsd_usb_inc "")
  if(DEFINED SIMHP4_TINYUSB_DIR)
    set(_tiny "${SIMHP4_TINYUSB_DIR}/src")
    foreach(_tu tusb.c common/tusb_fifo.c host/usbh.c host/hub.c
       class/hid/hid_host.c portable/synopsys/dwc2/dwc2_common.c
       portable/synopsys/dwc2/hcd_dwc2.c)
      if(NOT EXISTS "${_tiny}/${_tu}")
        message(FATAL_ERROR "R26 TinyUSB source missing: ${_tu}")
      endif()
      list(APPEND _simhbsd_sources "${_tiny}/${_tu}")
    endforeach()
    list(APPEND _simhbsd_sources "${_simhbsd_port_root}/bsd_usb_keyboard.c")
    set(_simhbsd_usb_defs SIMHP4_USB_HOST=1)
    set(_simhbsd_usb_inc "${_tiny}")
  endif()
  # Original R80 compiles its RQ controller as a SINGLE controller.
  set_source_files_properties("${SIMHP4_NUTTX_STAGE_DIR}/rq_nuttx.c"
    PROPERTIES COMPILE_DEFINITIONS "RQ_NUMCT=1")
  # scp.c is the library command interpreter AND contains its own host main().
  # Change that TU's entrypoint name only; run_cmd and all events remain real.
  set(_simhbsd_scp "${SIMHP4_NUTTX_REPO_DIR}/firmware/r80_fix28/full_project/third_party/simh_vax630_87eb/scp.c")
  if(NOT EXISTS "${_simhbsd_scp}")
    message(FATAL_ERROR "R80 SIMH scp.c not found in pinned repo")
  endif()
  set_source_files_properties("${_simhbsd_scp}"
    PROPERTIES COMPILE_DEFINITIONS "main=simhp4_scp_host_main;system=simhp4_nuttx_system_disabled;cmd_time=simhp4_scp_cmd_time")
  set(_simhbsd_preinclude "${SIMHP4_NUTTX_REPO_DIR}/firmware/r80_fix28/full_project/components/simh_pdp7_probe/simhp4_vax630_esp_preinclude.h")
  if(NOT EXISTS "${_simhbsd_preinclude}")
    message(FATAL_ERROR "R80 RISC-V/SIMH namespace preinclude missing")
  endif()
  # R9: NuttX builds a pinned esp-hal-3rdparty under the BINARY tree.
  # The arch target sees these HAL headers, but external apps do not inherit
  # them automatically. Never substitute an ESP-IDF installation's headers.
  set(_simhbsd_hal_components
    "${NUTTX_BINARY_DIR}/arch/risc-v/src/common/espressif/esp-hal-3rdparty/components")
  set(_simhbsd_psram_include "${_simhbsd_hal_components}/esp_psram/include")
  set(_simhbsd_espcommon_include "${_simhbsd_hal_components}/esp_common/include")
  if(NOT EXISTS "${_simhbsd_psram_include}/esp_psram.h" OR
     NOT EXISTS "${_simhbsd_psram_include}/esp_private/esp_psram_extram.h" OR
     NOT EXISTS "${_simhbsd_espcommon_include}/esp_err.h")
    message(FATAL_ERROR
      "R9 requires pinned NuttX Espressif HAL PSRAM headers in isolated build tree")
  endif()
  nuttx_add_application(
    NAME ${CONFIG_EXAMPLES_SIMHP4_BSD_PROGNAME}
    SRCS ${_simhbsd_sources}
    STACKSIZE ${CONFIG_EXAMPLES_SIMHP4_BSD_STACKSIZE}
    PRIORITY ${CONFIG_EXAMPLES_SIMHP4_BSD_PRIORITY}
    MODULE ${CONFIG_EXAMPLES_SIMHP4_BSD}
    INCLUDE_DIRECTORIES ${SIMHP4_NUTTX_VAX_INCLUDE_DIRS} "${_simhbsd_port_root}"
      "${_simhbsd_psram_include}" "${_simhbsd_espcommon_include}" ${_simhbsd_usb_inc}
    COMPILE_FLAGS -include "${_simhbsd_preinclude}"
    DEFINITIONS VM_VAX VAX_630 USE_INT64 USE_ADDR64 USE_SIM_CARD=1
                USE_SIM_IMD=1 CONFIG_SIMHP4_NUTTX_VAX=1 ${_simhbsd_usb_defs})
endif()
