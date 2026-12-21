# Development workflow

## Toolchain

BabyWeek uses PlatformIO Core 6.1.19, `espressif32@6.11.0`, ESP-IDF 5.4.1 and C++17. See the [board and build configuration](../platformio.ini) and the [toolchain setup record](BABYWEEK-SETUP.md). The Seeed CodeCraft example uses a separate ESP-IDF version.

Run these commands from the repository root with Python 3.12, Bash, Git and a C++17 host compiler. If `pio` is already installed, you can skip installing PlatformIO into the virtual environment. The [Python requirements](../requirements-dev.txt) pin Pillow for previews.

```sh
python3 -m venv build/python
build/python/bin/pip install platformio==6.1.19
build/python/bin/pip install -r requirements-dev.txt
export PATH="$PWD/build/python/bin:$PATH"
bash tools/run_host_tests.sh
python3 tools/check_markdown_links.py
bash tools/ui_preview/render_all.sh build/ui_preview
pio run -e sticky-release -e sticky-debug -e sticky-power-test
git diff --check
```

If PlatformIO reports a path error, try a checkout path without spaces. The application images appear under `.pio/build/<environment>/firmware.bin`. Open `build/ui_preview/index.html` to inspect the display previews. None of the commands above writes to the device.

For an existing checkout with generated `sdkconfig.sticky-*` files, update only `CONFIG_HTTPD_MAX_REQ_HDR_LEN=4096` to match `sdkconfig.defaults` in each active profile before rebuilding. The compile-time check prevents shipping the old 512-byte header limit. The Wi-Fi form body is still bounded at 512 bytes.

## Profiles

`sticky-release` is the low-log optimized firmware. `sticky-debug` and `sticky-power-test` retain upstream diagnostic flags. Two font-test profiles remain for display inspection. All SD diagnostic profiles and the SD backup validator have been removed.

The 27 host-check entries cover captive DNS responses, network list rendering, Wi-Fi form validation, time offsets and scheduling, configuration codec/storage faults, three-key setup, dates/content, page hit geometry, display policies, scheduler, lifecycle and retained hardware-independent logic. Host storage tests use an NVS fake; they do not prove physical power-loss behavior. Render previews use actual C++ page functions and include both languages/orientations and all original detail weeks.

## Review and Git

Keep upstream history, use topic branches, make focused commits and review before merge. `feature/babyweek-only` is the approved implementation branch based on planning commit `33da24b`. Never push, publish, merge or flash without corresponding authorization. On macOS, authenticated Git/gh operations require a host environment with Keychain access; never print or override tokens.

## Device phase

Before writing, identify the actual board, serial port, Flash size and panel controller. Retained display code targets SSD1677; SSD2677 is unverified. No automatic NVS erase or SD migration. Record the exact firmware hash and perform [the physical checklist](pregnancy/hardware-regression-checklist.md). Record current, wake, rotation, touch and ghosting separately from host results.

Older S1/V1 power-loss procedures refer to removed SD firmware and must not be run against this candidate.

## Sticky with 64 KiB legacy NVS

This tested unit originally ran Paper Tactics with a 64 KiB NVS at 0x9000, PHY at 0x19000 and a factory app at 0x20000. The default project upload starts at 0x10000 and would cut through the old NVS. **Do not use the default PlatformIO upload layout on this unit.**

The [device table](../partitions-sticky-64k.csv) keeps the old NVS under the label `legacy_nvs` and dedicates the unused 24 KiB at 0x1a000 to BabyWeek. The standard release app is written in place at 0x20000. ESP-IDF loads it from the factory partition. The original app is overwritten. This alternate table is specific to the verified layout and does not change the default build.

### Identify the layout before writing

Set `IDF_PATH` to the installed PlatformIO ESP-IDF 5.4.1 framework directory and `STICKY_PORT` to the verified serial device. Use the PlatformIO esptool installation. The following commands read the chip and table, then generate a local reference for comparison. Opening the serial device can reset this board.

```sh
mkdir -p build/device-test
esptool.py --chip esp32s3 --port "$STICKY_PORT" flash_id
esptool.py --chip esp32s3 --port "$STICKY_PORT" read_flash 0x8000 0xc00 build/device-test/current-table.bin
python3 "$IDF_PATH/components/partition_table/gen_esp32part.py" build/device-test/current-table.bin
python3 "$IDF_PATH/components/partition_table/gen_esp32part.py" --flash-size 32MB partitions-sticky-64k.csv build/device-test/partitions.bin
python3 "$IDF_PATH/components/partition_table/gen_esp32part.py" build/device-test/partitions.bin
```

If the tables already match and the bootloader is compatible, skip directly to the [application-only upgrade](#application-only-upgrade-for-an-already-converted-unit). A different layout requires a separate review.

### First installation on the verified legacy layout

Only proceed with explicit authorization after confirming the original 64 KiB NVS layout described above, the unused 24 KiB gap, 32 MB flash capacity and the exact images. This operation replaces the bootloader, partition table and factory application.

```sh
esptool.py --chip esp32s3 --port "$STICKY_PORT" --baud 921600 --before default_reset --after hard_reset write_flash -z --flash_mode dio --flash_freq 80m --flash_size 32MB 0x0 .pio/build/sticky-release/bootloader.bin 0x8000 build/device-test/partitions.bin 0x20000 .pio/build/sticky-release/firmware.bin
```

Check all three verification messages and watch the UART at 115200 for the correct partition, version, ready state and completed display refresh. Opening the USB serial device may reset this board even with DTR and RTS deasserted. Finish edits before reconnecting the monitor.

### Application-only upgrade for an already converted unit

Re-identify the port and chip, check the 32 MB flash and confirm the running partition table matches the generated device table byte for byte. Only on a matching device with an existing compatible bootloader and explicit authorization, run the following chain. A mismatch must stop the upgrade.

```sh
esptool.py --chip esp32s3 --port "$STICKY_PORT" read_flash 0x8000 0xc00 build/device-test/current-table.bin &&
cmp build/device-test/partitions.bin build/device-test/current-table.bin &&
esptool.py --chip esp32s3 --port "$STICKY_PORT" --baud 921600 --before default_reset --after hard_reset write_flash -z --flash_mode dio --flash_freq 80m --flash_size 32MB 0x20000 .pio/build/sticky-release/firmware.bin
```

Expect a single hash verification. Confirm version, profile load and display refresh on UART. See [3.1.2 validation](WIFI-TIME-SYNC.md).
