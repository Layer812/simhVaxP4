# R11 — ネイティブコンパイルPASS後のリンク修正 (2026-12-07)

R10 GitHub Actions #47671588444 で47ソースを含むNuttXアプリ実RISC-VビルドPASS。
最終リンクのみFAIL。ログの実エラー：
- setjmp/longjmp undefined — 固定NuttXのRISC-V純正arch_setjmp.SはCONFIG_ARCH_SETJMP_H=yを要求する。
- system undefined — 依然未対処、次の独立ゲート。ホスト側SCP spawnでのみ使用。実機first-shellにPOSIX shellは不要。
- romfs_img, romfs_img_len undefined — NSHのCONFIG_ETC_ROMFS=yはビルドに同梱しない別の/etcイメージを要求。R11はこの設定を外す（ゲストSDの読み込みとは独立）。
- r71_guestnet_write/read undefined — XQ/C6オフの初回起動専用に正規R80ヘッダーの型に準じ、送信false・受信0のNuttX-only ABIを実装。偽の成功は禁止。
- region sram_low overflow 268232 bytes — 本質的なメモリ容量問題。手当たり次第のSRAM/PSRAMアドレス変更はしない。NuttXリンカマップの上位割当を同じActionsジョブで出力する。

元の47ソースとR80本体は不変。シングルユーザの#プロンプト未確認。
NO FLASH, NO SD書込み, COM9未使用, Core0主体, Core1未使用。
