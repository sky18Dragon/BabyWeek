# Component boundaries

- Keep pure rules in PregnancyFlow, PregnancyState, DigitFields and the config codec; inject the clock for host tests.
- Page renderers/hit maps never read hardware, write NVS or refresh the panel.
- Use `ui_tokens`, `prototype_ui` and original font/assets; keep interactive pixels black/white.
- All settings actions execute on the pregnancy task. Coordinator callbacks enqueue keys, pause/resume, or operate only after pause acknowledgement.
- Validate complete dates before producing a pending profile; publish a new profile/language only after NVS commit and readback succeed.
- Preserve shared buses, device drivers and legacy ID numeric values. The reference CodeCraft SDK is not the app SDK.
- Extend host tests, actual-renderer previews and the hardware checklist for changed behavior; do not claim physical behavior from host evidence.
