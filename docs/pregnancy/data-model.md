# Data model

`PregnancyProfile` retains last menstrual period, estimated due date and which input is primary. Existing 280-day calculation, calendar validation and progress semantics are unchanged; see [calculation](pregnancy-calculation.md).

`BabyWeekConfig` adds profile-present, clock-confirmed and language fields. Serialization is explicit rather than a compiler struct dump. See [record and persistence](storage.md).

`PregnancyFlow` separates saved profile from pending profile. Date editing cannot change the displayed saved progress until confirmation and successful storage. Clock values are injected through `PregnancyClockPort`. Weight and kick models/services are removed.
