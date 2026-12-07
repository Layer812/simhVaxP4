# R24 Physical keyboard only

ユーザー指示: ソフトウェアキーボードを廃止し、USBキーボードまたはTab5専用外付けキーボードを必須とする。R23タッチキーボードの実装は履歴に残すが、現行製品には含めない。R22 LCD mirror (c7ea94ceffe89f47ef530bdd40a53b04164e3182) のソースツリーへ戻し、R20/R21 実機成功部分を保持。80桁30行の画面を確保。USBシリアル保守コンソールは維持。タッチは後続のWi-Fi/電源管理などに限定。USB-A HIDとTab5 A164外付けキーボードは次工程の実装対象であり、R24で動作済みとはしない。物理キーのBS/DEL、CTRL、ESC、RET、TAB、矢印、修飾キーはBSD端末として処理する。自動起動・SD RO/COW維持。LCD実機とHALTは未確認。NO FLASH in CI。
