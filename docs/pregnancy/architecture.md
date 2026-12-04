# Pregnancy application architecture

The current architecture is documented in [the main architecture](../ARCHITECTURE.md). The sole `pregnancy_app` task owns a pure `PregnancyFlow`, original date/content services and the [NVS configuration store](storage.md). Pages render state and expose hit targets; drivers stay below the app boundary.
