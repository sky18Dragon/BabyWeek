#include "sticky_app.h"

#include "app_log.h"
#include "app_manager.h"
#include "app_registry.h"
#include "board_charger.h"
#include "board_power.h"
#include "canvas.h"
#include "esp_attr.h"
#include "esp_sleep.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "pregnancy_app.h"
#include "scheduler.h"
#include "sticky_sleep_schedule.h"
#include "sticky_app_display_orientation.h"
#include "sticky_button.h"
#include "sticky_buzzer.h"
#include "sticky_display.h"
#include "sticky_imu.h"
#include "sticky_touch.h"

namespace {
constexpr char kTag[] = "sticky_app";
constexpr TickType_t kPollInterval = pdMS_TO_TICKS(40);
constexpr uint8_t kInitialImuSampleAttempts = 7;
constexpr TickType_t kInitialImuSampleRetry = pdMS_TO_TICKS(10);
constexpr uint32_t kSleepContextMagic = 0x42574b31U;
struct SleepContext { uint32_t magic; CanvasRotation rotation; };
RTC_NOINIT_ATTR SleepContext s_sleep_context;
Canvas *s_canvas = nullptr;
TaskHandle_t s_task = nullptr;
StickyAppManager s_manager(sticky_app_registry_data(), sticky_app_registry_count(), StickyAppId::Pregnancy);
StickyScheduler s_scheduler;
StickyImuOrientation s_last_orientation = StickyImuOrientation::Unknown;
uint32_t s_last_activity_ms = 0;
uint8_t s_sleep_failures = 0;
uint32_t s_retry_at = 0;
uint32_t monotonic_ms() { return static_cast<uint32_t>(esp_timer_get_time() / 1000); }
void activity() { s_last_activity_ms = monotonic_ms(); s_sleep_failures = 0; }
void configure_app_rotation(StickyAppId, CanvasRotation rotation) {
  pregnancy_app_set_display_rotation(rotation);
}
CanvasRotation rotation_for_app(StickyAppId app,
                                StickyImuOrientation orientation,
                                CanvasRotation fallback) {
  const StickyAppDescriptor *descriptor = sticky_app_registry_find(app);
  CanvasRotation rotation = fallback;
  if (descriptor != nullptr) {
    sticky_app_display_rotation(descriptor->rotation, orientation, fallback,
                                rotation);
  }
  return rotation;
}

StickyImuState read_initial_imu_state() {
  StickyImuState state = {};
  for (uint8_t attempt = 0U; attempt < kInitialImuSampleAttempts; ++attempt) {
    if (sticky_imu_get_state(state) == ESP_OK && state.valid)
      return state;
    vTaskDelay(kInitialImuSampleRetry);
  }
  return {};
}

void update_display_orientation() {
  StickyImuState state = {};
  if (sticky_imu_get_state(state) != ESP_OK || !state.valid || state.moving ||
      state.orientation == StickyImuOrientation::Unknown ||
      state.orientation == s_last_orientation) {
    return;
  }


  const StickyAppId app = s_manager.current_id();
  const CanvasRotation current = s_canvas->rotation();
  const CanvasRotation rotation =
      rotation_for_app(app, state.orientation, current);
  if (rotation == current) { s_last_orientation = state.orientation; return; }

  const esp_err_t pause = s_manager.pause_current();
  if (pause != ESP_OK) {
    STICKY_LOGE(kTag, "orientation app=%s pause=%s result=failed",
                sticky_app_id_name(app), esp_err_to_name(pause));
    return;
  }
  s_last_orientation = state.orientation;
  s_canvas->set_rotation(rotation);
  configure_app_rotation(app, rotation);
  const esp_err_t resume = s_manager.resume_current();
  STICKY_LOGI(kTag,
              "orientation app=%s imu=%s display_rotation=%s result=%s",
              sticky_app_id_name(app),
              sticky_imu_orientation_name(s_last_orientation),
              sticky_app_display_rotation_name(rotation),
              esp_err_to_name(resume));
}


void enter_sleep(const char *source) {
  const auto *app = s_manager.current();
  if (app == nullptr || !app->sleep_allowed()) return;
  const auto rollback = [&]() {
    if (s_sleep_failures < UINT8_MAX) ++s_sleep_failures;
    s_retry_at = monotonic_ms() + sticky_sleep_retry_delay_ms(s_sleep_failures);
    s_manager.resume_current();
    STICKY_LOGW(kTag, "sleep=rollback source=%s", source);
  };
  uint32_t now = 0, next = 0;
  if (app->prepare_sleep(now, next) != ESP_OK) { rollback(); return; }
  sticky_sleep_schedule_configure(s_scheduler, now, next);
  const uint64_t wake_us = sticky_sleep_schedule_wake_us(s_scheduler, now);
  if (wake_us == 0) { rollback(); return; }
  const bool own_status = app->draw_sleep_status && app->draw_sleep_status(*s_canvas);
  sticky_display_set_battery_overlay_enabled(!own_status);
  sticky_display_set_battery_overlay_sleep_layout(true);
  if (sticky_display_refresh_monochrome() != ESP_OK) {
    sticky_display_set_battery_overlay_sleep_layout(false);
    rollback(); return;
  }
  s_sleep_context = {kSleepContextMagic, s_canvas->rotation()};
  sticky_buzzer_stop();
  sticky_touch_stop();
  sticky_imu_stop_monitoring();
  sticky_display_sleep();
  STICKY_LOGI(kTag, "sleep=ready source=%s wake_us=%llu", source,
              static_cast<unsigned long long>(wake_us));
  board_power_enter_deep_sleep(wake_us);
}

void app_task(void *) {
  while (true) {
    update_display_orientation();
    StickyButtonRecord record{};
    while (sticky_button_take_record(record)) {
      activity();
      if (record.event == StickyButtonEvent::SleepChord) enter_sleep("keys");
      else if (record.event == StickyButtonEvent::SingleClick) pregnancy_app_post_key(0, record.at_us);
      else if (record.event == StickyButtonEvent::DoubleClick) pregnancy_app_post_key(3, record.at_us);
      else if (record.event == StickyButtonEvent::SideSingle)
        // Physical upper/lower keys retain their identity when the screen rotates.
        pregnancy_app_post_key(record.side == SideKey::Left ? 1 : 2, record.at_us);
    }
    StickyTouchInteraction interaction{};
    while (sticky_touch_take_interaction(interaction)) activity();
    const auto *app = s_manager.current();
    const uint32_t now = monotonic_ms();
    if (app && app->sleep_allowed() && app->sleep_timeout_ms() > 0 &&
        !board_charger_external_power_present() &&
        now - s_last_activity_ms >= app->sleep_timeout_ms() &&
        (s_sleep_failures == 0 || static_cast<int32_t>(now - s_retry_at) >= 0)) enter_sleep("idle");
    vTaskDelay(kPollInterval);
  }
}
} // namespace

esp_err_t sticky_app_start(Canvas &canvas) {
  if (s_task != nullptr) return ESP_OK;
  app_log_register_tag(kTag);
  s_canvas = &canvas;
  esp_err_t result = sticky_button_init();
  if (result != ESP_OK) return result;
  const bool valid_context = esp_sleep_get_wakeup_cause() != ESP_SLEEP_WAKEUP_UNDEFINED &&
      s_sleep_context.magic == kSleepContextMagic &&
      static_cast<uint8_t>(s_sleep_context.rotation) <= static_cast<uint8_t>(CanvasRotation::Deg90CounterClockwise);
  const CanvasRotation fallback = valid_context ? s_sleep_context.rotation : CanvasRotation::Deg0;
  s_sleep_context.magic = 0;
  if (sticky_imu_start_monitoring() == ESP_OK) {
    const auto state = read_initial_imu_state();
    if (state.valid) s_last_orientation = state.orientation != StickyImuOrientation::Unknown ? state.orientation : state.observed_orientation;
  }
  const auto rotation = rotation_for_app(StickyAppId::Pregnancy, s_last_orientation, fallback);
  canvas.set_rotation(rotation);
  configure_app_rotation(StickyAppId::Pregnancy, rotation);
  result = s_manager.start(canvas, StickyAppId::Pregnancy);
  if (result != ESP_OK) { sticky_imu_stop_monitoring(); return result; }
  activity();
  return xTaskCreate(app_task, "app_coordinator", 4608, nullptr, 4, &s_task) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM;
}
