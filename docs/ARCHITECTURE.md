# BabyWeek architecture

```text
app_main -> original board/device initialization -> sticky_app coordinator
  -> single registry entry: Pregnancy
  -> pregnancy_app task -> PregnancyFlow -> original date/content services
                       -> BabyWeekConfig -> ESP-IDF NVS
                       -> page renderers -> Canvas -> display driver
```

The coordinator owns physical key routing, orientation pause/resume and deep sleep. It queues timestamped keys; it does not mutate the page flow. The pregnancy task owns configuration, RTC access, flow, touch hit testing and normal display refresh. Rotation pauses the task before sharing the canvas and resumes the same unsaved editor state.

Pages are hardware-independent render/hit-test functions. All old Baby Week content and rendering assets remain. Settings, confirmation and recovery belong to the same application. No app-to-app calls or launcher remain. The small registry/manager/lifecycle interfaces remain; retired IDs are not renumbered.

`babyweek_config_record.cpp` defines the portable record codec. `babyweek_config.cpp` alone handles NVS, synchronously on the pregnancy task. The coordinator cannot enter sleep during edits, writes, failed display refreshes or queued input. No SD worker, migration, repository, mount or unmount is part of the application.

The coordinator schedules one daily 00:01 event with the existing 15-second lead. The application checks the RTC every second while showing week pages and renders only when the day changes or the clock becomes unavailable. Drivers, shared SPI/I2C contracts and partition layout are unchanged.

See [storage](pregnancy/storage.md), [refresh](pregnancy/eink-refresh-strategy.md) and [validation](BABYWEEK-VALIDATION.md).
