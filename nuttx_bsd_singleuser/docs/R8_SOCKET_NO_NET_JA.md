# R8 — 初回シングルユーザ起動のSIMHネットワーク依存を排除（2026-12-07）

R7 GitHub Actions #47669858784 で実NuttX CMake configureはPASS、47ソースコンパイル中に旧SIMH sim_sock.cだけがNuttX初期設定にはない getservbyname/gethostbyname/getaddrinfoなどの名前解決APIで失敗した。

初回目標はXQ/C6なしで4.3BSDシングルユーザ `#` に到達すること。したがって host TCP/socket は一時的に無効化する。R8では47原本ソースのうちSIMHソケット翻訳単位のみNuttX専用 no-network ABI実装に差し替える。上位SIMHから接続要求があればENETDOWNで拒否。ポート解決もすべて拒否。ソケットを開かず、SD/Flash操作もしない。

R80のCPU/MMU、RQ/MSCP、ROM、TTI/TTOなどは原本維持。47ソースSHA-pin/厳密なステージ保護とXQ除外維持。

run_r8_sock_host.pyで原本sim_sock.hと同一ABIでホストコンパイルし、接続しないことを検証。GitHub Actions再実行でRISC-Vネイティブコンパイルと最終リンクを別々に合否判定する。実機BSD `#` はまだ未達。NO FLASH/NO SD書込み。
