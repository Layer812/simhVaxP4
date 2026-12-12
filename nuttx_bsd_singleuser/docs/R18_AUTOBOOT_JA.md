# R18 自動起動

R17 実機 NSH banner 到達版を維持し、固定 NuttX apps の nsh_session.c に SHA-1 Git blob 検証付きで最小の変更を加える。通常のローカル対話セッションで入力ループ直前に `nsh_parse(vtbl, "simhbsd")` 相当を一度だけ実行する。既存 NSH builtin の foreground wait と設定済み 32768 byte stack/priority を利用し、終了すれば通常 NSH 入力へ戻る。実行中に競合する別 NSH 入力タスクを作らない。起動がハングした場合の強制停止機能は追加しない。SD/ROMFS/NVS/ネットワーク/CPU/RQ/PSRAM の実装を変更しない。CI で source gate、実リンクと文字列を検査。実機 BSD は未確認。NO FLASH。
