# R20 Quasijarus 7-bit console

R19 実機: KA630 self-test, automatic BOOT/R5:2 DUA0, /vmunix, Quasijarus kernel, UDA0 RA82, root ra0a 成功。clock lost 6337 days の後に文字化け。シェル未確認。

使用ディスクの固定取得元 narukeh/4.3BSD-Quasijarus commit 1e1785f1933c5393890301eb354250a05c155b3f の vax.ini, vax_better.ini, boot.ini, init.ini は TTI/TTO 7B を明示。R19 は両者 8B のまま。R20 は生成される NuttX vax630_stddev の初期フラグのみ 7B に変更し、stock sim_tt_inpcvt/sim_tt_outcvt による上位ビット処理を利用する。FIFO, CPU, timer, RQ, SD, PSRAM, USB termios TCSANOW, autoboot を変更しない。パリティが文字化けの有力原因だが、実機の生バイトおよびシェル到達は未確認。時計警告、ROM SHA warning は別問題として残る。
