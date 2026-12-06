# R5 — NuttXアプリ接続・16MiBゲストPSRAM専用化（2026-12-07）

R80とPyxel本線・NETブランチの元ソースは変更しない。NuttXアプリは `nuttx_app/` 内に定義。`stage_native_vax.py` が作る47ソースを、NuttX標準 `nuttx_add_application` でコンパイル対象にする **ビルド入力**を追加した。まだ実機NuttXコンパイルの合格ではない。

## 新たに判明した重大な制約

R80 VAX CPUの`cpu_reset()`は KA630 guest RAM 16MiB (`INITMEMSIZE=(1<<24)`) を単純な`calloc()`で確保する。このままのNuttXでは内部RAMへの誤確保や起動失敗の危険があるため、生成時に**CPUの2箇所のゲストRAM callocと1箇所のfreeのみ**を外部PSRAM専用APIに変更する。命令実行、CPU/MMU/QBA/IRQ、時計・ディスクのゲスト処理に触れない。

`bsd_vax_guest_ram.c/h`は呼び出し側が提供した割当・解放・「全バイトが外部PSRAMか」検査コールバックを必須にする。検査を通らなければ即座に確保失敗。内部mallocの暗黙フォールバックなし。16MiBの基本RAMとサイズ変更中の一時領域（最大2枠）だけ追跡し、ライブ割当がある間は解放APIをアンバインドしない。データはゼロ初期化。SD、NVS、Flash書込みなし。

既存RQ0 COWは8MiB＋インデックス約256KiBを外部PSRAMから要求するので、起動時には合計**約24.25MiB**を使用する（VAX RAM 16MiB＋COW 8MiB＋索引0.25MiB、その他NuttXや画面資源は除外）。32MiB PSRAMでの空き・DMA/キャッシュ・配置を実機で確認するまではメモリ足りると断定しない。

## ブートエントリ（初期実装）

`nuttx_app/simhbsd_main.c`は、追加コマンドライン引数を拒否し、必須の`simhp4_board_psram`でPSRAM割当・解放・完全範囲検証を取得する。未実装なら弱定義が`-ENOSYS`で起動を拒否（ホストメモリで代用しない）。NuttX/SDMMC FIX10の`/mnt` read-onlyマウント完了後に起動する前提。`sim_finit`→`sim_timer_init`→`sim_ttinit`→NVR/RAM WTC→NuttX FIFO→RQ0→起動監督ワーカー→`run_cmd(RU_BOOT,"CPU")`。VAX実行が帰ってから監督ワーカーをjoinし、RQ0 detach→COWメモリ解放→CPUゲストRAM解放する。

SIMHの`scp.c`にも`main()`があるため、CMakeで**この1ファイルのみ**`main=simhp4_scp_host_main`としてNuttXアプリの`main()`と区別する。RQ0は歴史的に正しい`RQ_NUMCT=1`を対象ファイルだけに指定。ゲストフラグは`VM_VAX`/`VAX_630`等をNuttXのアプリターゲット全体へ与える。

## NuttXアプリ登録の位置

既存Pyxelの開発中ツリーではなく、**独立して作成したNuttXビルド用ワークスペース**の`apps/external/`へこのアプリを登録する。`nuttx_app/CMakeLists.txt`、`nuttx_app/Kconfig` を適用し、R4の生成済み`NUTTX_VAX_SOURCE_CLOSURE.cmake`を`SIMHP4_NUTTX_STAGE_DIR`で指定してビルドする。`CONFIG_EXAMPLES_SIMHP4_BSD=y`、`CONFIG_BUILD_FLAT=y`が必要。Kconfig追加だけでは実NuttXのboard hooksは生成されない。

**残課題:** 対象NuttXコミットに合う完全ソース・外部アプリ登録、実機PSRAMのalloc/free/range-verifier実装、シリアル/stdoutの下位レイヤ、未解決シンボル確認、実機のROM/TTY/RQシーケンス。CLIの`#`プロンプトは未確認。**NO FLASH/NO SD WRITE**。
