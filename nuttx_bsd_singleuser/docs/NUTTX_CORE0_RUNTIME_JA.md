# NuttX Core0: 4.3BSD RQ0 ディスクセッション — R2

**独立ブランチ:** `work/nuttx-bsd-singleuser-20261206`。Pyxel本線・NETブランチには変更しない。SIMH+BSDの実機起動合格は未達。

## 今回実装

`src/bsd_rq0_runtime.c/h` は、実機合格済みの Pyxel SDMMC FIX10 により `/mnt` が **読み取り専用**でマウント済みであることを前提に動く、Core0側のセッション管理部品。

1. `/mnt/QUASDISK.DSK` が普通のファイルで、**622,932,480バイト**であることを `stat()` で確認。欠損・不一致なら一切メモリを確保しない。
2. 呼出し元NuttXが提供する **外部PSRAM専用アロケータ**を使う。通常 `malloc()` へフォールバックしない。初期値は dirty 16,384×512B=**8 MiB**、インデックス 32,768×8B=**256 KiB**。64バイト境界を検査。
3. `bsd_rq0_configure()` でRAM-COWを初期化。ソースに `open(O_WRONLY)`・`write`・`pwrite` は存在しない。
4. SIMH本体のUNIT/コンソール/CPU初期化・`sim_finit()` 後に `bsd_rq0_runtime_attach()`。R80から厳密ハッシュで派生したRQソースの `rq_attach` を呼び出し、既存のMSCP接続を維持。
5. 終了時は `rq_detach` → `bsd_rq0_unconfigure()` → PSRAM解放。detach失敗なら解放しない。RAM差分は再起動時に消える。

**順序:** NuttX FIX10 SD読み取り専用マウント → 既存VAX SIMH初期化（CPU、ROM、QBA、RQ、コンソール） → このセッション `prepare()` → `attach()` → ROM診断5→4→3→8 → `BOOT/R5:2 DUA0` → シングルユーザ `#`。

## 残るNuttX統合

- 対象となる固定NuttXツリー・ビルド定義・オリジナルVAX CPU/ROM/QBA/RQと `src/bsd_rq0_runtime.c/h` の一括リンク。
- 該当するNuttXボードでPSRAM領域を**実際に保証するアロケータ**を接続。汎用`malloc`がPSRAMを返すと仮定しない。
- VAX ROMコンソール・割込み・ゲストシェルまで実機試験。現時点のホスト試験は初期化順序・失敗時解放・状態遷移の検証であり、実際のSDHOST/VAXエミュレーションを検証しない。

**禁止:** 新旧SD上のイメージ変更、過去のR80やPyxelの上書き、Flash、NVS/otadata操作、DSKをデバイスへraw書込み。
