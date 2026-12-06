# R14 — SIMH SCP変数cmd_timeとNuttX NSH関数cmd_timeの衝突解消（2026-12-07）

R13 Actions #47673471900 の実リンカーログ：
- 47ソースを含むRISC-VコンパイルPASS
- `.dram0.data` 内部SRAM超過は再発なし（高内部SRAM/.dram1.data＋外部PSRAM/.ext_ram.bssが成立）
- 未定義参照なし
- 唯一のリンクエラー:
  NuttX `apps/libapps.a(nsh_timcmds.c.o)`: function `cmd_time`
  SIMH `scp.c.o`: object `struct timespec cmd_time`
  → **multiple definition of cmd_time**。

R80原本scp.cのcmd_time定義・使用4か所を確認。すべて同一翻訳単位で完結し、
外部APIに依存しない。
CMakeでscp.cだけに `cmd_time=simhp4_scp_cmd_time` を追加。
ゲストVAXのROM/MMU/RQ/TTY、タイマ計算、NuttX側のcmd_timeには変更なし。
CMake回帰テストにマクロの存在チェックを追加。

次のR14 CIでNuttX全体ELFリンクと生成された成果物を判定。
実機BSDシングルユーザ `#` はまだ未確認。
NO FLASH / NO SD WRITE / NO COM9 / protected R80・Pyxel不変更。
