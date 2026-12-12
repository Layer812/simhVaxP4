# R12 — SIMHホストSPAWN無効化、BSDゲストシェルは維持（2026-12-07）

R10実リンカーログでは、SCPの補助機能spawn_cmdが呼ぶsystem()も未定義。
これは4.3BSDの仮想VAX内部のシングルユーザシェルとは別物。
NuttXのホストOSで外部シェルコマンドを実行しない。

R12では元のR80 scp.cを変更せず、この翻訳単位だけの
COMPILE_DEFINITIONSにsystem=simhp4_nuttx_system_disabledを追加。
新しいNuttX専用関数は常に-1/ENOSYSを返す。無断ホストコマンド実行は禁止。
47ソースのCPU/MMU/RQ/TTY・CRC/SHA保護はそのまま。

R11のNuttX純正setjmp.S有効化、ROMFS無効化、ゲストnet拒否、
SRAMのリンクマップ取得も維持。ビルドがPASSしなければ実機起動済としない。
NO FLASH / NO SD WRITE / NO COM9。
