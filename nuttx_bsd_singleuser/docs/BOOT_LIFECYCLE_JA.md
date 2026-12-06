# NuttX / MicroVAX II — RQ0＋KA630シングルユーザ起動結合（2026-12-06）

## 実装済みの境界

- `src/bsd_guest_session.c/h`: NuttX Core0の起動順序を強制するライフサイクル制御。SDマウント済み→外部PSRAM→`RQ0`接続→FIFO初期化→ROM起動→`BOOT/R5:2 DUA0`のみ投入。停止時はVAX実行を終了・joinしてからRQ0 detach→COWポインタ解除→外部PSRAMを解放。状態を飛ばすとエラー、失敗時のマルチユーザへの自動移行なし。
- `src/simhp4_nuttx_singleuser.c/h`: 旧R80の実機確認済みROM BDR診断の**5→4→3→8**を確認し、250msの安定待ちの後、**15バイトを一つずつFIFO消費完了を待って**投入する。タイムアウトは安全停止。旧 FreeRTOS `xTaskCreate` は用いない。
- `src/bsd_guest_boot_worker.c/h`: NuttX/POSIX `pthread` 監督タスク。VAXエミュレータとは別タスクで10ms周期のROM/FIFOサンプリングを実施し、シングルユーザ起動コマンド15バイトがすべて実際にFIFO消費されるまで確認する。起動監督タスクの二重起動は禁止。終了後はjoinする。Core1への移譲やSDHOSTへの直接アクセスは一切しない。
- `src/bsd_vax_keyboard_nuttx.c/h`: 新規NuttX用の実FIFO（128バイト、POSIX mutex付き）。ESP-IDF FreeRTOSキューではなく、`simhp4_vax_keyboard_init/enqueue/pending_count/dequeue_count`のR80 ABIを再実装する。`bsd_vax_keyboard_dequeue`をVAX TTI側から呼び、実際に1文字取り出した瞬間にACKカウンタを増やす。全ポインタは固定静的領域で、SD、Flash、Core1には触れない。
- `src/bsd_vax_boot_port.c/h`: 旧R80の`ka_bdr`、`simhp4_vax_keyboard_pending_count`、`simhp4_vax_keyboard_dequeue_count`、`simhp4_vax_keyboard_enqueue`のC ABIを使ってNuttX/POSIX単調時計のサンプルを取得。CPUレジスタ、ディスク、BDRは書き換えない。**ESP-IDF/FreeRTOSのコンソール実装をそのままコンパイルしてはいけない。** 実行時のFIFOはNuttX専用に実装し、このABIで結合する。

## ホスト上で確認可能な範囲

- `tests/run_boot_lifecycle_host.py` が（1）実際のRQ0 O_RDONLY＋RAM差分＋PSRAM確保コア（2）起動状態機械（3）実ROM BDR/FIFOシンボルを模した結合（4）エラー・タイムアウト・禁止状態・安全な停止を検証する。
- `tests/run_boot_worker_host.py` が実際のPOSIX `pthread` と新規NuttX FIFOを同時にリンクして、5→4→3→8のイベント進行、コンソールFIFO消費ACK15回、joinを確認する。`tests/run_keyboard_host.py`は128文字の上限、投入/取り出し、満杯時拒否を検証する。上記2試験はホスト上でASan/UBSanと`-Wall -Wextra -Werror`を使用しPASS。
- CPU全体やMMU、KA630 ROMの実行ではなく、**元SIMH ABIを満たすホスト代用品**である。実機でBSD `#` に到達したという意味ではない。

## 実機NuttX向け結合作業（未完了）

1. Pyxel実機確認済みSDMMC FIX10で`/mnt`を`MS_RDONLY`マウント。新SDのルート`QUASDISK.DSK`はサイズ622,932,480バイト。C6は初期起動には不要。
2. NuttX/Tab5の**外部PSRAM専用アロケータ**を実装し、内部RAMへの8MiB誤確保を防ぐ。`bsd_guest_prepare`へ提供。コア0管理で確保／解放。
3. SIMH KA630 CPU/QBA/Clock/ROM/TTYをNuttX用にコンパイル・初期化し、`sim_finit()`後、`bsd_guest_attach_rq0`を呼ぶ。RQ原本はSHAピン留めの`tools/stage_rq_nuttx.py`で隔離生成した1本**のみ**リンクする。
4. NuttXホストFIFOの3つのAPIを実装し、`bsd_guest_arm_singleuser`してからVAX CPUの実行タスクを始める。`bsd_guest_boot_worker_start` が別NuttX監督タスク（10ms周期）を開始し、`bsd_vax_boot_snapshot`→`bsd_guest_boot_tick(..., bsd_vax_boot_enqueue)`を呼ぶ。FIFO消費ACKを待つため、同じブロックするVAX CPUタスク内からこのtickを呼んではならない。VAX TTI側で`bsd_vax_keyboard_dequeue`を実際に呼ぶこと。
5. ROM診断`5,4,3,8`後、`BOOT/R5:2 DUA0\r`を1回だけ。BSDのシングルユーザ`#`シェルを実機で確認し、その他モードには進めない。
6. 停止：`bsd_guest_boot_worker_stop_join`で監督タスクを停止・joinし、さらにSIMH CPU実行タスクの停止・joinが証明できてからのみ`bsd_guest_shutdown(session, 1)`。RQ切断に失敗したらPSRAMを保持する。

**現時点は独立コードとホスト試験の段階です。NuttXファームウェアのコンパイル・実機書込・SD変更なし。**

### 既存Gitクローンでのホスト試験（ターゲット変更なし）

```sh
cd nuttx_bsd_singleuser
python3 tests/run_boot_lifecycle_host.py
python3 tests/run_boot_worker_host.py
python3 tests/run_keyboard_host.py
```

試験は一時ディレクトリにのみホスト用の疎ファイルと実行ファイルを生成する。SDカード・COM9・Flashは使用しない。
