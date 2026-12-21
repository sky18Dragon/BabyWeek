# BabyWeek internal configuration

No SD card is accessed. The pregnancy profile, device language and clock confirmation use the ESP-IDF NVS namespace `babyweek`, keys `cfg_a` and `cfg_b`. Legacy namespaces and card files are untouched. NVS initialization failures never trigger partition erase.

Each 32-byte canonical little-endian record contains BWK1 magic, schema version 1, profile/clock-confirmed flags, language, generation, LMP, due date, date-source flag, reserved zero bytes and FNV-1a corruption checksum. Dates and the original profile relationship are validated. This is corruption detection, not encryption or authentication.

Load chooses the greatest valid generation. A corrupt latest slot can recover the previous valid record without writing. A wholly missing config starts setup. Two corrupt recognized-format slots show RETRY or explicit SET UP AGAIN. Unsupported versions, oversized records and I/O failures show retry only and block writes. Generation exhaustion also refuses writes.

Save writes the other slot, commits, closes/reopens and compares the full record before reporting success. The previous slot remains intact. Publication of the new profile/language occurs only after success; a failure keeps the candidate editor visible. An ambiguous failure after commit may leave the new record recoverable on reboot; no transaction can promise it was not written.

Device time resides in the hardware RTC, not a continuously written Flash clock. The first explicit RTC confirmation records a flag in NVS. Later time edits write the RTC; cancelling before NEXT leaves it unchanged. Profile confirmation and language changes write config only when requested.

Optional [Wi-Fi sync](../WIFI-TIME-SYNC.md) stores the network, fixed UTC offset, last attempt day and last successful sync in `bw_time`. FORGET WI-FI clears that namespace only. It leaves the pregnancy profile and current RTC time in place. NVS encryption is disabled.

The NVS fake tests corruption, unsupported schema, write/commit/readback failure and generation limits. Actual power interruption and Flash faults remain on the [hardware checklist](hardware-regression-checklist.md).
