# NuttX 4.3BSD — R80実ソースに接続するCPU/MMU/CLK/TTYビルド入力 R4

開発ブランチ: `work/nuttx-bsd-singleuser-20261206`。旧 `main` / Pyxel 本線 / NET途中版は変更しない。

## 今回の追加

`tools/stage_native_vax.py` は、Gitに掲載された **R80の実ソース**を使用してNuttX専用の隔離ビルド入力を生成する。

1. `simhp4_vax630_cpu_esp_v14k.c` は *同じ実VAX CPUソース* を維持し、ESP-IDF固有の計測時刻だけ `clock_gettime(CLOCK_MONOTONIC)` へ変更。ESP_PLATFORMがないため、FreeRTOSのhost yieldやESP用に囲まれた実機専用高速化はコンパイルされない。`sim_instr()`、MMU、割込み、ゲスト命令を模造しない。
2. `VAX/vax630_stddev.c` の100Hz CLK ACKを、従来ESP側で採用した余分な壁時計catch-upを行わない方式に限定適用。CLKのイベント本体・ゲストCSRは変更しない。
3. `sim_console.c` の**実際の** `sim_poll_kbd()` へ、NuttXの `bsd_vax_keyboard_dequeue()` を配線。SIMHの文字処理・TTIデバイス・割込みサービスはそのまま残し、起動ワーカーへのACKは実際のゲスト入力ポーリング時にのみ増やす。`sim_putchar()` / `TTO` は元のPOSIX stdout経路を維持。LCDはまだNuttXへ接続していない。
4. R80のシステムリストを隔離コピーから生成し、KA630 CPU/TLB/ROM/NVR/WTC/SYSD/QBA/CLK/TTI/TTO/RQの**11デバイス**を初期SIMH列挙時に有効化。XQ/C6は初回シングルユーザ起動では列挙しない。旧R79 XQ自動設定コードは原本に残したまま、NuttXの生成コピーにのみ除外する。
5. `tools/stage_rq_nuttx.py` を同じステージで実行し、既存のR80 MSCP/RQ0修正済みソースをそのまま利用。ホスト側DSK書込みは引き続きゼロ。
6. R80の32個のVAX機械ソース＋15個のSIMH runtimeソース（**合計47翻訳単位**）を`project/main/CMakeLists.txt`の原本から自動で読み、8箇所のESP/NuttX移植対象だけ厳密に置換して`NUTTX_VAX_SOURCE_CLOSURE.cmake`へ出力。適当に数えた「必要そうなファイル一覧」は使わない。残りのVAX MMU/QBA/SIMHは原本ソースを参照。

`src/bsd_vax_monotonic.c/h` は標準POSIX時刻だけを提供。`src/bsd_nuttx_scp_spawn.c` は、NuttXにプロセス生成がない構成でSIMHのホスト側 `popen/pclose`を ENOSYS とする限定shim。ゲスト4.3BSDの`fork`や`exec`とは無関係。

## 現在のGitソースだけで行う隔離展開

```sh
python3 nuttx_bsd_singleuser/tools/stage_native_vax.py \
  --repo . \
  --output /tmp/simh_nuttx_vax_stage
```

WindowsでもPythonを使用可能。すでに`/tmp/simh_nuttx_vax_stage`が存在する場合は停止するため、手動削除や上書きなしで新しい出力先を指定する。**このコマンドはNuttX本体をビルドせず、Tab5/SDカード/COM9へも触れない。** 新規ビルドの必須準備手順に一体化するためのツールであり、診断専用ビルドをユーザーへ繰り返し要求しない。

検査: 各原本の独立したSHA-256固定値と `SOURCE_IMPORT_MANIFEST.json` を照合。不正な置換アンカー、ROM/CPU/QBAソースの変更、RQ差分の対象不一致、46/47の翻訳単位の欠落、既存出力への上書きは**安全停止**。ステージの manifest には生成物SHA-256も記録する。

## 未完了・注意事項

- **NuttX/ESP32-P4向けネイティブのコンパイル/リンクは、まだ成功していない。** 47個のSIMHソースを実際のNuttXビルドと接続し、socket/termios/time/stdio、ゲストメモリPSRAM配置、ROM/API閉包を検証する必要がある。
- 必須フラグ: `VM_VAX`, `VAX_630`, `USE_INT64`, `USE_ADDR64`, `USE_SIM_CARD=1`, `USE_SIM_IMD=1`, RQの `RQ_NUMCT=1`, NuttX側 `CONFIG_SIMHP4_NUTTX_VAX=1`。**RQのマルチコントローラを誤有効化しない。**
- 旧R80はESP-IDF上で実機動作したが、今回のNuttX側は同一実機合格を主張しない。ESP専用のfast-forward最適化は初期NuttXではOFF。BSDシングルユーザが起動してから必要な部分だけ慎重に復帰する。
- 新SDはPyxel実機合格のSDMMC FIX10 `/dev/pxsd0` → `/mnt`を `MS_RDONLY` で利用。`QUASDISK.DSK`は`O_RDONLY`。RQ/MSCPはCOWを経由し、NuttX側からの永続書込みはしない。C6はBSDの`#`を確認するまで必須にしない。
- `sim_console.c`はSIMHのPOSIX TTO stdoutを使い、実機LCDプレゼンタはまだ無い。キーボードFIFOはTTIの実ポーリングとつながる形をソース上で実装したが、**未ビルドなので入力実機PASSではない**。

## ホストでPASSしたテスト

- `tests/test_native_vax_stage.py`: VAX CPU/100Hz時計/コンソール/システムリストの限定変換、アンカー誤り、SHA256不一致を拒否。
- `tests/test_native_cpu_clock.c`: 本物の `clock_gettime` 単調時間をGCCで実行。

これらはホストの部品試験であり、KA630 ROMでのBSDの`#`到達を示すものではない。
