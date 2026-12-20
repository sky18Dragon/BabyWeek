# BabyWeek

Offline-capable pregnancy-week display for **Seeed Studio reTerminal Sticky**, derived from [Pregnancy Journal](https://github.com/sky18Dragon/Pregnancy-Journal).

**3.1.2** adds [optional Wi-Fi clock sync](docs/WIFI-TIME-SYNC.md). See the [3.0 baseline](docs/BABYWEEK-VALIDATION.md) and [verified 64 KiB legacy NVS layout](docs/DEVELOPMENT.md#sticky-with-64-kib-legacy-nvs) before upgrading this unit.

## Features

- Original Baby Week dashboard, stipple illustrations, 40-week grid, Baby and Mom detail pages.
- Original portrait (480×800) and landscape (800×480) layouts, Chinese/English, touch and IMU rotation.
- Three-button setup of device time and due date or last menstrual period; confirmation before saving pregnancy data.
- Internal versioned NVS configuration, alternating slots and verified save. **No SD card required.** No account required.
- Under Settings → Wi-Fi Time Sync → Set Up Wi-Fi, join the temporary network on your phone and select your home network from the scan list in the sign-in window. Open `http://192.168.4.1` if needed. Set the fixed UTC offset (default +08:00). Sync runs once daily at 00:01 and the RTC keeps running offline.
- RTC-based daily update around 00:01 and existing e-paper sleep behavior. Power consumption and device compatibility still require hardware validation.

Weight tracking, kick counting, the launcher, app-switch gestures and SD repositories have been removed. Existing SD files are neither imported nor modified. First boot requires a new configuration. Legacy application IDs remain reserved.

## Controls

| Page | Top key | Physical side keys |
| --- | --- | --- |
| Dashboard / Baby / Mom | Single: home. Double on dashboard: settings | Previous / next page |
| Settings / date source / confirmation | Activate highlighted item | Move selection |
| Date/time editor | Next field; activate NEXT or CANCEL when selected | Adjust field; at NEXT/CANCEL navigate to fields/actions |

In editors, pressing the top key past the last field selects NEXT. The lower side key then selects CANCEL (when available); the upper side key returns to the last field. No touch is required. Touch retains the numeric keypad and original browsing targets. Input received during a display refresh is discarded to avoid accidental repeated actions.

Hold both side keys for two seconds to sleep on a stable screen. Editors and unsaved/error states veto sleep. On battery, week pages sleep after about 60 seconds of inactivity; settings use 180 seconds. USB disables automatic idle sleep. Wake with the top key. Screen rotation updates after wake/while awake, not continuously during deep sleep.

## Build and verify

Use PlatformIO with `espressif32@6.11.0`, ESP-IDF **5.4.1**, C++17. The separately downloaded Seeed example uses a different SDK and must not replace this application's toolchain.

```sh
python3 -m venv build/python
build/python/bin/pip install -r requirements-dev.txt
PATH="$PWD/build/python/bin:$PATH" bash tools/run_host_tests.sh
python3 tools/check_markdown_links.py
PATH="$PWD/build/python/bin:$PATH" bash tools/ui_preview/render_all.sh
pio run -e sticky-release -e sticky-debug -e sticky-power-test
```

Build output is `.pio/build/<environment>/firmware.bin`; host previews are in `build/ui_preview/index.html`. These are ignored local artifacts. Do not flash before checking the actual panel controller, Flash size and serial port. The retained driver targets SSD1677; SSD2677 compatibility is unverified.

## Documentation and license

- [中文说明](docs/README_CN.md) · [日本語](docs/README_JA.md)
- [Approved scope](docs/BABYWEEK-REFACTOR-PLAN.md) · [Architecture](docs/ARCHITECTURE.md) · [Development](docs/DEVELOPMENT.md)
- [Storage](docs/pregnancy/storage.md) · [Device checklist](docs/pregnancy/hardware-regression-checklist.md)
- [License](LICENSE) and existing asset/font license notices are retained.

Upstream four-app/SD design documents remain as explicitly marked historical references. They do not describe this firmware. BabyWeek displays the existing date calculation and informational content; it does not provide diagnosis.
