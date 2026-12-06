# R13 — リンカマップ実測に基づくTab5 SRAM/PSRAM分離 (2026-12-07)

## R12の実測
Actions #47672667625では47ソースコンパイルPASS。
R10までの全未定義参照(setjmp/longjmp, ROMFS, system, R71 guestnet)はR12で再発せず。
最後の唯一のfatal:
`nuttx section '.dram0.data' will not fit in region 'sram_low'`
`region 'sram_low' overflowed by 267736 bytes`。

リンクマップ大きなBSS:
- MMU stlb / ptlb 32KiB × 2
- QBA qb_map 32KiB
- IO iodispW/R, iodibp 16KiB × 3
以上だけで144KiB。ほかにもSIMH静的データ多数。

## NuttXの正式配置機構
NuttX pinned 1eedefa... のESP32-P4リンクは
低内部SRAM `.dram0.data` / `.dram0.bss`、
高内部SRAM `.dram1.data`、
外部PSRAM `.ext_ram.bss` を用意済。
`CONFIG_ESPRESSIF_SPIRAM_ALLOW_BSS_SEG_EXTERNAL_MEMORY=y`で外部BSSのゼロ初期化も有効。
固定HAL cf95a27... の `esp_psram_extram_vaddr_start` は
外部BSSサイズ分を通常のPSRAMヒープから除外するため、
16MiBゲストRAM・COWと静的BSSが重複しない。

R13で一時チェックアウト中のNuttXリンクスクリプトに、
`libapps_simhbsd.a` 所属の初期化済 `.data` だけを高内部SRAMへ、
同ライブラリのゼロBSSだけをPSRAMへ転送する。
他のlibc/arch/kernel/NuttXやR80原本は変更しない。
正確なアンカー数を検証し、ズレ・二重適用はfail-closed。
Pin SHAを検査し、一時NuttXチェックアウト内だけに適用。Git履歴と保護基準は不変。

同じ通常ActionsビルドでESP32-P4 ELFリンク・リンカマップ生成を試行し、
失敗時にもMAPを保存する。ホスト用独立テストは配置文字列と改変防止だけ検査。
**実機PSRAM初期化・4.3BSD # プロンプトは未確認。NO FLASH / NO SD WRITE / NO COM9。**
