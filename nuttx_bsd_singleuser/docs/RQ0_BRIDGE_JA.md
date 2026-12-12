# NuttX / SIMH RQ0（RA82）RAM-COW 接続 — 実装R1

**2026-12-06 / 開発ブランチ `work/nuttx-bsd-singleuser-20261206`**

## 確認したSIMHの実際の接続点

`firmware/r80_fix28/full_project/project/main/simhp4_pdp11_rq_esp_v12f.c` は、RQ/MSCPの `rq_svc` で以下のAPIを呼ぶ。

- 読込み・比較: `sim_disk_rdsect_a(..., rq_io_complete)` 1箇所。
- 書込み・消去: `sim_disk_wrsect_a(..., rq_io_complete)` 2箇所。
- 正常・エラーの完了: `rq_io_complete()` → RQサービスの下半分・MSCP割込み。
- 附帯: `sim_disk_isavailable` 2箇所、`sim_disk_reset` 1箇所、`sim_disk_unload` 1箇所、`sim_disk_perror` 1箇所、`sim_disk_clearerr` 1箇所、接続・切断各1箇所。

**単に read/write の2箇所だけを置き換えるのは危険。** 元SIMHの `sim_disk_reset` や `sim_disk_clearerr` は `disk_ctx` / `FILE*` を参照する。NuttX独立のRAM-COW接続ではこれらの元コンテキストを作らないため、RQ0だけを専用経路に振り分け、他のUNITは標準SIMHへ委譲する。`sim_disk_wrp()` はUNITフラグだけの検査なので維持する。`sim_disk_data_trace()` はUNITからデバイスを取得するだけで、COWの元ファイルを変更しない。

## 実装の役割

- [`src/bsd_rq0_nuttx.c`](../src/bsd_rq0_nuttx.c) / [header](../src/bsd_rq0_nuttx.h): **NuttX移植用のSIMH ABIアダプタ**。指定された `/mnt/QUASDISK.DSK` を `open(O_RDONLY|O_CLOEXEC)` でのみ開き、`fstat` で622,932,480バイトを厳密検証する。`pread` の短い読みを処理し、RAM-COWを使用してR/Qの512バイトセクタを処理。コールバックはSIMHのVAX実行スレッドでちょうど1回呼び出す。RQのゲスト・完了・IRQ処理を変更しない。
- [`src/bsd_ramcow.c`](../src/bsd_ramcow.c): 元ファイルreadのみ＋RAM dirtyセクタの管理。既に書いたセクタをSDから再読込しない。
- [`tools/stage_rq_nuttx.py`](../tools/stage_rq_nuttx.py): **歴史的R80 RQソースのSHA-256を検証してから**専用のコピーへ適用する厳密な入口。元ソース・Pyxelソース・本線は変更しない。想定外の関数名、個数、ソースハッシュ、不完全な検証で停止する。
- [`tests/run_rq0_host.py`](../tests/run_rq0_host.py), [`tests/test_rq0_nuttx.c`](../tests/test_rq0_nuttx.c), [`tests/test_stage_rq_nuttx.py`](../tests/test_stage_rq_nuttx.py): 独立したホスト単体試験。CIとホストで使うSIMH定義スタブは `tests/stubs/` に置く。

## NuttX上の組込み契約（まだ未結合）

1. `pyxelM5` の実機成功済みSDMMC FIX10を壊さず、NuttXから新SDのFAT32を `/mnt` に**読み取り専用**マウントする。SDHOSTの操作・ロック・DMA・C6との排他はNuttX/ Core0のみ。
2. Core0のVAX初期化前に、PSRAMなど適切なOS管理メモリへ8MiBのdirty-sector storageと256KiBの index配列を**呼出し元が**確保する。`bsd_rq0_configure(index,32768,storage,16384)` を**RQ0 attach前に1回**呼ぶ。メモリ配置・キャッシュ同期・確保失敗はNuttX側の責務で、勝手に内部SRAMへ8MiB確保しない。SIMHエミュレーション/IOはまず単一Core0タスク内で同期実行する。
3. `tools/stage_rq_nuttx.py --repo <checkout> --output <isolated-stage>/main/rq_nuttx.c` で上記のピン留め元RQソースから、別ファイル `rq_nuttx.c` を生成し、NuttX側のSIMHビルドで**元RQソースの代わりに一度だけ**コンパイルする。元と生成物の両方を同時にリンクしない。
4. NuttX版のSIMHソースで`rq0`の媒体を`RA82`に設定し、`rq_attach(&rq_unit[0], "/mnt/QUASDISK.DSK")` の直前にCOWセットアップ完了を確認する。初期VAXディスク容量を変更しない。
5. `rq0`だけが独立FD/UNIT附着で動作する。標準SIMH `sim_disk_*` の汎用関数をRQ0で呼ばない。ディスク起動中は `RQ0` の手動ディスク交換・SIMH汎用 `SHOW DISK` の元コンテキスト参照は未サポート。初期ユーザー起動では使用しない。
6. ゲストROMの診断完了後、`BOOT/R5:2 DUA0\r`を一度送る。ディスク処理エラーは `SCPE_IOERR` を完了コールバックに伝達し、MSCPへ失敗として戻す。障害時の成功偽装は禁止。

### 同期処理と将来のNuttXワーカー

`sim_disk_*sect_a` の名前は「非同期API」だが、SIMH本体で `SIM_ASYNCH_IO` を無効にすると、同期read/writeを行い、その場でコールバックを呼ぶ設計になっている。今回の移植アダプタは**その同一のコールバック契約**を再現し、CPU0上のSIMHイベント順序を維持する。NuttXワーカーは当面不要。ゲストCPUと実ディスクを重ねるための非同期実装は、ワーカースレッドから直接 `rq_io_complete()` を呼ばず、Core0のSIMHイベントループへ完了をメッセージ送信する必要がある。この次の段階で判断する。

### 重要な制限と検証状態

- ホスト試験は、標準C + `pread` とSIMHの型定義スタブで**RAM-COW、O_RDONLY、コールバック、切断を実行**してPASS。元DSKサイズと等しい**疎ファイル**（テストディレクトリ）を使用し、ディスク全体をメモリへロードしない。
- `stage_rq_nuttx.py` の試験は人工的なRQ入力で差分・ピン留めガードを確認。Git原本の実ファイルからソースを生成して実機ビルドしたわけではない。現行のR80原本について、GitHub上で該当全APIの呼出し個数は照合済み。
- 新しいNuttXアプリの実ソースツリー選定・ビルド・VAX CPU/clock/TTY移植は未完了。`#` シングルユーザシェル・RQ割込みは未検証。
- SDカードの書込みAPIなし。エミュレータファイルFDは`O_RDONLY`のみ。RAM-COWはリセット・取り外しで消える。SD元イメージは変更しない。
- 旧R80 SIMHリンク修正、Pyxel NET開発ブランチ、R6R30 Goldenは触らない。
