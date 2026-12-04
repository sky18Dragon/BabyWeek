#pragma once

#include <cstdint>

#include "canvas.h"
#include "esp_err.h"

// Starts the pregnancy dashboard with grip-aware landscape/portrait layouts.
// 启动支持随握持方向切换横竖排版的孕周看板APP。
esp_err_t pregnancy_app_start(Canvas &canvas);
void pregnancy_app_set_display_rotation(CanvasRotation rotation);
// Queue-only entry called by the coordinator; 0 top, 1 up, 2 down, 3 double.
void pregnancy_app_post_key(int key, int64_t at_us);
bool pregnancy_app_sleep_allowed();
esp_err_t pregnancy_app_pause();
esp_err_t pregnancy_app_resume();

// Saves a stable page and schedules the next daily rollover when possible.
// 保存稳定页面，并在条件允许时安排下一次跨日更新。
esp_err_t pregnancy_app_prepare_power_sleep(
    uint32_t &current_epoch_seconds,
    uint32_t &next_event_epoch_seconds);

uint32_t pregnancy_app_power_sleep_timeout_ms();
// Draws the dashboard's sleep status (battery + moon in the menu slot) and returns true; false on
// other pages, where the system overlay is used.
bool pregnancy_app_draw_sleep_status(Canvas &canvas);
