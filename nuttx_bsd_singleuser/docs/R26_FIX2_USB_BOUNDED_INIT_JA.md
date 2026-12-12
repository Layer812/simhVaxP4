# R26 FIX2 — USB初期化の停止防止

FIX1 native build PASS (run 47845159546, artifact 16069249695). TinyUSB DWC2 初期化のAHB idle、core reset、FIFO flush、host mode switchに無期限待機があったため、固定ソースの該当3ファイルだけをステージ時に厳密照合し、各待機を250ms・task sleep付きの失敗返却へ変更。deinitも同様。初期化失敗時はUSBのみを無効化しHS IRQ/clockを解放、HS reset、VBUSを事前にOFF。部分初期化でTinyUSB内部状態が残った場合は同一bootで再起動しない。R25 A164・LCD・COM9・VAX/SD経路は維持。

重要: 実行中ISRやチャネル待機は今回変更していない。全ハングを防止する保証はない。VBUS極性/物理配線/UTMI/認識は未実機。FIX2はnative buildと実機評価前の安全化でありUSB実機PASSではない。
