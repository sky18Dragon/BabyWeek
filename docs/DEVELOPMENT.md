# Development workflow

## Toolchain

Use the original application: PlatformIO 6.1.19, `espressif32@6.11.0`, ESP-IDF 5.4.1, C++17; Python 3.12 and Pillow 11.3.0 for previews. See [setup evidence](BABYWEEK-SETUP.md). Do not generate a new CodeCraft project over this repository.

```sh
python3 -m venv build/python
build/python/bin/pip install -r requirements-dev.txt
PATH="$PWD/build/python/bin:$PATH" bash tools/run_host_tests.sh
python3 tools/check_markdown_links.py
PATH="$PWD/build/python/bin:$PATH" bash tools/ui_preview/render_all.sh build/ui_preview
pio run -e sticky-release -e sticky-debug -e sticky-power-test
git diff --check
```

The workspace path has no spaces; no mirror is needed. PlatformIO may need host permissions to access its installed cache and toolchain. Builds never imply upload. Outputs are ignored under `.pio/` and `build/`.

## Profiles

`sticky-release` is the low-log optimized firmware. `sticky-debug` and `sticky-power-test` retain upstream diagnostic flags. Two font-test profiles remain for display inspection. All SD diagnostic profiles and the SD backup validator have been removed.

The 25 host-check entries cover configuration codec/storage faults, three-key setup, dates/content, page hit geometry, display policies, scheduler, lifecycle and retained hardware-independent logic. Host storage tests use an NVS fake; they do not prove physical power-loss behavior. Render previews use actual C++ page functions and include both languages/orientations and all original detail weeks.

## Review and Git

Keep upstream history, use topic branches, make focused commits and review before merge. `feature/babyweek-only` is the approved implementation branch based on planning commit `33da24b`. Never push, publish, merge or flash without corresponding authorization. On macOS, authenticated Git/gh operations require a host environment with Keychain access; never print or override tokens.

## Device phase

Before writing, identify the actual board, serial port, Flash size and panel controller. Retained display code targets SSD1677; SSD2677 is unverified. No automatic NVS erase or SD migration. Record the exact firmware hash and perform [the physical checklist](pregnancy/hardware-regression-checklist.md). Record current, wake, rotation, touch and ghosting separately from host results.

Older S1/V1 power-loss procedures refer to removed SD firmware and must not be run against this candidate.
