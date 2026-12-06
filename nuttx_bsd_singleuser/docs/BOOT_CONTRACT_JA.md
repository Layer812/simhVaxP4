# NuttX / MicroVAX II / 4.3BSD — シングルユーザ固定起動仕様

## 今回確定したこと

- Tab5 ESP32-P4 上で NuttX をホストOS、軽量SIMH KA630/MicroVAX II をゲストCPUにする。
- BSDは 4.3BSD Quasijarus。**起動は常にシングルユーザ**。マルチユーザへの自動移行禁止。
- ゲストROMコンソールの起動コマンドは **`BOOT/R5:2 DUA0`**（ASCII 15バイト、末尾CR）。
- RQ0はSIMH RA82に設定し、新しいSDの `/mnt/QUASDISK.DSK` に接続。
- 旧R80はROM BDR の 5→4→3→8 の後、ホストFIFOの消費確認とともに起動コマンドを1回投入した。NuttX移植でも**起動レジスタとタイミングの契約を保持**。旧FreeRTOSタスクをそのままNuttXに流用しない。
- CPU/QBA/RQ/時計は旧SIMH資産を利用。起動前に `sim_finit()` 相当のLittle Endian初期化を済ませる。R80で発生したSIMHディスク内16ビットバイト交換の回帰を再発させない。

## 新SDを先に用意する

- クリーンな配布済み Quasijarus (`narukeh/4.3BSD-Quasijarus`) の `.dsk.xz` をPCで展開し、旧実測の **622,932,480バイト / SHA256 `7b925c...`** と厳密比較する。
- USBやSD全体をディスクイメージで上書きせず、**FAT32のルートに `QUASDISK.DSK` ファイルとして配置**。
- NuttXは最初、SDを読み取り専用で `/mnt` にマウント。ROMファイルとDSKはGit・ファームウェアに含めず、利用者所有のメディアから読み込む。
- 「ディスクの作り直し」はまず既存の**インストール済みクリーンイメージを新SDへ復元**する方式。テープからの再インストールは別の高コスト工程として扱う。

## ゲストの書込みと合格境界

- BSDは起動中にルートディスクへ書込みを試みる。ホストのSDがread-onlyの時、単にRQ0をread-onlyにするだけでは起動を保証できない。
- SIMH RQ読み込み → COWにdirty sectorがあればそちら、なければ pristine DSKのread-only読み込み。
- SIMH RQ書込み → dirty sectorのRAM差分へ反映。**元DSKは永続的に不変**。
- COW容量超過・IO失敗はMSCP側へエラーとして返す。成功と偽らない。複数セクタの容量不足は部分適用しない。
- COWの保存は未実装。再起動で変更消失、必要なら初期クリーン状態から再試行する。
- 終端は実機の4.3BSDシングルユーザ`#`表示。ビルドやゲストROMコンソール表示だけでは完了としない。

## Pyxel側との切り離し

- 更新中のPyxel mainとNETブランチには一切commit/pushしない。
- pyxelM5で検証済みのSDMMC FIX10 / ST7123 AUTO R2などは**完成済みのAPIと実機ソース**を参照し、環境が安定するまでコードへ強制マージしない。
- C6はローカルシェルに不要。後でNuttXネットワーク層を統合する。ESP-IDF RAM-only C6スキャンPASSとNuttX本番TCP/IP PASSを混同しない。
- H/W操作やビルドの前に、SIMH/QBA/ディスク/TTYの依存を整理したうえで、一度に統合する。途中で診断専用フラッシュを繰り返さない。

## ホスト単体試験

- `tests/test_prepare_new_sd.py`: クリーン画像を厳密検査、上書き禁止、破損や余分なセクタ拒否。
- `tests/test_ramcow.c`: host disk immutable、dirty read/write、重複セクタ、容量・範囲ガード。
- `tests/test_singleuser_boot.c`: ROM用コマンドが正確に `BOOT/R5:2 DUA0\r` と一致。

**現時点の成果は設計・実装コンポーネント＋ホストテストまで。NuttX統合や実機BSD起動は未達。**
