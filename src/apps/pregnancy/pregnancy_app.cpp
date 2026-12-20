#include "pregnancy_app.h"

#include <atomic>
#include "app_log.h"
#include "babyweek_config.h"
#include "battery_status_overlay.h"
#include "content_service.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "pregnancy_flow.h"
#include "press_feedback.h"
#include "refresh_policy.h"
#include "sticky_app_lifecycle.h"
#include "sticky_display.h"
#include "sticky_rtc.h"
#include "sticky_touch.h"
#include "wifi_time.h"

namespace {
constexpr char kTag[] = "BabyWeek";
constexpr TickType_t kPollInterval = pdMS_TO_TICKS(40);
constexpr int64_t kRtcPollUs = 1000000LL;
constexpr int64_t kCleanupUs = 5000000LL;
Canvas *s_canvas = nullptr;
TaskHandle_t s_task = nullptr;
QueueHandle_t s_keys = nullptr;
struct KeyEvent { int key; int64_t at_us; };
StickyAppLifecycle s_lifecycle{};
CanvasRotation s_rotation = CanvasRotation::Deg0;
PageRefreshTracker s_refresh;
press_feedback::Pending s_press_feedback;
BabyWeekConfig s_config{};
std::atomic<uint32_t> s_sleep_timeout{0};
int64_t s_next_rtc = 0;
int64_t s_frame_done = 0;
int64_t s_cleanup_at = 0;
bool s_cleanup = false;
std::atomic<bool> s_radio_busy{false};
uint32_t s_local_now = 0;
bool s_clock_recovery = false;

class RtcClock final : public PregnancyClockPort {
public:
  bool read(PregnancyClockTime &time) override {
    StickyRtcDateTime value{};
    if (!sticky_rtc_is_ready() || sticky_rtc_read(value) != ESP_OK) return false;
    time = {value.year, value.month, value.day, value.hour, value.minute, value.second};
    return true;
  }
  bool write(const PregnancyClockTime &time) override {
    return sticky_rtc_write({time.year, time.month, time.day, time.hour, time.minute, time.second}) == ESP_OK;
  }
};
RtcClock s_clock;
PregnancyFlow s_flow(s_clock);

void load_config() {
  const BabyWeekLoad state = babyweek_config_load(s_config);
  ui_language_set(s_config.language);
  s_flow.begin(!s_config.clock_confirmed);
  if (state == BabyWeekLoad::Corrupt || state == BabyWeekLoad::Unsupported || state == BabyWeekLoad::IoError) {
    s_flow.show_storage_error(state == BabyWeekLoad::Corrupt);
    return;
  }
  s_flow.profile_loaded(s_config.has_profile, s_config.profile);
  s_flow.settle_after_storage(false);
  // Only the recovery state is logged, never personal dates or week numbers.
  STICKY_LOGI(kTag, "config=load state=%u", static_cast<unsigned>(state));
}

bool save_config(const BabyWeekConfig &candidate) {
  const esp_err_t err = babyweek_config_save(candidate);
  if (err != ESP_OK) {
    s_flow.storage_failed();
    STICKY_LOGW(kTag, "config=save result=%s", esp_err_to_name(err));
    return false;
  }
  s_config = candidate;
  return true;
}

void render(bool partial) {
  s_sleep_timeout.store(0);
  sticky_display_set_battery_overlay_enabled(false);
  s_canvas->set_rotation(s_rotation);
  const PregnancyPage page = s_flow.page();
  const int page_id = static_cast<int>(page);
  const bool changed = s_refresh.page_changes(page_id);
  const bool soft = partial && pregnancy_page_id_change_uses_partial(s_refresh.last_page(), page_id);
  const bool full = s_refresh.needs_full(page_id, !partial) && !soft;
  prototype_ui::Rect pressed{};
  if (s_press_feedback.take(pressed) && changed && full) {
    press_feedback::draw(*s_canvas, pressed);
    sticky_display_refresh_partial();
  }
  switch (page) {
  case PregnancyPage::ClockSetup:
    pregnancy_page_render_clock_setup(*s_canvas, s_flow.clock_fields(), s_flow.input_error(), s_flow.configured(), s_flow.focus_action(), s_flow.save_error());
    break;
  case PregnancyPage::SourceSetup:
    pregnancy_page_render_source_setup(*s_canvas, s_flow.configured(), s_flow.focus_action()); break;
  case PregnancyPage::DateSetup:
    pregnancy_page_render_profile_date_setup(*s_canvas, s_flow.date_fields(), s_flow.input_error(), s_flow.due_date_primary(), s_flow.focus_action()); break;
  case PregnancyPage::Dashboard: {
    pregnancy_page_render_dashboard(*s_canvas, s_flow.profile().estimated_due_date, s_flow.progress());
    int x, y;
    pregnancy_page_status_battery_origin(s_canvas->height() > s_canvas->width(), x, y);
    battery_status_overlay_draw_compact(*s_canvas, x, y);
    break;
  }
  case PregnancyPage::Baby:
  case PregnancyPage::Mom:
    pregnancy_page_render_detail(*s_canvas, page, s_flow.progress(), pregnancy_content_for_week(s_flow.progress().weeks)); break;
  case PregnancyPage::Wifi:
  case PregnancyPage::WifiPortal:
  case PregnancyPage::ForgetWifi:
    pregnancy_page_render_wifi(*s_canvas, page, s_flow.focus_action(), wifi_time::view());
    break;
  case PregnancyPage::Settings:
    pregnancy_page_render_settings(*s_canvas, s_flow.focus_action(), s_flow.save_error()); break;
  case PregnancyPage::ConfirmProfile:
    pregnancy_page_render_confirmation(*s_canvas, s_flow.pending_profile(), s_flow.focus_action(), s_flow.save_error()); break;
  case PregnancyPage::StorageError:
    pregnancy_page_render_storage_error(*s_canvas, s_flow.can_reset(), s_flow.focus_action()); break;
  }
  const esp_err_t err = full ? sticky_display_refresh_monochrome() : sticky_display_refresh_partial();
  if (full || sticky_display_partial_refreshes_since_full() == 0) s_cleanup = false;
  else if (soft) s_cleanup = true;
  s_frame_done = esp_timer_get_time();
  s_cleanup_at = s_frame_done + kCleanupUs;
  if (err == ESP_OK) {
    if (s_flow.save_error()) return;
    s_sleep_timeout.store(s_flow.showing_week_pages() ? 60000U : (page == PregnancyPage::Settings || (page == PregnancyPage::Wifi && s_flow.configured())) ? 180000U : 0U);
  } else {
    s_refresh.reset();
    s_cleanup = false;
    STICKY_LOGE(kTag, "display=refresh result=%s", esp_err_to_name(err));
  }
}

bool read_local_time() {
  StickyRtcDateTime clock{};
  if (sticky_rtc_read(clock) == ESP_OK && sticky_rtc_epoch_seconds(clock, s_local_now))
    return true;
  s_local_now = 0;
  return false;
}

void apply(PregnancyFlowResult result) {
  // A manual clock edit always wins over a pending network sample.
  if (s_flow.page() == PregnancyPage::ClockSetup && wifi_time::busy()) {
    wifi_time::cancel();
    s_clock_recovery = false;
  }
  switch (result.wifi_action) {
  case PregnancyAction::ProvisionWifi:
    if (!wifi_time::busy()) {
      read_local_time();
      wifi_time::provision();
    }
    if (wifi_time::view().status != SyncStatus::Portal) s_flow.wifi_menu();
    break;
  case PregnancyAction::SyncNow:
    read_local_time();
    wifi_time::sync(s_local_now);
    break;
  case PregnancyAction::ConfirmForget:
    wifi_time::cancel();
    wifi_time::forget();
    break;
  case PregnancyAction::Back:
    wifi_time::cancel();
    break;
  default: break;
  }
  s_radio_busy.store(wifi_time::busy());
  if (result.retry_load) { load_config(); render(false); return; }
  if (result.reset_config) {
    s_config = {};
    ui_language_set(s_config.language);
    s_flow.begin(true);
    render(false);
    return;
  }
  if (result.clock_saved && !s_config.clock_confirmed) {
    BabyWeekConfig candidate = s_config;
    candidate.clock_confirmed = true;
    if (!save_config(candidate)) s_flow.clock_save_failed();
  }
  if (result.save_profile) {
    BabyWeekConfig candidate = s_config;
    candidate.profile = s_flow.pending_profile();
    candidate.has_profile = true;
    if (save_config(candidate)) {
      s_flow.profile_saved();
      s_flow.settle_after_storage(false);
    }
  }
  if (result.toggle_language) {
    BabyWeekConfig candidate = s_config;
    candidate.language = ui_language_is_chinese() ? UiLanguage::English : UiLanguage::ChineseSimplified;
    if (save_config(candidate)) {
      ui_language_set(candidate.language);
      s_flow.clear_save_error();
    }
    result.full_refresh = true;
  }
  if (result.render) render(!result.full_refresh);
}

void poll_network(int64_t now) {
  if (now >= s_next_rtc) {
    s_next_rtc = now + kRtcPollUs;
    const bool was_week = s_flow.showing_week_pages();
    if (was_week && s_flow.refresh_for_new_day()) {
      s_clock_recovery = s_flow.page() == PregnancyPage::ClockSetup;
      render(false);
    }
    if (wifi_time::busy()) {
      // First provisioning has no saved network yet. Keep its attempt day
      // current even if DHCP succeeds but the SNTP request times out.
      read_local_time();
    } else if (wifi_time::configured() && (s_flow.showing_week_pages() ||
        s_flow.page() == PregnancyPage::Settings || s_flow.page() == PregnancyPage::Wifi ||
        s_clock_recovery)) {
      const bool valid = read_local_time();
      wifi_time::automatic(s_local_now, !valid);
      s_radio_busy.store(wifi_time::busy());
      if (wifi_time::busy() && s_flow.page() == PregnancyPage::Wifi) render(true);
      s_clock_recovery = false;
    }
  }
  if (!wifi_time::busy()) return;
  uint32_t sample = 0;
  const auto change = wifi_time::poll(s_local_now, sample);
  if (change == wifi_time::Change::None) return;
  bool redraw = s_flow.wifi_page();
  bool full = false;
  if (s_flow.page() == PregnancyPage::WifiPortal) s_flow.wifi_menu();
  if (change == wifi_time::Change::Sample) {
    PregnancyDate date{};
    StickyRtcDateTime check{};
    uint32_t readback = 0;
    const bool written = pregnancy_date_from_day_index(sample / 86400, date) &&
        sticky_rtc_write({date.year, date.month, date.day, uint8_t(sample / 3600 % 24),
                          uint8_t(sample / 60 % 60), uint8_t(sample % 60)}) == ESP_OK &&
        sticky_rtc_read(check) == ESP_OK && sticky_rtc_epoch_seconds(check, readback) &&
        readback >= sample && readback - sample <= 2;
    wifi_time::complete(written, sample);
    if (written) {
      s_local_now = readback;
      if (!s_config.clock_confirmed) {
        auto candidate = s_config;
        candidate.clock_confirmed = true;
        if (!save_config(candidate)) s_flow.clock_save_failed();
      }
      if (s_config.clock_confirmed) {
        if (s_flow.showing_week_pages()) {
          redraw = s_flow.refresh_for_new_day();
          full = redraw;
        } else {
          const auto page = s_flow.page();
          s_flow.network_clock_updated();
          redraw = redraw || s_flow.page() != page;
        }
      } else redraw = true;
    }
  }
  if (!wifi_time::busy())
    STICKY_LOGI(kTag, "time_sync=finished status=%u", unsigned(wifi_time::view().status));
  if (redraw) render(!full);
  s_radio_busy.store(wifi_time::busy());
}

void app_task(void *) {
  load_config();
  wifi_time::load();
  s_clock_recovery = s_flow.page() == PregnancyPage::ClockSetup && s_config.clock_confirmed;
  render(false);
  while (true) {
    if (sticky_app_lifecycle_checkpoint(s_lifecycle)) {
      // Rotation resumes the same flow, including unsaved fields and focus.
      if (s_flow.showing_week_pages()) s_flow.refresh_for_new_day();
      sticky_touch_clear_press();
      render(false);
    }
    KeyEvent event{};
    if (xQueueReceive(s_keys, &event, 0) == pdTRUE && event.at_us >= s_frame_done) {
      const uint32_t previous_timeout = s_sleep_timeout.exchange(0);
      const auto result = s_flow.handle_key(event.key);
      apply(result);
      // Preserve a failed display's sleep veto; only restore after a no-op.
      if (!result.render && !result.retry_load && !result.reset_config)
        s_sleep_timeout.store(previous_timeout);
    }
    StickyTouchPress press{};
    if (sticky_touch_take_press(press) && int64_t(press.captured_at_ms) * 1000 >= s_frame_done) {
      int x, y;
      s_canvas->physical_to_logical(press.x, press.y, x, y);
      const bool can_cancel = s_flow.page() == PregnancyPage::StorageError ? s_flow.can_reset() :
                              s_flow.configured() || s_flow.page() == PregnancyPage::DateSetup;
      const auto action = pregnancy_page_action_at(s_flow.page(), can_cancel, s_canvas->width(), s_canvas->height(), x, y);
      if (action != PregnancyAction::None) {
        s_sleep_timeout.store(0);
        PregnancyTarget targets[kMaxPregnancyTargets];
        const size_t count = pregnancy_page_targets(s_flow.page(), can_cancel,
            s_canvas->width(), s_canvas->height(), targets, kMaxPregnancyTargets);
        for (size_t i = 0; i < count; ++i)
          if (targets[i].action == action) { s_press_feedback.set(targets[i].rect); break; }
        apply(s_flow.handle_action(action));
        s_press_feedback.clear();
      }
    }
    const int64_t now = esp_timer_get_time();
    poll_network(now);
    if (s_cleanup && now >= s_cleanup_at) render(false);
    vTaskDelay(kPollInterval);
  }
}
} // namespace

esp_err_t pregnancy_app_start(Canvas &canvas) {
  if (s_task != nullptr) return ESP_OK;
  app_log_register_tag(kTag);
  s_canvas = &canvas;
  s_keys = xQueueCreate(8, sizeof(KeyEvent));
  if (s_keys == nullptr) return ESP_ERR_NO_MEM;
  if (xTaskCreate(app_task, "babyweek", 9216, nullptr, 3, &s_task) == pdPASS) return ESP_OK;
  vQueueDelete(s_keys); s_keys = nullptr;
  return ESP_ERR_NO_MEM;
}
void pregnancy_app_set_display_rotation(CanvasRotation rotation) { s_rotation = rotation; }
void pregnancy_app_post_key(int key, int64_t at_us) {
  if (s_keys != nullptr) { const KeyEvent event{key, at_us}; xQueueSend(s_keys, &event, 0); }
}
esp_err_t pregnancy_app_pause() { return sticky_app_lifecycle_pause(s_lifecycle, s_task); }
esp_err_t pregnancy_app_resume() { sticky_app_lifecycle_resume(s_lifecycle); return ESP_OK; }
uint32_t pregnancy_app_power_sleep_timeout_ms() { return s_sleep_timeout.load(); }
bool pregnancy_app_sleep_allowed() { return !s_radio_busy.load() && s_sleep_timeout.load() != 0; }
esp_err_t pregnancy_app_prepare_power_sleep(uint32_t &current, uint32_t &next) {
  current = 0; next = 0;
  const esp_err_t err = pregnancy_app_pause();
  if (err != ESP_OK) return err;
  if (!pregnancy_app_sleep_allowed() || uxQueueMessagesWaiting(s_keys) != 0) return ESP_ERR_INVALID_STATE;
  StickyRtcDateTime clock{};
  if (sticky_rtc_read(clock) != ESP_OK || !sticky_rtc_epoch_seconds(clock, current)) return ESP_ERR_INVALID_STATE;
  // The coordinator owns the sole daily 00:01 schedule.
  return ESP_OK;
}
bool pregnancy_app_draw_sleep_status(Canvas &canvas) {
  if (s_flow.page() != PregnancyPage::Dashboard) return false;
  int x, y;
  pregnancy_page_status_battery_origin(canvas.height() > canvas.width(), x, y);
  battery_status_overlay_draw_compact(canvas, x, y);
  pregnancy_page_render_sleep_moon(canvas);
  return true;
}
