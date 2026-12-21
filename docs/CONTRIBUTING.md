# Contributing to BabyWeek

[Project overview](../README.md) · [English guide](README_EN.md) · [Development](DEVELOPMENT.md) · [Architecture](ARCHITECTURE.md)

## Report a problem

Open an issue in the repository that supplied your BabyWeek build. Include the firmware version or commit, build profile, board revision if known, power source, steps, expected result and what happened instead. For a display issue, mention orientation and refresh timing. For Wi-Fi, distinguish hotspot discovery, form submission, router connection and time sync.

Remove pregnancy dates, SSIDs, passwords, temporary hotspot keys, device identifiers and private URLs from screenshots and logs. Use synthetic dates for tests and examples.

## Make a change

1. Start from the BabyWeek branch you intend to target. Confirm the checkout contains the [BabyWeek specification](PROJECT-SPEC.md). Keep upstream history and create a focused topic branch.
2. Follow the [development guide](DEVELOPMENT.md) for the pinned PlatformIO and ESP-IDF environment. Preserve offline operation and the three-button setup path.
3. Keep display code in the page renderers and application state in the pregnancy task. Put hardware-independent rules in testable C++ modules. See the [UI contract](CLAUDE.md) for layout and refresh requirements.
4. Update public instructions when behavior changes. Keep the [Chinese](README_CN.md), [English](README_EN.md) and [Japanese](README_JA.md) pages consistent. Link to longer procedures using repository-relative paths.

## Check and submit

Run the checks relevant to your change from the repository root.

| Change | Checks |
| --- | --- |
| Documentation | `python3 tools/check_markdown_links.py`, `git diff --check` and a visual review of images and headings |
| Firmware | `bash tools/run_host_tests.sh` and `pio run -e sticky-release -e sticky-debug -e sticky-power-test` |
| Display | Also render both orientations and languages using the [preview instructions](DEVELOPMENT.md). Include before and after images in the pull request |
| Hardware | Record exact steps and observed behavior in the [hardware checklist](pregnancy/hardware-regression-checklist.md). Identify untested cases |

For asset changes, retain editable sources, provenance and the corresponding firmware assets. Keep local builds, generated preview directories and serial captures out of Git. Open a focused pull request with the motivation, checks performed and outstanding limitations. Hardware tests require an identified device, a verified partition layout and the owner's permission.
