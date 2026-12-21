# BabyWeek for reTerminal Sticky

[中文首页](../README.md) · [日本語](README_JA.md) · [Changelog](CHANGELOG.md)

BabyWeek 3.1.2 turns a **Seeed Studio reTerminal Sticky** into an offline pregnancy-week display. Set a due date or the first day of the last menstrual period once. The device uses its hardware clock to update the week number, 40-week grid and [stipple illustration](../assets/pregnancy/week-plates/README.md). The side keys open the Baby and Mom pages.

The interface supports English and Simplified Chinese, touch, physical keys and automatic rotation between landscape (800 × 480) and portrait (480 × 800). No account, SD card or internet connection is required for everyday use.

## First use

1. Set the device clock. Adjust each field with the side keys and press the top key to advance. Select NEXT to apply. For network time, double-click the top key in the clock editor.
2. Enter either the estimated due date or the first day of the last menstrual period.
3. Review the summary and select SAVE. The device verifies the saved profile before opening the dashboard.

BabyWeek is derived from [Pregnancy Journal](https://github.com/sky18Dragon/Pregnancy-Journal). The weight tracker, kick counter and launcher have been removed. Enter dates again when migrating from the SD-based firmware. Old card files remain untouched.

## Controls

| Screen | Top key | Side keys |
| --- | --- | --- |
| Dashboard, Baby or Mom | Press to go home. Double-click on the dashboard for settings | Previous or next page |
| Menu or confirmation | Activate the highlighted item | Move the selection |
| Date or time | Advance to the next field or activate NEXT or CANCEL | Adjust the value or move between actions |

Wait for the e-paper refresh to finish before pressing another key. On a stable browsing page, hold both side keys for two seconds to sleep. Press the top key to wake. Rotation resumes after wake.

## Optional Wi-Fi time sync

1. Choose **Settings → Wi-Fi Time Sync → Set Up Wi-Fi**. Join the temporary `BABYWEEK-XXXX` network on your phone using the password shown on the display. Stay connected even if the phone reports no internet access.
2. Open the sign-in prompt or visit `http://192.168.4.1`. Select your encrypted 2.4 GHz home network, enter the password and choose a fixed UTC offset. The default is UTC+08:00. Adjust manually for daylight saving time.
3. Submit the form. The hotspot closes. Check the Sticky for **TIME UPDATED**. If the connection fails, reopen setup and check the network and password. If the time server is unavailable, select **SYNC NOW** after internet access returns.

The device attempts one automatic sync daily at 00:01 local time. The RTC keeps time offline. FORGET WI-FI removes the saved network and sync history while retaining the pregnancy profile. Network and profile data use separate [internal storage](pregnancy/storage.md). NVS encryption is disabled. The sync service does not send pregnancy data.

## Build and verification

Use PlatformIO with `espressif32@6.11.0`, ESP-IDF 5.4.1 and C++17. Run `pio run -e sticky-release` from the repository root. The application image is `.pio/build/sticky-release/firmware.bin`.

> [!WARNING]
> Check the serial port, panel, flash size and partition table before flashing. The default application offset of `0x10000` overlaps storage on the tested 64 KiB legacy NVS layout, which uses `0x20000`. Follow the [layout-specific instructions](DEVELOPMENT.md#sticky-with-64-kib-legacy-nvs).

One Sticky passed the [no-card and controls trial](BABYWEEK-VALIDATION.md#device-trial) and [3.1.2 phone setup and RTC sync](WIFI-TIME-SYNC.md#验证记录). Overnight wake, extended offline operation, battery life and SSD2677 compatibility remain unverified.

## Support and license

See the [development guide](DEVELOPMENT.md) and [contributing guide](CONTRIBUTING.md). For a reproducible issue, provide the firmware version, power source, steps and observed behavior. Remove pregnancy dates, credentials, device IDs and network names from logs and photos.

The project retains the [MIT license](../LICENSE). See the [Noto CJK notice](../third_party/noto-cjk/PROJECT-NOTICE.md), [Bebas Neue notice](../assets/fonts/bebas-neue/README.md) and [illustration credits](../assets/pregnancy/week-plates/README.md). Content is informational and does not provide a diagnosis.
