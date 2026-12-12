# R17: 実機 R16 FIX1 の init.rc エラー修正

実機報告では 0x2000 flash verified、NuttX banner、SD power、SPI3 /dev/mmcsd0 初期化まで到達。ROM SHA comparison failed は残存（ROM が続行して NuttX 起動、書込みハッシュ PASS とは別問題）。FAT mount、PSRAM guest allocation、BSD shell は未確認。

固定 Tab5 nsh defconfig は INIT_ENTRYPOINT=init_main と SYSTEM_NXINIT=y。R11 で ETC_ROMFS を外したため NXInit の /etc/init.d/init.rc が欠落し、init_parse_configs の失敗で main が終了する。R17 は直接 nsh_main を起動する設定に変更し NXInit を無効、NSH console 有効を明示する。CI の実 .config と ELF symbol で確認する。VAX・SD・PSRAM・ROM起動方式は R16 のまま。次回は USB NSH から simhbsd を実行。SD は変更しない。

R16 実機起動到達版を保護し、R17 はクロスビルドと実機確認を別判定。NO FLASH in CI。
