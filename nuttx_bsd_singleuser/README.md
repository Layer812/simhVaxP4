# NuttX × SIMH MicroVAX II × 4.3BSD Quasijarus — Single-user edition

**Independent development island — no changes to either Pyxel main or NET development branch.**

The product target is **M5Stack Tab5 / ESP32-P4**, with NuttX on Core0 and a reduced SIMH KA630/MicroVAX II, initially booting 4.3BSD Quasijarus **only in single-user mode**. Hardware drivers from Pyxel NuttX are reused by **interfaces**, not copied into or rewritten in the currently changing Pyxel workspaces.

## Starting point: a new SD card and a clean guest disk

The original historical R80 source names and identifies an image:

- `QUASDISK.DSK` / `QUASWORK.DSK`: **622,932,480 bytes** (RA82 class, 1,216,665 512-byte sectors)
- Historical R80 R5 verified SHA-256: `7b925c21dac0c166341b57a63d08c6ab564185d9d7af8b74443c35c63b5421db`
- Authoritative clean upstream distribution: [narukeh/4.3BSD-Quasijarus](https://github.com/narukeh/4.3BSD-Quasijarus). **Disk data is not redistributed in this repository.**

Run [`tools/prepare_new_sd.py`](tools/prepare_new_sd.py) on a PC to download or locally extract the upstream `quasdisk.dsk.xz`, and SHA-verify the extracted image. It prepares a **new local staging folder** with `QUASDISK.DSK`. It does **not** format an SD card, overwrite an existing file, or write to an SD card. The new card should be **FAT32**, and the user will choose its target later. The image is a pristine installed Quasijarus disk, **not** a fresh compile/install from tape.

The historical SHA is a fail-closed check. If the currently published upstream image differs, the script refuses it rather than silently substituting a different image; investigate provenance before changing this pinned expectation.

```bat
py -3 tools\prepare_new_sd.py --download --output-dir F:\build\tmp\NUTTX_BSD_NEW_SD
```

Or use an already downloaded `.dsk.xz`:

```bat
py -3 tools\prepare_new_sd.py --source F:\build\tmp\quasdisk.dsk.xz --output-dir F:\build\tmp\NUTTX_BSD_NEW_SD
```

**When explicitly preparing the new card**, copy only `QUASDISK.DSK` to the new FAT32 SD root. Do not run a disk formatter against the VAX image, or write that image directly over the SD partition table. Old SD/DSK contents remain untouched.

## First-run layout and boot contract

| Layer | Owned by | Initial policy |
|---|---|---|
| ESP32-P4 Core0 | NuttX | VAX execution, SD reads, guest TTY/input, management |
| ESP32-P4 Core1 | unused initially; optional CPU-only offload later | No SDHOST ownership; retain Core0/NuttX device control |
| SD slot 0 | known-good Pyxel NuttX SDMMC FIX10 interface | Read-only `/mnt/QUASDISK.DSK` |
| RQ0 guest drive | ported SIMH RA82/MSCP | Core0 NuttX disk worker + bounded RAM-COW; base reads from pristine file |
| Guest writes | [`src/bsd_ramcow.c`](src/bsd_ramcow.c) | Bounded RAM-only sector COW; never write to the original file |
| KA630 ROM console | [`src/bsd_singleuser_boot.c`](src/bsd_singleuser_boot.c) | One-shot `BOOT/R5:2 DUA0\r` after ROM 5→4→3→8 |
| Guest | 4.3BSD Quasijarus | Single-user root shell (`#`), no auto transition to multi-user |
| Wi-Fi / ESP32-C6 | Pyxel NET integration | Later; not required for local shell, no dependency on current NET work |

The default RAM-COW budget **proposal** is **8 MiB** = 16,384 distinct 512-byte dirty sectors, plus ~256 KiB for a 32,768-slot mapping table. The portable COW core itself allocates no memory; the future NuttX host chooses PSRAM and lifetime/locking. COW changes are **lost on device reboot**. This is intended for a first shell milestone only; retaining BSD changes will require a separately verified writable NuttX SD path, or an explicitly designed persistent journal, before enabling save.

The inherited R80 implementation needs SD writes to a pre-copied `QUASWORK.DSK`; **do not directly reuse that assumption** in a NuttX SDMMC environment currently qualified only for read-only access.

## Source authority and integration boundaries

- Existing SIMH/VAX code and single-user ROM command: [Layer812/simhVaxP4 R80 development source](../firmware/r80_fix28/full_project/project/main/v13_main.cpp). It already injects the 15-byte `BOOT/R5:2 DUA0` after ROM diagnostic sequence, but uses ESP-IDF/FreeRTOS. The new pure-C command helper preserves those exact 15 bytes.
- Native NuttX SDMMC hardware-pass source: [pyxelM5 SDMMC FIX10](https://github.com/Layer812/pyxelM5/tree/main/contrib/nuttx/esp32p4_sdmmc/src/native_r1_fix10/SDMMC_SOURCE). **FIX11 is not equivalent to FIX10 hardware success**.
- NuttX LCD/touch hardware-pass reference: [pyxelM5 ST7123 LCD AUTO R2](https://github.com/Layer812/pyxelM5/tree/main/contrib/nuttx/esp32p4_tab5_lcd_auto).
- C6/SDIO raw hardware reference: [pyxelM5 C6 R15 FIX4](https://github.com/Layer812/pyxelM5/tree/main/contrib/nuttx/esp32p4_c6_sdio). It is an isolated RAM-only proof, **not** evidence of a complete NuttX Wi-Fi netdev.
- Pyxel NET source snapshot: [pyxelM5 NET RUNTIME7](https://github.com/Layer812/pyxelM5/tree/main/contrib/nuttx/esp32p4_net_runtime7). Its NuttX lower-half is a **candidate**, not necessarily the actual working HTTPS path; neither current Pyxel main nor active NET work is modified here.

**C6 provenance and isolation:** the exact hardware-confirmed Pyxel C6 R15 FIX4 reference, NuttX shared-SDHOST candidate, NET lower-half candidate and guest `qe0` frame-bridge obligations are mapped in [C6 source map / Japanese development notes](docs/C6_SOURCE_MAP_JA.md). This design intentionally does not modify Pyxel `main` or its in-flight NET branches.

**Disk core ownership:** [NuttX/Core0 design and future Core1 criteria](docs/DISK_CORE_POLICY_JA.md). SDHOST and C6 slot sharing remain under NuttX's exclusive lock; disk caching and RAM-COW are OS-managed; Core1 is not reserved for SD I/O unless a real CPU-bound benefit emerges. The COW now skips SD reads for dirty sectors and batches contiguous clean sectors. This source-only improvement is not yet rerun on native NuttX hardware.

## RQ0/MSCP NuttX bridge — R1 source added (2026-12-06)

The real inherited R80 RQ source was inspected for all disk-context-dependent calls, **not just read/write**. An isolated NuttX ABI adapter and SHA-pinned RQ source stage tool are now committed:

- [RQ0 bridge implementation / Japanese integration instructions](docs/RQ0_BRIDGE_JA.md)
- [Host readonly file + RAM-COW + SIMH callback adapter](src/bsd_rq0_nuttx.c) and [header](src/bsd_rq0_nuttx.h)
- [Strict stage tool for pinned R80 RQ/MSCP source](tools/stage_rq_nuttx.py)
- [Host shim/COW test runner](tests/run_rq0_host.py) and [source stage guard test](tests/test_stage_rq_nuttx.py)

The adapter binds RQ0 exclusively to **O_RDONLY /mnt/QUASDISK.DSK**, verifies the historical 622,932,480-byte image size, routes guest writes to bounded RAM-COW, and calls the original RQ completion callback once on the same Core0 SIMH thread. Source staging also routes attach/detach, availability, reset, unload and error/clear-error paths so they cannot dereference a missing standard SIMH `disk_ctx`. Other UNITs retain standard SIMH operations. The original R80 source is never overwritten.

**Host tests PASS:** sparse 623 MB test image, real `pread` / O_RDONLY / COW read-write, one callback on success and on error, detach/reconnect and dirty overlay reset, fallback to standard UNIT functions. Source-stage test PASS with synthetic source and strict pin mismatch guards. Verified all nine new Git blobs byte-identical with authored files.

**Still pending:** this code is **not yet compiled against real NuttX/SIMH headers on ESP32-P4**, and does not include the complete native NuttX app entrypoint, PSRAM allocation, SD mount, full VAX CPU/clock/TTY link or an actual BSD shell boot. Do not claim the guest RQ/MSCP path or disk hardware was tested by the host stub.

## Core0 NuttX disk session manager — R2

The portable RQ0 bridge now has an explicit [Core0 session manager](src/bsd_rq0_runtime.c) with [header](src/bsd_rq0_runtime.h) and [Japanese integration guide](docs/NUTTX_CORE0_RUNTIME_JA.md). It requires the proven read-only SD mount at `/mnt` *before* VAX RQ0 attachment. It refuses wrong/missing 622,932,480-byte `QUASDISK.DSK`, asks **only the NuttX owner** for a verified external-PSRAM allocator (no `malloc()` fallback), and configures a bounded COW arena. Once SIMH RQ structures and host-endian state exist, it attaches via the real staged `rq_attach`, preserving MSCP semantics. On shutdown it detaches RQ0, **unconfigures the adapter's pointers**, and then frees PSRAM. A failed detach keeps the buffers alive instead of exposing use-after-free.

The RQ0 adapter gained `bsd_rq0_unconfigure()` and refuses reconfiguration while configured or attached. Existing host ABI tests were expanded for those lifetime guards.

**Host toolchain verification:** [`tests/run_rq0_runtime_host.py`](tests/run_rq0_runtime_host.py) compiles and runs under GCC with `-Wall -Wextra -Werror -Wconversion -pedantic -fsanitize=address,undefined` and passed missing/wrong disk, partial allocation failure, attach/detach failure, UAF protection and restart. **This is a host SIMH-ABI mock, not a native NuttX/VAX link or device test.** Five new Git source blobs have been verified byte-for-byte against the authored local files.

## KA630 ROM single-user boot integration — Core0 session R3 (2026-12-06)

The existing NuttX disk session now connects to an explicit, one-shot **single-user boot controller**. Source and host tests are committed in the same branch:

- [Core0 guest startup/shutdown state machine](src/bsd_guest_session.c) and [public contract](src/bsd_guest_session.h): SD read-only disk preflight → external PSRAM → RQ0 attach after SIMH init → arm keyboard boot → require joined VAX CPU/worker before detach and PSRAM free. State-skipping and implicit multi-user fallback are forbidden.
- [Portable ROM BDR/FIFO injector](src/simhp4_nuttx_singleuser.c): requires KA630 **5→4→3→8**, 250ms settling, exact 15 bytes `BOOT/R5:2 DUA0\r` with one actual FIFO dequeue acknowledgement per byte, and failure on timeout.
- [NuttX POSIX boot supervisor](src/bsd_guest_boot_worker.c): separate 10ms `pthread` monitor using the [real VAX BDR/keyboard symbol port](src/bsd_vax_boot_port.c). This is not an ESP-IDF FreeRTOS task and never owns SDHOST.
- [NuttX native mutex-protected keyboard FIFO](src/bsd_vax_keyboard_nuttx.c): 128-byte queue exports the verified legacy R80 host-keyboard API. Guest TTI must explicitly call `bsd_vax_keyboard_dequeue()`; it updates the actual dequeue/ACK counter.

**Host verified:** The [end-to-end disk/boot test](tests/run_boot_lifecycle_host.py) compiled real host-side RQ0+COW and ROM policy, checked pristine file remained unmodified despite guest writes, guarded RAM lifetime, and passed one-shot 15-byte boot, error/fallback refusal and shutdown. The [actual POSIX worker + real FIFO test](tests/run_boot_worker_host.py) passed KA630 BDR simulation, producer/consumer ACK, worker join. The [FIFO test](tests/run_keyboard_host.py) passed 128-byte bounds/overflow. All three used GCC warnings-as-errors plus AddressSanitizer/UBSan on Linux. Git source bytes were verified for each new file.

[Integration sequence and explicit gaps (Japanese)](docs/BOOT_LIFECYCLE_JA.md). **Still missing:** real NuttX native build of complete KA630 CPU/MMU/clock/ROM/TTY engine, board PSRAM allocator and actual guest TTI->FIFO consumer wiring, VAX execution task, real ROM and physical BSD shell. Host test uses a controlled *mocked BDR register and SIMH ABI*, not a real MicroVAX boot.

```sh
cd nuttx_bsd_singleuser
python3 tests/run_boot_lifecycle_host.py
python3 tests/run_boot_worker_host.py
python3 tests/run_keyboard_host.py
```

## R4: R80 VAX CPU / CLK / TTY native source closure (2026-12-07)

The R80 real source tree now has an **isolated, SHA-pinned NuttX CPU/console staging tool**. It does not create an ELF/BIN by itself. [Japanese implementation guide](docs/NATIVE_VAX_CPU_TTY_JA.md) documents exactly what is changed and what remains.

- [Source staging tool](tools/stage_native_vax.py) reads the existing R80 `SOURCE_IMPORT_MANIFEST.json`, requires exact original SHA-256 for the translated units, and resolves the actual **32 machine + 15 SIMH runtime = 47 source** closure from historical `project/main/CMakeLists.txt`. Every unchanged historical source is also SHA-256 checked. Only the 8 known OS-specific source replacements are allowed; any discrepancy stops before publishing a generated output.
- The protected **R80 derived VAX interpreter** is retained; only its host-only `esp_timer_get_time` statistics use [NuttX POSIX monotonic time](src/bsd_vax_monotonic.c). ESP_PLATFORM-guarded FreeRTOS optimizations are inactive; guest instructions and MMU/interrupt core are not stubbed.
- The original `sim_console.c` gains a **NuttX-only** `sim_poll_kbd` path to consume a byte from the existing [mutex FIFO](src/bsd_vax_keyboard_nuttx.c) and return `SCPE_KFLAG|byte` to the original VAX TTI. TTO retains stock POSIX stdout. The stock VAX630 100Hz CLK device is compiled with the previously ESP-used host catch-up ACK policy while retaining guest-visible events/CSR.
- For NuttX first shell, 11 KA630 devices (CPU/TLB/ROM/NVR/WTC/SYSD/QBA/CLK/TTI/TTO/RQ) are present at initial enumeration. XQ/C6 activation is deliberately deferred; R79 XQ source and historical fixes stay unchanged on the original branch.
- Output is **one atomic new directory** with 5 generated R80 translation units (CPU, CLK, console, syslist, RQ), `NUTTX_VAX_SOURCE_CLOSURE.cmake` for the 47 original/ported sources, and a generated SHA-256 provenance manifest. The native NuttX `popen/pclose` ENOSYS management-command shim is [separate](src/bsd_nuttx_scp_spawn.c), never the old ESP-IDF `ESP_PLATFORM` shim.

**Host verification:** [Native source gate test](tests/test_native_vax_stage.py) PASS for exact transformation anchors, original SHA safety, full 32+15 source mapping, modified-source and missing-file rejection. Independently inspected the eight historical Git source anchors and both original CMake source lists, all matching. [POSIX clock C test](tests/test_native_cpu_clock.c) PASS with GCC warnings-as-errors/UBSan. All 7 new Git blobs plus the two amended variants verified against original authored bytes.

**Still pending:** full native NuttX application glue and cross-link against actual NuttX headers, confirmed external PSRAM allocator callback, VAX CPU task and RQ0 disk session startup, end-to-end ROM/TTY hardware acceptance, and BSD single-user shell. Do **not** interpret host staging, GCC tests, or the 47-source CMake list as a native Tab5 build PASS. Pyxel main/NET, known-good SIMH R80, Flash, NVS and SD remain untouched.

## R5: NuttX application entry and verified external-PSRAM guest RAM (2026-12-07)

The [R5 native-app guide](docs/R5_NATIVE_APP_JA.md) describes the actual source, build-target boundaries and unverified hardware requirements.

- [Native NuttX external app CMake](nuttx_app/CMakeLists.txt) and [Kconfig](nuttx_app/Kconfig) register the pinned 47-source KA630 SIMH closure plus real Core0 RQ0/COW/boot worker code. The CMake handles the separate main() inside SIMH `scp.c`, RISC-V/SIMH BIT preinclude and `RQ_NUMCT=1` on the RQ TU alone. It **requires** isolated `SIMHP4_NUTTX_REPO_DIR` and `SIMHP4_NUTTX_STAGE_DIR` variables instead of modifying the active Pyxel apps tree.
- [Real NuttX application entry](nuttx_app/simhbsd_main.c) invokes the proven R80 initialization order (`sim_finit`, `sim_timer_init`, `sim_ttinit`, NVR-in-RAM, WTC, keyboard, RQ0, single-user worker, `run_cmd(RU_BOOT, "CPU")`), then joins the worker and releases RQ/COW/guest RAM when the CPU returns. Multi-user arguments are rejected.
- [Guest VAX physical RAM allocator](src/bsd_vax_guest_ram.c) and [board PSRAM API](src/bsd_board_psram.h) strictly require callback attestation that **all bytes reside in external PSRAM**. The SHA-pinned R80 VAX CPU stage now redirects the exact first 16MiB calloc, SET MEMORY resize calloc and matching free to this allocator. The default weak board hook refuses the boot with `-ENOSYS`; there is no silent internal-RAM fallback. COW memory also uses an external-address verifier before RQ0 initialization.
- [Host test launcher](tests/run_r5_host.py) ran **three real tests PASS**: CMake configuration contract and scp/RQ flags, compiled ASan/UBSan external PSRAM ownership lifecycle, and compiled real app entry with mock SIMH board bindings and rejection/cleanup paths. All **16 new Git blobs exactly matched** `git hash-object` of the authored source files, then were committed in one R5 commit.

**Not achieved yet:** the Pyxel NuttX workspace has not been altered; this new app has **not** yet been compiled and linked against the actual ESP32-P4 NuttX tree and SIMH headers; a strong board `simhp4_board_psram` allocator/range-verifier and source staging/config flags are still required. Host tests simulate the VAX execution call, **not** KA630 ROM execution or a physical 4.3BSD `#` shell. Keep NO FLASH and NO SD WRITE.

## Implementation and validation status

This folder includes **concrete portable code** and host regression tests for (1) preparing the new disk, (2) immutable base disk + RAM sector COW, and (3) exact single-user KA630 command bytes. These are **host-integrated component-level** tests with an RQ0/RAM-COW adapter and a simulated KA630 ROM status and FIFO. They do not constitute a NuttX/ESP32-P4 native build or real VAX CPU execution.

**Missing until actual target integration:** NuttX workspace baseline selection and build config, board-specific proven PSRAM allocation callbacks, native CPU/MMU/clock/ROM/TTY port, VAX CPU task and TTI consumer wiring, **native compile/link and actual execution of the Core0 session + staged RQ0**, real ROM console handoff, real single-user root shell, board acceptance. The old ESP-IDF/FreeRTOS VAX build is not itself a NuttX port.

## Success criteria

1. New SD is FAT32, and `QUASDISK.DSK` passes exact size/SHA on PC.
2. NuttX mounts the new SD read-only; opens the original image read-only; COW takes guest writes with zero host SD writes.
3. The ROM receives exactly `BOOT/R5:2 DUA0` once, after stable 5→4→3→8 diagnostics.
4. 4.3BSD reaches the **single-user `#` shell**; `pwd`, `ls`, `date` can be attempted without corrupting the original.
5. No automatic multi-user start; no obligatory Wi-Fi initialization or dependency on Pyxel branch state.
6. Only after runtime success, integrate the proven ST7123 GUI and then a properly isolated C6 stack; maintain the read-only production baselines.

**No build/flash of NuttX VAX has yet been claimed. No SD write/format/erase is performed by these files.**

## R6: NuttX ESP32-P4 external-PSRAM board hook (2026-12-07)

The [R6 PSRAM board binding](docs/R6_BOARD_PSRAM_JA.md) adds a concrete
strong `simhp4_board_psram` implementation backed by NuttX's
PSRAM-only flat user heap and Espressif's runtime mapped-range APIs.
The app now rejects builds without `MM_KERNEL_HEAP`,
`ESPRESSIF_SPIRAM`, and `ESPRESSIF_SPIRAM_USER_HEAP`.
The new adapter is compiled into the **isolated app only**.

Mock ESP map / host GCC ASan+UBSan tests passed, including compiler rejection
without the separate kernel heap. **No native NuttX cross-build, linker proof,
physical PSRAM allocation, ROM diagnostics or BSD single-user `#` prompt
yet. No flash, SD, COM9, Pyxel branch or R80 production edit.**

## R7: Isolated NuttX native cross-build (2026-12-07)

The R7 native build workflow checks out SHA-pinned NuttX/apps into distinct trees, registers the independent simhbsd app, stages the 47 historical VAX sources, and cross-compiles/links ESP32-P4 Tab5 NuttX. R6 CMake regression fixtures are adjusted. A workflow commit is not native build PASS; check the actual Actions result. NO FLASH, no SD writes, no protected source edits. See docs/R7_NATIVE_BUILD_JA.md.

## R8: First-shell no-network socket (2026-12-07)

R7 native GCC revealed missing host resolver API in stock SIMH sim_sock.c. R8 replaces only that one NuttX translation unit with a fail-closed socket shim for the initial no-XQ/C6 BSD shell. The 47-source pinned R80 closure is retained. Real native compile/link and guest boot remain independently gated. See docs/R8_SOCKET_NO_NET_JA.md. NO FLASH / NO SD WRITE.

## R9: Pinned HAL PSRAM headers (2026-12-07)

R8 cross-compile advanced to 58/62 app TUs; the next single fatal error was the app-level `esp_psram.h` include path. R9 provides explicit, fail-closed include paths for the pinned NuttX `esp-hal-3rdparty/components/esp_psram/include` and `esp_common/include`, including a CMake regression fixture. No R80 source modification, no Flash, SD, or COM9 writes. Native full link remains pending successful Actions.

## R10: NuttX PSRAM ABI without ESP-IDF sdkconfig (2026-12-07)

R9 cross-compile exposed the next HAL-header dependency: Espressif `esp_compiler.h` includes `sdkconfig.h`, which is intentionally absent from NuttX app builds. R10 avoids the ESP-IDF header chain and declares only the three exact vetted PSRAM functions used by the ESP32-P4 board adapter; symbol implementations must still come from the pinned NuttX arch/HAL at final link. No fake sdkconfig.h, no private HAL implementation or allocator fallback. See docs/R10_PSRAM_ABI_JA.md.

## R11: Native linker dependencies (2026-12-07)

R10 was the first **real 47-source RISC-V compile PASS**. The first whole-NuttX link failed on native setjmp/longjmp, unused NSH /etc ROMFS image, R80 R71 guest-network callbacks, and sram_low overflow (+268,232 bytes). R11 adds CONFIG_ARCH_SETJMP_H=y (NuttX's genuine RISC-V assembly), disables default /etc ROMFS startup only, and supplies the ABI-compatible fail-closed guestnet functions for initial XQ/C6-disabled boot. CI reports largest low-SRAM map allocations on final link attempt; no memory section or core pinning guesses. [R11 details](docs/R11_LINKER_JA.md). NO FLASH, NO SD writes, no protected source edits.

## R12: Host-SCP spawn blocked (2026-12-07)

The R10 real linker log also showed `system()` unresolved in SIMH SCP's optional host SPAWN command. R12 redirects only scp.c's `system` via a per-source compile definition, and provides an explicit `ENOSYS`-returning denial function in the isolated NuttX app. No host process execution is allowed; **this does not disable the 4.3BSD guest shell**. R11's linker SRAM report is kept; native link and real guest boot are independent acceptance gates. NO FLASH, no SD writes, no COM9.

## R13: SHA-pinned NuttX SRAM/PSRAM section split (2026-12-07)

R12 produced a real linker map: all SIMH source objects compile and every undefined reference is resolved. The sole final failure was `.dram0.data` overflowing the P4 rev1 `sram_low` region by **267736 bytes**. R13 exploits documented sections already present in pinned NuttX: archive-owned initialized `.data` goes to high internal SRAM (`.dram1.data`); only the isolated `libapps_simhbsd.a` zero-initialized `.bss` goes to external PSRAM (`.ext_ram.bss`). NuttX's pinned PSRAM HAL excludes that reserved BSS from the user heap and zeroes it before startup. The automatic linker adjustment applies **only to the fresh CI NuttX clone**, with exact anchor guards; neither original SIMH R80 nor maintained NuttX/Pyxel production source is changed. No flash/SD/COM operation. Acceptance still requires the real RISC-V link and physical BSD `#` independently. See docs/R13_MEMORY_LAYOUT_JA.md.

## R14: Resolve isolated SCP cmd_time symbol collision (2026-12-07)

R13's real link passed the prior low-SRAM capacity constraint: **no SRAM overflow** and no undefined symbols remained. Its only linker fatal was one duplicate global symbol, NuttX NSH's `cmd_time()` versus SIMH `scp.c`'s unrelated `struct timespec cmd_time` variable. R14 applies `cmd_time=simhp4_scp_cmd_time` **only to the original `scp.c` translation unit**, alongside its existing host main/system aliases. The SIMH time variable's four uses are all within scp.c, preserving timing/guest code. Host CMake gate enforces isolation; native ELF still requires R14 Actions success. NO FLASH, NO SD writes, no COM9.

## R15: Tab5 read-only SD SPI + verified BIN artifact (2026-12-07)

R14 Actions successfully generated **both `nuttx` (ELF) and `nuttx.bin` (esptool elf2image)**, but only archived ELF/map. R15 enables the upstream pinned Tab5 `sdmmc_spi` reference configuration (LDO4, SPI3 CLK43/CS42/MISO39/MOSI44, /dev/mmcsd0 and VFAT) in the isolated `bsd_singleuser` board. Since stock board bringup mounts VFAT read-write, the R15 SHA-gated patch forces **both mount attempts to `MS_RDONLY`** in the ephemeral NuttX checkout. The original checkout Git commit, R80/Pyxel, bootloader/partition/otadata and SD card are not modified. The 622,932,480-byte `/mnt/QUASDISK.DSK` is still opened `O_RDONLY` by RQ0; guest writes go to volatile PSRAM COW only. The pinned upstream Tab5 SPI path is a *source reference*, **not yet a physical SD PASS** or the separately verified Pyxel SDMMC 4-bit implementation. R15 CI additionally checks generated ELF+BIN signatures/architecture, records hashes, uploads binary/ELF/map/manifest without flashing. For physical installation a separate actual partition/otadata/boot-slot safety gate remains mandatory; this ZIP is **not an automatic flasher**. See docs/R15_SD_READONLY_BIN_JA.md.

**R15 FIX2 linker follow-up:** the real R15 SPI compile/link exposed an upstream Tab5 inconsistency: `src/Make.defs` includes `esp32p4_sd_power.c` when `MMCSD_SPI=y`, but the pinned board `src/CMakeLists.txt` omitted it. The only undefined reference was `tab5_sd_card_power`. FIX2 adds the original unmodified source to the **temporary clone's board CMake target** when SPI MMCSD is enabled. It is guarded against baseline drift and duplicated inserts; original NuttX repository and production branches remain untouched. R15 native link must be proven again.
