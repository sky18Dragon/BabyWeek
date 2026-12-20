# Page structure

First use: ClockSetup → SourceSetup → DateSetup → ConfirmProfile → Dashboard.

Normal boot: internal config + valid RTC → Dashboard. Missing clock confirmation or invalid RTC → ClockSetup. Corrupt/unsupported/unreadable config → StorageError.

Dashboard ↔ Baby ↔ Mom is the three-key browsing cycle. Touch targets retain their original behavior. The original dashboard menu now opens Settings. Double top-click on Dashboard also opens Settings.

Settings contains clock, pregnancy date source, language, display clean refresh, Wi-Fi time sync and home. Double top-click in ClockSetup also opens Wi-Fi. Its options are temporary phone setup, sync now, forget (with cancel selected by default) and back. See [phone setup](WIFI-TIME-SYNC.md).

DateSetup cancellation returns to SourceSetup; SourceSetup cancellation returns home when already configured. Confirmation cancellation returns to editing without saving. Clock cancellation preserves the original time until NEXT writes the RTC.

StorageError offers RETRY. When both records are invalid in the recognized format, SET UP AGAIN explicitly begins fresh setup; no automatic erase occurs. Unsupported schema and I/O errors offer retry only.

Layout, hit targets and button focus are rendered from the same page definitions for 800×480 and 480×800. See [controls](README_CN.md).
