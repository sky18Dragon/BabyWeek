# BabyWeek UI contract

Follow [AGENTS.md](AGENTS.md), the approved [refactor plan](BABYWEEK-REFACTOR-PLAN.md) and [DESIGN.md](DESIGN.md). The user approved this scope on 2026-12-04, including coordinator, storage and build changes; previous UI-only restrictions do not require renewed approval for that scope.

- Keep original Baby Week dashboard, stipple plate, week grid, Baby/Mom page composition and content. No redesign, animation, gradients or runtime dithering.
- Logical landscape 800×480 and portrait 480×800 must each have real layouts. Physical touch uses `Canvas::physical_to_logical()`.
- Product output is 1-bit black/white. The original pre-rendered stipple illustration is the sole intentional dotted artwork exception. Do not add gray UI fills.
- Use `ui_tokens`: body/operation text at least 18 px, supporting captions at least 16 px, Chinese reading 18 px, Chinese buttons 20 px, page heading 28 px, section 24 px. Preserve original display numeral assets.
- Content margin 24 px, minimum target height 48 px, primary button height 56 px. Required borders 2 px; 1 px is only for secondary black separators. Use 3 px for large-target press feedback.
- Selection uses black fill with white text. Editor active fields and action focus must not conflict. Focus and touch share the same rectangles.
- Text uses the existing translation path. All glyphs must exist; use the font generator for additions.
- Navigation: HOME means the week dashboard; BACK returns up one level; CANCEL abandons pending input. No APPS/launcher action remains. Settings belongs to the pregnancy app.
- Same-page mutations use partial refresh. Page changes, rotation, daily rollover, sleep and manual clean refresh use full monochrome. Retain the existing Dashboard↔Baby partial exception with 5-second idle full cleanup. Display layer alone owns the 10-partial cleanup ceiling.
- Touch page transitions requiring full refresh first show the existing pressed-target partial feedback. No extra feedback for in-page updates or the Dashboard↔Baby exception.
- Only the app task/coordinator refresh the panel; pages, ISR and sensor callbacks must not. Do not repaint unchanged content on a timer.
- Every UI change requires real C++ renderer previews in both languages/orientations, inspection and lint. Existing historical refresh timings are not measurements of this version.

Current hardware controller and power behavior remain subject to [device verification](pregnancy/hardware-regression-checklist.md).
