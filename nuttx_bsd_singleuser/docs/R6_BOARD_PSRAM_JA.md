# R6 — ESP32-P4 NuttX PSRAM board binding（2026-12-07）

## 実装した内容

R5 の弱定義 `simhp4_board_psram()` に対する **NuttX 向け強定義**を
`src/bsd_board_psram_nuttx.c` に追加した。実機向けには
`esp_psram_is_initialized()` と
`esp_psram_extram_vaddr_start()/end()` で初期化状態と外部 RAM マッピングを取得する。
固定の 0x4... アドレス帯を根拠として決め打ちしない。

NuttX `arch/risc-v/src/common/espressif/esp_allocateheap.c` は
`CONFIG_MM_KERNEL_HEAP` + `CONFIG_ESPRESSIF_SPIRAM` +
`CONFIG_ESPRESSIF_SPIRAM_USER_HEAP` の同時有効時、ユーザーヒープを
PSRAM マップに置き、内部 SRAM を kernel heap に分ける。
本アプリではこの前提を **Kconfig / CMake / C コンパイル時**に検査する。
同時有効にならない構成ではビルド拒否。malloc の内部 SRAM 代替を採用しない。

- `memalign(64, bytes)` で NuttX **user heap**から確保する。
- その後の `external()` はポインタ＋**全バイト長**がPSRAMマップ範囲内か判定する。
- 範囲外・無効マップ・未初期化・不足・オーバーフロー時は NULL / エラー。
- 16MiB VAX RAM、8MiB RAM-COW、256KiB index の約24.25MiBを
  PSRAMで確保する。合計サイズ検査は搭載容量の検査であり、
  **連続した空き領域が実在する証拠ではない**。
- NuttX が別途使う画面・SDDMA・スレッド等の余裕もこの時点では未保証。

## NuttX独立ビルドへの結合方法

R5と同じ独立 NuttX workspace を使用し、アプリのCMake/Kconfigを
`apps/external/simhbsd` から参照する。Pyxel の作業ツリーには変更を加えない。
`SIMHP4_NUTTX_REPO_DIR` と `SIMHP4_NUTTX_STAGE_DIR` を設定し、
R4 の検証済み47ソースclosureを読み込む。特に以下が必要：

```config
CONFIG_ARCH_CHIP_ESP32P4=y
CONFIG_BUILD_FLAT=y
CONFIG_MM_KERNEL_HEAP=y
CONFIG_ESPRESSIF_SPIRAM=y
CONFIG_ESPRESSIF_SPIRAM_USER_HEAP=y
CONFIG_EXAMPLES_SIMHP4_BSD=y
```

この構成が既存のTab5用NuttXコミットで完全に通るか、
`esp_psram` ヘッダがアプリのインクルードパスへ公開されるか、
総メモリ使用量、リンカシンボル、MSCP/ROMの実行は **未検証**。

## 実施した検証

独立した GNU C/ASan/UBSan ホストで
`tests/run_r6_psram_host.py` を実行。**モック版 PSRAM API のみ**で
正常マップ・無効長・初期化前・境界逸脱・誤整列・コンパイル設定欠落を検査し PASS。
**NuttX用クロスビルド・実機起動の合格とは異なる。**

保護対象：R80実機実績、既存Pyxel NuttX、C6、SDデータ。
**NO FLASH / NO SD WRITE / NO COM9**。Core0 主体、Core1 は使用しない。
