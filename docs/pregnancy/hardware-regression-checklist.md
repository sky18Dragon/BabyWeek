# BabyWeek physical acceptance — pending

No device was flashed or erased for the 2026-12-04 refactor. Fill observations only after explicit authorization. Host checks and original firmware logs do not satisfy this table.

Record device revision, SSD1677/SSD2677 panel controller, Flash capacity, serial port, exact commit and firmware SHA-256, supply, battery state and local time. Confirm driver compatibility before writing. Preserve NVS/SD unless separately authorized otherwise.

| Check | Actual observation | Result |
| --- | --- | --- |
| No-SD cold boot and all setup using only three keys | — | Pending |
| Key identity/timing and top double-click; touch unavailable fallback | — | Pending |
| Save/reboot persistence and cancel without changing values | — | Pending |
| Power interruption at write/commit/readback, recovery/error presentation | — | Pending |
| Invalid RTC, battery removal, manual forward/backward time correction | — | Pending |
| Midnight rollover / 00:01 scheduled wake with one daily event | — | Pending |
| Portrait/landscape, rotation during unsaved editing, both languages | — | Pending |
| All three pages and original touch targets | — | Pending |
| Sleep chord blocked during editing; battery idle and USB behavior | — | Pending |
| Top-key wake, saved orientation and automatic return to sleep | — | Pending |
| Display BUSY/failure recovery and wake input | — | Pending |
| Refresh latency, residual image and cleanup after repeated updates | — | Pending |
| Active/deep-sleep current, charging and battery indication | — | Pending |
| Existing SD/legacy namespaces unchanged after operation | — | Pending |

Do not publish battery-life or panel-compatibility claims from compilation alone.
