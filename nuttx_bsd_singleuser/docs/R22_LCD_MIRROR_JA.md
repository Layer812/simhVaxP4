# R22 LCD mirror / Backspace

R21実機 root shell, ls, pwd 再確認。BS未解決、HALT未確認。R22は固定NuttX ST7123 LCD構成を追加し、USBコンソール出力を80x30/16x24ピクセル文字のRGB565画面にミラーする。720x1280物理面はソフト回転。FB不在/更新失敗でUSB継続。LCD電源/DSI初期化失敗でSD処理まで進む。R20/R21 CPU、ディスクRO/COW、FIFO、自動起動は維持。フォントはpublic domain font8x8 basic blob 125cf165c93f0bcf954d570aa6e3c84d9b6bacf4。ANSI完全対応、タッチ、電源断は未実装。Windows一体CMD側でもBS→DELを適用する予定。実機表示方向、フレームバッファ確保と性能は未確認。
