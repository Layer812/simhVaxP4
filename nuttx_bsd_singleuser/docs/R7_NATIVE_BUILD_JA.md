# R7 — NuttX ESP32-P4/Tab5 実クロスビルド構成 (2026-12-07)

R4からR6までのホスト試験から前進し、R80由来の47ソースをESP32-P4向けRISC-VコンパイラでビルドするGitHub Actionsを用意。

## 固定した入力

- NuttX 1eedefaeb0fd1b89a091c7f5b0860b4b624beb7b
- NuttX apps 5879808b8ee175d9a3e77954014c38aef8ee8019
- R80原本47ソース：R4 SHA照合を通ったステージのみ
- NuttX ESP32-P4 Tab5 nshから分離したbsd_singleuserボード構成
- 外部PSRAMユーザーヒープ、MM_KERNEL_HEAP分離が必須

## 実装

prepare_r7_native_workspace.py は独立したNuttX/appsクローン内にのみ新規ボード設定、external/simhbsdアプリ登録を生成し、git SHAの違いや出力の上書きを拒否する。
R6で増えたソースと必須構成をtest_nuttx_cmake.pyへ反映。
GitHub Actionsがまずapps_simhbsdの47ソースをクロスコンパイルし、その後NuttX全体をリンクする。

## 合格判定

Actionsが成功するまでネイティブビルドPASSとは主張しない。実機のKA630 ROM診断、RQ/MSCP、4.3BSDシングルユーザ # プロンプトは別の合格条件。
NO FLASH、NO SD書込み、COM9未使用。Pyxel側と歴史的R80ブランチを変更しない。
