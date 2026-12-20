#!/usr/bin/env bash
set -euo pipefail

readonly PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
readonly BUILD_DIR="${TMPDIR:-/tmp}/sticky_core_host_tests"
readonly CXX_BIN="${CXX:-g++}"
readonly COMMON_FLAGS=(-std=c++17 -Wall -Wextra -Werror)
mkdir -p "${BUILD_DIR}"
cd "${PROJECT_ROOT}"
passed_count=0

compile_and_run() {
    local name="$1"
    shift
    echo "[host-test] ${name}"
    "${CXX_BIN}" "${COMMON_FLAGS[@]}" "$@" -o "${BUILD_DIR}/${name}"
    "${BUILD_DIR}/${name}"
    passed_count=$((passed_count + 1))
}

compile_and_run wifi_portal_test -Isrc/system test/wifi_portal_test.cpp src/system/wifi_portal.cpp

compile_and_run time_sync_policy_test -Isrc/system -Isrc/app \
    test/time_sync_policy_test.cpp src/system/time_sync_policy.cpp \
    src/app/sticky_sleep_schedule.cpp src/system/scheduler.cpp

compile_and_run babyweek_config_test -Itest/support -Isrc/storage -Isrc/apps/pregnancy -Isrc/ui \
    test/babyweek_config_test.cpp src/storage/babyweek_config.cpp \
    src/storage/babyweek_config_record.cpp src/apps/pregnancy/pregnancy_state.cpp

compile_and_run sticky_app_lifecycle_test -pthread -Itest/lifecycle_support -Itest/support -Isrc/app test/sticky_app_lifecycle_test.cpp src/app/sticky_app_lifecycle.cpp


compile_and_run app_manager_test -Itest/support -Isrc/app \
    test/app_manager_test.cpp src/app/app_manager.cpp

compile_and_run app_registry_test -Itest/support -Isrc/app -Isrc/ui \
    -Isrc/apps/pregnancy \
    test/app_registry_test.cpp src/app/app_registry.cpp

compile_and_run refresh_policy_test -Isrc/ui test/refresh_policy_test.cpp

compile_and_run press_feedback_test -Isrc/ui -Isrc/ui/assets \
    test/press_feedback_test.cpp src/ui/canvas.cpp src/ui/font.cpp \
    src/ui/prototype_ui.cpp src/ui/text_layout.cpp \
    src/ui/ui_language.cpp src/ui/assets/chinese_font_assets.cpp

compile_and_run digit_fields_test -Isrc/ui -Isrc/ui/assets \
    test/digit_fields_test.cpp src/ui/digit_fields.cpp src/ui/canvas.cpp \
    src/ui/font.cpp src/ui/ui_language.cpp src/ui/prototype_ui.cpp \
    src/ui/text_layout.cpp src/ui/assets/chinese_font_assets.cpp

compile_and_run font_test_screen_test -Isrc/ui -Isrc/ui/assets \
    test/font_test_screen_test.cpp src/ui/font_test_screen.cpp \
    src/ui/canvas.cpp src/ui/font.cpp src/ui/ui_language.cpp \
    src/ui/assets/chinese_font_assets.cpp

compile_and_run battery_status_overlay_theme_test -Isrc/ui -Isrc/ui/assets \
    test/battery_status_overlay_theme_test.cpp \
    src/ui/battery_status_overlay_theme.cpp src/ui/canvas.cpp \
    src/ui/font.cpp src/ui/ui_language.cpp \
    src/ui/assets/chinese_font_assets.cpp

compile_and_run status_glyphs_test -Isrc/ui -Isrc/ui/assets \
    test/status_glyphs_test.cpp src/ui/status_glyphs.cpp src/ui/prototype_ui.cpp \
    src/ui/battery_status_overlay_theme.cpp src/ui/canvas.cpp src/ui/font.cpp \
    src/ui/text_layout.cpp src/ui/ui_language.cpp \
    src/ui/assets/chinese_font_assets.cpp src/ui/assets/pixel_asset.cpp

compile_and_run sticky_sleep_schedule_test -Isrc/app -Isrc/system \
    test/sticky_sleep_schedule_test.cpp src/app/sticky_sleep_schedule.cpp \
    src/system/scheduler.cpp

compile_and_run scheduler_test -Isrc/system \
    test/scheduler_test.cpp src/system/scheduler.cpp

compile_and_run pregnancy_state_test -Isrc/apps/pregnancy \
    test/pregnancy_state_test.cpp src/apps/pregnancy/pregnancy_state.cpp

compile_and_run content_service_test -Isrc/pregnancy/content \
    test/content_service_test.cpp src/pregnancy/content/content_service.cpp

compile_and_run side_key_tracker_test -Isrc/input \
    test/side_key_tracker_test.cpp src/input/side_key_tracker.cpp

compile_and_run sticky_app_display_orientation_test \
    -Itest/support -Isrc/app -Isrc/sensors -Isrc/ui \
    test/sticky_app_display_orientation_test.cpp \
    src/app/sticky_app_display_orientation.cpp

compile_and_run sticky_battery_protocol_test -Isrc/devices \
    test/sticky_battery_protocol_test.cpp

compile_and_run sticky_touch_recovery_policy_test -Isrc/input \
    test/sticky_touch_recovery_policy_test.cpp \
    src/input/sticky_touch_recovery_policy.cpp

compile_and_run sticky_shake_detector_test -Isrc/sensors \
    test/sticky_shake_detector_test.cpp src/sensors/sticky_shake_detector.cpp

compile_and_run ui_language_test -Isrc/ui -Isrc/ui/assets \
    test/ui_language_test.cpp src/ui/canvas.cpp src/ui/font.cpp \
    src/ui/ui_language.cpp src/ui/assets/chinese_font_assets.cpp

compile_and_run text_layout_test -DUI_TEXT_OBSERVER -Isrc/ui -Isrc/ui/assets \
    test/text_layout_test.cpp src/ui/text_layout.cpp src/ui/canvas.cpp \
    src/ui/font.cpp src/ui/ui_language.cpp \
    src/ui/assets/chinese_font_assets.cpp

compile_and_run pregnancy_flow_test -Isrc/apps/pregnancy -Isrc/pregnancy/content -Isrc/app \
    -Isrc/ui -Isrc/ui/assets \
    test/pregnancy_flow_test.cpp src/apps/pregnancy/pregnancy_flow.cpp \
    src/apps/pregnancy/pregnancy_pages.cpp src/ui/status_glyphs.cpp src/apps/pregnancy/pregnancy_state.cpp \
    src/ui/digit_fields.cpp src/ui/canvas.cpp src/ui/font.cpp src/ui/prototype_ui.cpp \
    src/ui/text_layout.cpp src/ui/ui_language.cpp \
    src/ui/assets/chinese_font_assets.cpp src/ui/assets/pixel_asset.cpp \
    src/ui/assets/pregnancy_plate_assets.cpp \
    src/pregnancy/content/content_service.cpp

compile_and_run babyweek_buttons_test -Isrc/apps/pregnancy -Isrc/pregnancy/content -Isrc/app \
    -Isrc/ui -Isrc/ui/assets \
    test/babyweek_buttons_test.cpp src/apps/pregnancy/pregnancy_flow.cpp \
    src/apps/pregnancy/pregnancy_pages.cpp src/ui/status_glyphs.cpp src/apps/pregnancy/pregnancy_state.cpp \
    src/ui/digit_fields.cpp src/ui/canvas.cpp src/ui/font.cpp src/ui/prototype_ui.cpp \
    src/ui/text_layout.cpp src/ui/ui_language.cpp \
    src/ui/assets/chinese_font_assets.cpp src/ui/assets/pixel_asset.cpp \
    src/ui/assets/pregnancy_plate_assets.cpp \
    src/pregnancy/content/content_service.cpp

compile_and_run pregnancy_pages_test \
    -Isrc/apps/pregnancy -Isrc/pregnancy/content -Isrc/app -Isrc/ui -Isrc/ui/assets \
    test/pregnancy_pages_test.cpp src/apps/pregnancy/pregnancy_pages.cpp src/ui/status_glyphs.cpp src/ui/digit_fields.cpp \
    src/apps/pregnancy/pregnancy_state.cpp src/ui/canvas.cpp src/ui/font.cpp \
    src/ui/prototype_ui.cpp src/ui/text_layout.cpp src/ui/ui_language.cpp \
    src/ui/assets/chinese_font_assets.cpp src/ui/assets/pixel_asset.cpp \
    src/ui/assets/pregnancy_plate_assets.cpp \
    src/pregnancy/content/content_service.cpp

echo "[host-test] check_ui_tokens"
python3 tools/check_ui_tokens.py
passed_count=$((passed_count + 1))
echo "[host-test] PASS ${passed_count}/${passed_count}"
