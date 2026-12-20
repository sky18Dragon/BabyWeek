# BabyWeek agent guide

Current product: offline-capable Baby Week display on reTerminal Sticky. Version 3.1.2 adds user-approved [Wi-Fi time sync](WIFI-TIME-SYNC.md). Keep the network optional and independent of the pregnancy profile. Read the approved [plan](BABYWEEK-REFACTOR-PLAN.md), [validation](BABYWEEK-VALIDATION.md), [architecture](ARCHITECTURE.md), [UI contract](CLAUDE.md) and [development workflow](DEVELOPMENT.md).

## Boundaries

- Preserve original pregnancy dashboard, Baby/Mom content, portrait/landscape and language behavior.
- Pages render/hit-test only. Application owns flow, RTC and NVS. Coordinator owns queued key routing, lifecycle, rotation and deep sleep.
- Preserve sensor I2C and shared SPI2 ownership, pins, display/touch drivers and partitions.
- Use versioned, bounded, validated internal `babyweek` NVS records. No SD dependency, silent erase or old-data migration.
- Preserve retired StickyAppId numeric values; no cross-app calls or launcher.
- Keep health content informational; no diagnostic or treatment promises.
- Use the existing PlatformIO / ESP-IDF 5.4.1 application toolchain. The Seeed reference's 6.0.2 is a separate example.

## Verification

Run `tools/run_host_tests.sh`, `tools/check_markdown_links.py`, and all release/debug/power-test builds for firmware changes. Render actual UI functions after UI changes, inspect both layouts/languages, check no missing glyphs, text clipping or target overlap. Use `ui_tokens` and the existing font generator for genuinely new glyphs.

Record physical observations only after authorized device writes and the [hardware checklist](pregnancy/hardware-regression-checklist.md). Host tests, native builds, previews and historical device reports are different evidence classes.

Work on topic branches with focused commits, review before merge, and keep personal dates, logs, toolchains and generated output out of Git. No push/publish/merge/flash without authorization. The original SD-only and four-app requirements are superseded by the user's approved BabyWeek scope.
