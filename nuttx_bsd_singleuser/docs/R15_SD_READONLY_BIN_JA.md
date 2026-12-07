# R15 — Tab5 SD読取専用接続・NuttX BINアーティファクト (2026-12-07)

## R14から引継ぐ合格基準
R14 commit 58447e32...、Actions #47673945661 でNuttX全体リンクPASS。
RISC-V ELF `nuttx` に加え、ビルド最後の `esptool elf2image` により
`nuttx.bin` を実際に生成済。ただしR14のZIPにはELFとMAPしか含まれない。

## R15の実装
ESP32-P4 Tab5のNuttX pinned 1eedefa... に同梱の
`configs/sdmmc_spi/defconfig` の実ピンに基づき、
独立 `bsd_singleuser` へLDO4、SPI3(CLK43 CS42 MISO39 MOSI44)、
MMCSD_SPI、VFATとboard_late_initializeを追加。
カード電源 → /dev/mmcsd0登録 → /mnt VFAT mountは
NuttX既存ボードbringupが担当。既存の4-bit SDMMCドライバ成功版の
コード移植や書換えは行わず、起動優先の低依存SPI経路を選択。

NuttX標準board bringupは2回 `nx_mount("/dev/mmcsd0","/mnt","vfat",0,NULL)` を試行。
0=書込可のため初回BSDには使わない。
SHA固定の一時NuttXチェックアウト内だけ、
両方の試行を `MS_RDONLY` に変更し、`sys/mount.h` をincludeする。
パッチは二重適用、元ソースズレ、SHAズレがあれば拒否。
R80、Pyxel、本番NuttXには適用しない。

ゲストRQ0は `/mnt/QUASDISK.DSK` の
622,932,480 bytesの通常ファイルだけを `O_RDONLY` で開き、
ゲスト書込はPSRAM COWに閉じ込める。
原本イメージがない場合はFail-closed（勝手にSDへ作成・ダウンロードしない）。

## アーティファクト
ビルド後にRISC-V ELF e_machine=243とesptool BINヘッダー(E9)を確認、
SHA256/サイズ/commitをJSONへ記録。
ELF・BIN・MAP・JSONをGitHub Actions ZIPへ添付する。
**これはフラッシュ用コマンドではない。** Tab5の現行boot-slot/partition
適合性をまだ実機で照合していないため書込禁止。

## 未合格項目
Tab5実機電源初期化、SPI実速度、SD読取、PSRAM、BDR診断、RQ0、
4.3BSD # プロンプト。これらはCIのコンパイル成功とは区別。
NO FLASH / NO SD WRITE / NO COM9。実機手動リセットを阻害しない。
