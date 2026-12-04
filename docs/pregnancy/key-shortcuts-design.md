# Three-button interaction

The implemented controls are listed in [the user guide](../README_CN.md). `PregnancyFlow::handle_key` is the pure owner; coordinator callbacks only queue key events with timestamps. The top key is 0, physical upper/lower side keys 1/2 and top double-click 3. Rotation changes the screen, not physical key identity.

All setup is button-operated, including cancellation, confirmation, recovery, language and clean refresh. The original multi-app shortcuts and global app-switch gestures are removed. Input during a display refresh is discarded. Editors and pending/error states veto sleep. Tests cover no-touch configuration and cancellation; button timing and physical mapping still require device acceptance.
