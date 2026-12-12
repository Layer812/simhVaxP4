# 4.3BSD ディスクの担当コアとNuttX側の役割 — R1（2026-12-06）

## 決定：ディスクI/Oの所有権はCore0 / NuttXに置く

**Core1を最初からディスク専用CPUにしない。** NuttXが動作するCore0に「ディスク専用のNuttXワーカー（高すぎない優先度）」を置き、VAX CPUエミュレーションと同じOSで処理を管理する。AMP Core1は当面空けておく。CPU使用率やI/O待ちを実測して、もし本当に必要なら将来Core1へ**純粋計算・キャッシュ操作のみ**を移せるようにする。

具体的な理由：

1. SDMMC Slot0とC6 SDIO Slot1は同じSDHOSTに関係する。現在のPyxelソースにも**同じSDHOSTロック・DMA bounceバッファを共有**する実装候補がある。Core1が勝手にレジスタ/クロック/SDIOを操作すると、カード・C6通信を壊す危険がある。
2. ディスクの実時間の多くはSDカード待ち・ファイル/ブロック層・DMAであり、別CPUへ移してもSD物理速度は変わらない。AMPキューのキャッシュコヒーレンシ管理だけ増える可能性がある。
3. SIMH RQ/MSCPのゲスト可視の完了順序・割込みを変えるのは危険。**ゲストイベント/割込みの所有者はVAX側Core0**に固定し、ワーカーは読み書き結果を返すだけにする。
4. 起動目標は4.3BSDのシングルユーザ`#`。画面描画性能のためCore1を常時起動する必要はない。

## 処理経路

```text
Core0 / NuttX
   SIMH KA630 (VAX CPU・Clock・QBA・RQ/MSCP・割込み)
       |  512B LBA read/write requests (guest instruction ordering)
       v
   disk I/O adapter (RQ request, completion, sector validation)
       |
       v
   NuttX disk worker / cache (NuttX task, bounded queue)
       |             |
       |             +-- RAM-COW (guest writes, never host-SD writes)
       |             +-- clean-sector read cache / optional prefetch
       v
   NuttX VFS /mnt/QUASDISK.DSK (open O_RDONLY)
       |
       v
   NuttX SDMMC FIX10 driver / slot0 / shared SDHOST mutex
                                 +-- future C6 slot1 (same lock)
Core1: idle initially; optional CPU-only cache/decompression later
```

**重要な実装境界:** 現段階の`bsd_ramcow.c`はOS・デバイス非依存の同期部品で、NuttXワーカーやRQ/MSCPには未接続。図は「完成状態の設計」であり、実機の同時実行成功を意味しない。

## 直近のディスク処理改善

以前の`bsd_ramcow_read()`は**全セクタを必ず元SDから読んでから**RAM差分を書き戻していた。そのため、ディスクに一度書いたセクタの再読込でもSDアクセスが発生していた。

今回の実装修正：**RAMで変更済みのセクタはRAMから直接読み、未変更の連続領域だけを1回のbase_readにまとめる。** 例：LBA 0〜8のうち2〜7がRAM dirtyなら、SDを読むのはLBA 0〜1とLBA 8の2回だけ。全部dirtyならSD readはゼロ。元データ失敗時は対象のclean readをエラーとし、成功と偽らない。COWの元SD書込み禁止は不変。

関連ソース：[`src/bsd_ramcow.c`](../src/bsd_ramcow.c)、[`tests/test_ramcow.c`](../tests/test_ramcow.c)。**このGit修正後のホストC回帰試験は未実行**（以前の版のホスト試験と区別）。NuttXターゲットや実機も未実行。

## 将来の非同期化の条件

RQ/MSCPのイベントを壊さないよう、ワーカーへ送る要求は**セクタ範囲・方向・ホスト転送バッファ・要求ID**を持つ。SIMHのゲストメモリをCore1やDMAへ直接露出しない。ワーカーはNuttXの所有するバッファでSDを読み、完了はCore0のSIMHイベントループに戻す。キャンセル・タイムアウト・複数要求の順序・終了と再起動時の片付けを明示する。

**単に別タスクへ移すだけでは、同期待ちのSIMH CPUは速くならない。** ディスクI/OとVAX実行を重ねるためには、ゲストのRQ要求完了を非同期のSIMHイベントへ結び付ける改修が必要。その改修は、シングルユーザシェル実機成功後に実測で有益と分かったときのみ行う。

## 速度改善の順序（未測定の推測でCore1を占有しない）

1. 必須：元DSKを読み取り専用で開き、RAM-COWをRQ0へ接続。ゲストシングルユーザシェル成功。
2. 無駄なSD再読込を解消。初回は本今回のclean span一括read / dirty RAM直読だけで十分。
3. 実動作で起動所要時間、SD読み待ち、連続LBAアクセス、キャッシュヒットを**通常ログに集計**。ベンチ専用ビルド不要。
4. 有益であれば小さなPSRAMのclean-sector read cache と安全なread-aheadを導入。COW書き込みによる無効化は明示する。メモリは32MiB PSRAM内で上限管理。
5. SD操作の非同期化やCore1へのRAM/CPU計算のオフロードは、実測上のボトルネックが残った場合だけ。

## Core1を使うべきとき

キャッシュ検索・圧縮解除・チェックサム・大量のデータ整理など、**CPUが消費する処理がVAX実行を阻害**することが証明できた場合。Core1にはSDHOST、NuttXファイル記述子、C6電源・GPIO・SDIOレジスタ、SIMHのゲスト割込みを直接持たせない。AMP mailbox + buffer ownership + D-cache writeback/invalidate + cache-off guardの準備ができるまで実装を強行しない。

## 保護条件

- Pyxel main、進行中NETブランチ、既存R80、NuttX/SDMMC FIX10実機合格版は**変更しない**。
- 新SDの`QUASDISK.DSK`はread-only、ゲスト書込みは容量制限付きRAM-COWのみ。RAMはリセットで消える。
- C6 slot1とmicroSD slot0のSDHOSTロックは共通化。C6側からSDHOST全体のリセットはしない。
- NO FLASH / NO COM9 / NO SD WRITE。BSDのシングルユーザ`#`実機成功までは完了と記録しない。
