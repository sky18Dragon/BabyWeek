> Historical upstream document. Four-app / SD descriptions and old device evidence do not describe or validate BabyWeek 3.0.0. Current scope: [BabyWeek plan](../BABYWEEK-REFACTOR-PLAN.md); current UI contract: [CLAUDE.md](../CLAUDE.md).

# Sticky Core Framework architecture

This page documents the framework boundary used by the current product. The
current user-facing feature inventory is maintained in
[`docs/pregnancy/current-functionality.md`](../pregnancy/current-functionality.md).

## Runtime ownership

`app_registry.cpp` is the composition root for four descriptors: Baby Week,
Weight, Kicks and Settings. Each descriptor supplies
start, pause, resume, sleep preparation, timeout and sleep-policy callbacks.
`StickyAppManager` validates IDs, starts Baby Week by default, switches apps,
and restores the previous app if activation fails. The coordinator in
`sticky_app.cpp` owns only framework input routing, launcher lifetime, app
persistence, deep sleep and display hand-off.

The coordinator never includes a concrete business page. New applications are
connected through the registry and remain independently testable.

## Device and display layers

Board power, charger, shared SPI, sensor I2C, GT911 touch, buttons, PCF8563 RTC,
BQ27220 battery, IMU, buzzer and the Seeed e-paper driver remain below the
runtime. Every app draws into the shared `Canvas`; the coordinator ensures only
one app owns it at a time. The launcher and all six apps follow the settled IMU
orientation. Each page selects a dedicated 800×480 landscape or 480×800
portrait composition from the logical canvas dimensions; touch hit regions are
resolved from the same layout geometry after `physical_to_logical()` mapping.

E-paper policy is coordinator/driver-owned: stable entry and sleep use full
monochrome refreshes, mutations use partial refreshes, and repeated fast
transitions trigger cleanup refreshes. Settings exposes an explicit cleanup
action.

## Services and persistence

- `system/scheduler.*`: bounded typed event queue and closest-event selection.
- `storage/persistent_state.*` and `storage/settings_store.*`: versioned,
  checksummed alternating device settings records.
- `apps/pregnancy` + `pregnancy/content`: profile, calculation and offline week
  content.
- `pregnancy/services`: bounded weight and kick services plus
  MicroSD repository storage.
- `ui/ui_language.*`: shared English/Simplified Chinese translation table.

The framework manager supports at most eight apps. Current service capacities
are 366 weight records and 400 kick sessions.

## Input flow

Bottom-edge swipe or top-button single click opens the launcher. A launcher card
selection pauses the current app, activates the target and resumes the target.
Double-click always selects Baby Week. A launcher timeout closes without
changing the app. Settings can request Baby Week after its own Back action.

Apps must stop touching hardware at `pause()` boundaries and redraw current
state after `resume()`. They must not call another app directly or own the global
launcher, language storage, deep-sleep policy or shared buses.
