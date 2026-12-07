# R16 初回起動用コンソール・PSRAM修正

R15 FIX2 の native build PASS を保護。固定 ROM command の全バイトが dequeue されるまでは手動入力を遮断し、その後は既存 SIMH POSIX TTY の非ブロッキング入力へ復帰する。実機 TTY/termios は別途確認。ネイティブ app は強いボード PSRAM hook を必須とし、リンク後 nm で T 型を検証。通常起動ログに PSRAM、readonly disk/COW、RQ0 attach、KA630 boot begin を追加。BSD shell PASS とは別。

実機評価は NSH から `simhbsd`。既存の新規 FAT32 SD の `/mnt/QUASDISK.DSK` を読み取り専用で利用。R15 と同じ SPI3 SD、RAM COW、Core0、C6/XQ 無効。実機ブートローダー/パーティション適合は未確認。NO FLASH、main/Pyxel/R80 変更なし。
