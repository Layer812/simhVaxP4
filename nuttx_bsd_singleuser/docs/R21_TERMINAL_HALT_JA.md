# R21: Backspace and stopped-host reporting

R20実機成功基準: 4fadf84a25d7d8883b9aebcb745b570bdd0b26cf / run 47752759543 / artifact 16030926729. root shell ls/pwd/mail 実行成功。erase ^? に対して USB host BS (^H) が届くため、NuttX版 SIMH のローカル実入力だけ SCPE_KFLAG|010 → SCPE_KFLAG|0177 に変換する。ROM boot FIFO、他の制御コード、7B、VAX CPU、RQ、PSRAM、SD は保持。

run_cmd の STOP_HALT を正常なCPU停止として区別し、worker join、console close、RQ detach/COW release、guest RAM free/unbind が完了した場合のみ R21_VAX_HALTED_HOST_RESOURCES_RELEASED を表示する。STOP_HALT は sync 完了やBSD正常終了を保証しない。自動電源断はしない。COWは揮発性。

Tab5電源ボタンは外部PMS150G制御。公式仕様はダブルクリック電源断、長押しdownload mode。NuttX固定版のboardには電源ボタン通知APIが確認できない。ソフトウェアで物理電源ボタンを横取りできるとは保証しない。将来の画面内Shutdown操作と、OS終了確認後にPI4IOE5V6408 0x44 P4 PWROFF pulseを発生させる経路を分離する。電源断実装は次段階で、R21には含めない。ROM SHA/RTC warningは別問題。NO FLASH in CI。
