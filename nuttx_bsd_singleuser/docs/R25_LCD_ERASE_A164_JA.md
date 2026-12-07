# R25 LCD destructive erase + A164

R22 LCD実機成功（ユーザー「うごきましたね」）: c7ea94ceffe89f47ef530bdd40a53b04164e3182 / run 47790258363 / artifact 16046633331 / BIN SHA256 9d2d63ca8b46d7b43dc704a7ea5b75fc27ff524922787888c67025841652991a / 1206544 bytes. /dev/fb0 ST7123 720x1280 RGB565, LCD terminal 1280x720 80x30, BSD root shell. 複数再起動、HP_SYS_HP_WDT_RESETもログにあるが手動操作との因果未確定。R22成功を保護。ユーザー報告: DELで文字情報は削除されるが画面に残る。R22はBS/DELでcolだけ減らしていた。R25はゲスト出力のBS/DELに限り空白セルとRGB565領域を再描画・更新。BS SPACE BS、CSI K も対応。これは簡易コンソールの破壊的BS仕様であり完全VT100ではない。

A164物理キーボード: X68KTab5 src/main.c の実機基準 Normal mode 0x6d/0x20/0xff, GPIO0 SDA/GPIO1 SCL, 5x14 matrix/Sym/Aa/Ctrl/Alt参照。NuttX I2C1 /dev/i2c1 に独立worker、hotplug、bounded poll、atomic SPSC queue、boot FIFO後に実SIMH pollへ1 byteずつ渡す。BS/DEL=127、矢印ANSI、Ctrl/Alt。USBシリアル継続。USB-A host HIDは未実装。A164取り付け時の画面回転・キーリピートは未実装。LCD・A164同時実機未検証。ソフトウェアキーボードなし。SD/COW/CPU維持。Wi-Fi保存仕様維持。
