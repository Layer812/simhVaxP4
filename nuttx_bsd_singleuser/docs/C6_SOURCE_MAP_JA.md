# Pyxel NuttX C6 source map for MicroVAX II / 4.3BSD (2026-12-06)

This document is a **read-only source mapping** for the separate `nuttx_bsd_singleuser/` workstream. It does not modify or merge either pyxelM5 `main` or its in-flight NET development branches. Avoid inferring that all contributed samples are already integrated into a single production NuttX system.

Source: [Layer812/pyxelM5](https://github.com/Layer812/pyxelM5), `main` observed at commit `6ee3fc9f33deb48729bd4906956cc233b4541a5e` on 2026-12-06.

## Hardware-confirmed C6 reference (independent ESP-IDF RAM proof)

[esp32p4_c6_sdio](https://github.com/Layer812/pyxelM5/tree/6ee3fc9f33deb48729bd4906956cc233b4541a5e/contrib/nuttx/esp32p4_c6_sdio) includes the original R15 FIX4 files and an actual hardware log. Source: `src/r15_fix4/main/main.c` (Git blob `c2aa9ceb814e0f7fc2189e130f22b33df2ba6286`).

- C6 power: I2C expander 0x44; release GPIO15 high.
- Physical C6 SDIO is **slot 1**; pins CLK12 CMD13 D0=11 D1=10 D2=9 D3=8.
- CMD5 negotiation, CMD52 CCCR/4-bit setup, CMD53 DMA and the Hosted INIT/RPC path succeeded.
- On-device R15 FIX4 scan: **18 APs found, 8 records decoded**; this does not establish STA association or DHCP/IP, and **was not a native NuttX driver**.

Treat these as a reference for hardware behavior and protocol order, **not** source code that can be dropped into NuttX unchanged.

## NuttX / shared-host candidate references

[NET RUNTIME7 selected source](https://github.com/Layer812/pyxelM5/tree/6ee3fc9f33deb48729bd4906956cc233b4541a5e/contrib/nuttx/esp32p4_net_runtime7) is a separate, selected **out-of-tree** contribution; its build-only PASS is not the same as hardware NET acceptance. Relevant source:

| Path under contrib/nuttx/esp32p4_net_runtime7 | Git blob SHA-1 | Use |
|---|---|---|
| `c6/shared_host/pxc6_shared.c` | `6f54ce79f8925190f5f61a8d15329d3140bcb264` | Shared SDHOST locking, slot1 operations, bounded bounce buffer and scan wrapper |
| `c6/shared_host/pxsd_p4_host.h` | `8b734d55b7e6eae5d3a23a36ad44a86425917db2` | Slot0/slot1 locked transfer interface |
| `c6/portable/pxc6_board_api.h` | `70a3b89132377208cc843bc4371aaf29cc999d73` | Abstract scan, STA connect/disconnect and Ethernet-frame send/receive |
| `c6/net_r6/pxnet_netdev.c` | `4f612ca90825cbd7a1ff0c77843c3717e1f9fb31` | NuttX Ethernet lower-half **candidate**, queued frames and worker; not a confirmed full NIC |

The source says the shared host must **not reset the global controller** when slot1 is borrowed, must serialize with slot0 disk access, and must use the existing DMA bounce buffer rather than DMA into arbitrary guest/PSRAM pointers. Its pinned selected subset is **not complete**: it lacks the original NET overlay's host engine/board adapter/full Hosted RPC and STA implementation.

The observed RUNTIME6 HTTPS success uses an **independent lwIP NO_SYS** transport path (`live/pxlive.c`), not the proposed native NuttX lower-half; these are alternative integration paths, not concurrent owners of the C6 transport.

## Recommended integration sequence for a single-user 4.3BSD guest

1. **First guest shell without C6:** NuttX Core0 + existing hardware-proven SDMMC FIX10 (slot0 read-only), original `QUASDISK.DSK`, bounded RAM-only guest COW, SIMH KA630/RQ0 console and exact `BOOT/R5:2 DUA0\r`. This milestone does not depend on current NET branch updates.
2. **Enable C6 after shell PASS:** port the slot1 transport with a single shared SDHOST mutex, preserve slot0 disk timing, and verify C6 scan, STA/IP independently. Follow the actual candidate's lock order and board power requirements; avoid resetting slot0 during scan/reconnect.
3. **Expose Ethernet to the VAX guest deliberately:** native NuttX `netdev_lowerhalf_s` alone does **not** make BSD guest `qe0` functional. The SIMH XQ/DEQNA model must have an explicit frame bridge connected to the selected host Ethernet backend (RX/TX, MAC, interrupt semantics and filtering) while retaining the existing XQ/QBA interrupt corrections. One owner for the C6 link, not both independent lwIP and NuttX lower-half simultaneously.
4. **Only after packet acceptance:** BSD `qe0` TX/RX, address configuration, and actual guest ping/telnet on hardware. Do not report guest networking as a success on the basis of a host STA connection or an SSID scan.

## Non-negotiable coexistence rules

- **SD slot0 owns the clean disk image**: no overwrite, no automatic whole-card format, no guest writes to the original. RAM-COW is volatile and has a bounded capacity.
- **C6 slot1 must share the same host safely**, with controller locking, cache/DMA synchronization, and independent C6-only reset/power control. Do not simultaneously enable two competing C6 transport owners.
- The Pyxel NET branch is currently changing; this note pins observed Git objects as reference, not an instruction to pull unverified NET head or overwrite its source.
- Keep simhVaxP4 `main` and its known-good historical VAX builds untouched. All work here is under `work/nuttx-bsd-singleuser-20261206` and **NO FLASH / NO SD WRITE**.

**Status of this note:** repository paths, committed source content and device evidence inspected; design only, no native NuttX MicroVAX II compile, no C6 integration and no 4.3BSD shell acceptance in this new workstream.
