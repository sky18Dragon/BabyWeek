# BabyWeek physical acceptance — in progress

After the software baseline, the user authorized replacing the original application without backup. See [the device record](../BABYWEEK-VALIDATION.md#device-trial) for the exact build and layout. Host tests and historical firmware logs do not count as observations of this build.

Record device revision, SSD1677/SSD2677 panel controller, Flash capacity, serial port, exact commit and firmware SHA-256, supply, battery state and local time. Confirm driver compatibility before writing. Preserve NVS/SD unless separately authorized otherwise.

| Check | Actual observation | Result |
| --- | --- | --- |
| Flash and repeat startup | Three verified writes. Two starts reached ready and completed the first full refresh in 1,957 ms each. | Pass |
| Touch initialization | Ready on four boots including wake. Two required one retry after an invalid geometry read. | Pass with retry |
| No-SD startup, setup, save, reset and wake | User confirmed no SD card throughout the trial and restored home page. | Pass |
| Entire setup exclusively with physical buttons | Field navigation verified. Exclusive button use for every step not confirmed. | Partial |
| Key identity/timing and top double-click; touch unavailable fallback | User confirmed side and top key response on the time editor. Double-click and fallback remain open. | Partial |
| Save/reboot persistence and cancel without changing values | User confirmed restored dashboard. Config loaded after reset and again on wake. Cancellation still open. | Partial |
| Power interruption at write/commit/readback, recovery/error presentation | — | Pending |
| Invalid RTC, battery removal, manual forward/backward time correction | Low-voltage flag rejected on both starts. User set the clock. No invalid flag on subsequent restart. Battery removal and date boundary checks remain open. | Partial |
| Phone setup and RTC sync on 3.1.2 | [Device log summary](../WIFI-TIME-SYNC.md#验证记录) confirms scan, form submission, RTC write and successful readback. The user saw the success message. | Pass on retest |
| Repeat Wi-Fi failure and long offline operation | One connection failure reported. The cause was not reproduced or identified. | Pending |
| Midnight rollover / 00:01 scheduled wake with one daily event | — | Pending |
| Portrait/landscape, rotation during unsaved editing, both languages | User confirmed rotation in the time editor. Both IMU transitions logged. Language switch untested. | Partial |
| All three pages and original touch targets | User confirmed all three pages via side keys. Touch opened settings and returned home after wake. Detail hit regions still open. | Partial |
| Sleep chord blocked during editing; battery idle and USB behavior | — | Pending |
| Manual sleep and top-key wake | USB power. Two-second chord detected, deep sleep entered, EXT1 wake on GPIO4 and restored configuration confirmed by logs and user. | Pass |
| Saved orientation and automatic return to sleep | — | Pending |
| Display BUSY/failure recovery and wake input | — | Pending |
| Refresh latency, residual image and cleanup after repeated updates | Logged partial refreshes of 896–946 ms and full page refreshes of 1,916–1,979 ms. Ghosting not assessed. | Partial |
| Active/deep-sleep current, charging and battery indication | — | Pending |
| Existing SD/legacy namespaces unchanged after operation | — | Pending |

Do not publish battery-life or panel-compatibility claims from compilation alone.
