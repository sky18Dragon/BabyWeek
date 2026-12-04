#!/usr/bin/env bash
# Build the host preview renderer and render every page (landscape/portrait x en/zh).
# Usage: tools/ui_preview/render_all.sh [output_dir] [name_filter]
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
OUT="${1:-${ROOT}/build/ui_preview}"
BIN="${TMPDIR:-/tmp}/sticky_ui_preview"
cd "${ROOT}"
mkdir -p "${OUT}"
rm -f "${OUT}"/*.mono "${OUT}"/*.meta "${OUT}"/*.png "${OUT}"/*.raw
g++ -std=c++17 -Wall -Wextra -O1 -DUI_TEXT_OBSERVER \
  -Isrc/app -Isrc/apps/pregnancy \
  -Isrc/pregnancy/content \
  -Isrc/ui -Isrc/ui/assets -Isrc/storage -Itest/support \
  tools/ui_preview/ui_preview.cpp \
  src/ui/digit_fields.cpp src/ui/canvas.cpp src/ui/font.cpp src/ui/prototype_ui.cpp \
  src/ui/text_layout.cpp src/ui/ui_language.cpp \
  src/ui/assets/chinese_font_assets.cpp src/ui/assets/pixel_asset.cpp \
  src/ui/assets/pregnancy_plate_assets.cpp \
  src/apps/pregnancy/pregnancy_pages.cpp src/ui/status_glyphs.cpp \
  src/apps/pregnancy/pregnancy_state.cpp \
  src/pregnancy/content/content_service.cpp \
  src/app/sticky_app_id.cpp \
  -o "${BIN}"
"${BIN}" "${OUT}" "${2:-}"
python3 -I tools/ui_preview/render_png.py "${OUT}"
