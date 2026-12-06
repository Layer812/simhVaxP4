# R9 — NuttX外部アプリのPSRAM HAL include修正 (2026-12-07)

R8 Actions #47670573688 は R4ステージ・R8 ABIテスト・CMake configure をPASS。
実RISC-Vコンパイルも58/62へ進み、唯一のfatalが
`bsd_board_psram_nuttx.c:20:10: esp_psram.h: No such file or directory`。

NuttX pinned commit 1eedefa... はesp-hal-3rdpartyを
`NUTTX_BINARY_DIR/arch/risc-v/src/common/espressif/esp-hal-3rdparty`
に確保する。HAL pinned cf95a27... の
`components/esp_psram/include/esp_psram.h`,
`components/esp_psram/include/esp_private/esp_psram_extram.h`,
`components/esp_common/include/esp_err.h`
を公式ソースで確認済。

R9はNuttXアプリのみコンパイルインクルードにこれらの親ディレクトリを渡し、
存在確認をCMakeで強制。ESP-IDF経由、別ブランチのHALや推測ヘッダを使用しない。

元のR80 SIMH 47 source、NuttXボードHAL実装、CPU/MMU/ROM、PSRAM認証ロジックは
改変しない。host fixtureでHAL pathとinclude伝播を確認。
再度GitHub ActionsクロスコンパイルとNuttX最終リンクを確認する。
NO FLASH / NO SD WRITE / NO COM9。物理4.3BSD # は未確認。
