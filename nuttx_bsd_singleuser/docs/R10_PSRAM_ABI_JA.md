# R10 — NuttX外部PSRAM ABI直結、ESP-IDF sdkconfig依存を排除（2026-12-07）

R9 Actions #47671030373 はR4ステージとNuttX CMakeをPASS、
RISC-Vの58/62翻訳単位まで到達したが、
`esp_compiler.h:9:10: fatal error: sdkconfig.h` で停止。

NuttXのesp_allocateheap.cはesp-hal-3rdpartyのPSRAM関数を使用するが、
外部アプリがESP-IDF向けのヘッダー一式をincludeすると sdkconfig.h の
依存を引き込む。空の偽sdkconfig.hは生成しない。

R10はソース本体の2つのHAL includeを削除し、以下の宣言のみNuttX専用コードに置く：
- `bool esp_psram_is_initialized(void);`
- `uintptr_t esp_psram_extram_vaddr_start(void);`
- `uintptr_t esp_psram_extram_vaddr_end(void);`

この3関数の戻り値と引数は固定されたesp-hal-3rdparty
cf95a27f2aa263d77c7a8d7f56007abfc899fc47 の正式ヘッダーで個別に確認済。
必要な実体はNuttXのarch/HAL提供に限定し、別実装や弱い代替は禁止。
この変更はゲストのCPU/MMU、メモリ使用契約、RQ、COW、ROM、TTYに一切影響しない。

再ビルドの評価はコンパイル/最終ELFリンク/実機BSD `#` を分離。
NO FLASH / NO SD WRITE / NO COM9。
