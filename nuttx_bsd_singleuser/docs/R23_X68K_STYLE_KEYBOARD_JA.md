# R23 X68KTab5方式のキーボード

ユーザー指定: 旧simhP4タッチキーボードは使いづらいのでX68KTab5方式にする。参照: Layer812/X68KTab5 main src/tab5_video.cpp blob ede4302fd40bfdc6b59cc855b406797cc09935f6 の buffered software keyboard。BSD向けの独立実装: JIS風配列・広いキー・SHIFT/CTRL状態・80バイト入力プレビュー・BSはローカル編集・SEND/RET+SEND・CLOSE。ASCII/制御文字を実VAX pollに1バイトずつ渡す。送信待ちがある場合は新規送信せずdraft保持。ROM FIFOは優先。LCD terminalは29行+最下段KEYBOARDボタン。USBコンソールは維持。ST7123 /dev/input0 非blocking、30ms間隔、タッチ座標はLCDの逆回転を仮定。実機で向き・タッチ・速度・画面確認が必要。FキーのX68000固有スキャンコードは移植せずBSD用ESC/TAB/制御キーに変更。R22 build PASS未実機。R23 build未確認、電源管理未実装。
