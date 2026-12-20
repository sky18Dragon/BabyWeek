#include "pregnancy_flow.h"

#include <cstdio>

namespace {

uint16_t digits_u16(const char *digits, size_t offset, size_t count) {
  uint16_t value = 0U;
  for (size_t index = 0U; index < count; ++index) {
    value = static_cast<uint16_t>(
        value * 10U + static_cast<uint16_t>(digits[offset + index] - '0'));
  }
  return value;
}

} // namespace

void PregnancyFlow::fill_clock_digits(const PregnancyClockTime &time) {
  char digits[13] = {};
  std::snprintf(digits, sizeof(digits), "%04u%02u%02u%02u%02u",
                static_cast<unsigned>(time.year % 10000U),
                static_cast<unsigned>(time.month % 100U),
                static_cast<unsigned>(time.day % 100U),
                static_cast<unsigned>(time.hour % 100U),
                static_cast<unsigned>(time.minute % 100U));
  clock_fields_.set_digits(digits);
}

void PregnancyFlow::fill_date_digits(const PregnancyDate &date) {
  char digits[9] = {};
  std::snprintf(digits, sizeof(digits), "%04u%02u%02u",
                static_cast<unsigned>(date.year % 10000U),
                static_cast<unsigned>(date.month % 100U),
                static_cast<unsigned>(date.day % 100U));
  date_fields_.set_digits(digits);
}

bool PregnancyFlow::parse_clock(PregnancyClockTime &time) const {
  if (!clock_fields_.complete())
    return false;
  const char *digits = clock_fields_.digits();
  time.year = digits_u16(digits, 0U, 4U);
  time.month = static_cast<uint8_t>(digits_u16(digits, 4U, 2U));
  time.day = static_cast<uint8_t>(digits_u16(digits, 6U, 2U));
  time.hour = static_cast<uint8_t>(digits_u16(digits, 8U, 2U));
  time.minute = static_cast<uint8_t>(digits_u16(digits, 10U, 2U));
  time.second = 0U;
  return pregnancy_date_valid({time.year, time.month, time.day}) &&
         time.hour <= 23U && time.minute <= 59U;
}

bool PregnancyFlow::parse_profile_date(PregnancyDate &date) const {
  if (!date_fields_.complete())
    return false;
  const char *digits = date_fields_.digits();
  date.year = digits_u16(digits, 0U, 4U);
  date.month = static_cast<uint8_t>(digits_u16(digits, 4U, 2U));
  date.day = static_cast<uint8_t>(digits_u16(digits, 6U, 2U));
  return pregnancy_date_valid(date);
}

bool PregnancyFlow::update_progress_from_clock() {
  PregnancyClockTime time;
  if (!clock_.read(time))
    return false;
  today_ = {time.year, time.month, time.day};
  if (!pregnancy_date_to_day_index(today_, last_day_index_))
    return false;
  fill_clock_digits(time);
  return configured_ &&
         pregnancy_progress_calculate(today_, profile_, progress_);
}

void PregnancyFlow::open_clock_setup() {
  PregnancyClockTime time;
  if (clock_.read(time))
    fill_clock_digits(time);
  else
    clock_fields_.begin(DigitFieldKind::DateTime);
  focus_ = 0;
  page_ = PregnancyPage::ClockSetup;
  input_error_ = false;
}

void PregnancyFlow::open_source_setup() {
  focus_ = 0;
  page_ = PregnancyPage::SourceSetup;
  input_error_ = false;
}

void PregnancyFlow::open_date_setup(bool due_date_primary) {
  due_date_primary_ = due_date_primary;
  if (configured_) {
    fill_date_digits(due_date_primary ? profile_.estimated_due_date
                                      : profile_.last_menstrual_period);
  } else {
    date_fields_.begin(DigitFieldKind::Date);
  }
  focus_ = 0;
  page_ = PregnancyPage::DateSetup;
  input_error_ = false;
}

void PregnancyFlow::begin(bool require_clock) {
  save_error_ = false;
  focus_ = 0;
  PregnancyClockTime time;
  if (require_clock || !clock_.read(time)) {
    open_clock_setup();
  } else {
    fill_clock_digits(time);
    today_ = {time.year, time.month, time.day};
    pregnancy_date_to_day_index(today_, last_day_index_);
    open_source_setup();
  }
  configured_ = false;
}

void PregnancyFlow::apply_clock() {
  PregnancyClockTime time;
  if (!parse_clock(time) || !clock_.write(time)) {
    input_error_ = true;
    return;
  }
  input_error_ = false;
  save_error_ = false;
  today_ = {time.year, time.month, time.day};
  pregnancy_date_to_day_index(today_, last_day_index_);
  if (configured_ &&
      pregnancy_progress_calculate(today_, profile_, progress_)) {
    page_ = PregnancyPage::Dashboard;
  } else {
    open_source_setup();
  }
}

PregnancyFlowResult PregnancyFlow::apply_profile_date() {
  PregnancyFlowResult result;
  result.render = true;
  PregnancyClockTime now{};
  if (!clock_.read(now)) { open_clock_setup(); return result; }
  today_ = {now.year, now.month, now.day};
  PregnancyDate date = {};
  PregnancyProfile profile = {};
  PregnancyProgress candidate_progress{};
  // The progress is computed while validating, as the dashboard needs it as
  // soon as the profile is saved.
  if (!parse_profile_date(date) ||
      !(due_date_primary_ ? pregnancy_profile_from_due_date(date, profile)
                          : pregnancy_profile_from_lmp(date, profile)) ||
      !pregnancy_progress_calculate(today_, profile, candidate_progress)) {
    input_error_ = true;
    return result;
  }
  pending_profile_ = profile;
  input_error_ = false;
  save_error_ = false;
  focus_ = 0;
  page_ = PregnancyPage::ConfirmProfile;
  return result;
}

PregnancyFlowResult PregnancyFlow::handle_action(PregnancyAction action) {
  PregnancyFlowResult result;
  DigitFields &fields =
      page_ == PregnancyPage::ClockSetup ? clock_fields_ : date_fields_;
  char digit = '\0';
  size_t field = 0U;
  const bool editor = page_ == PregnancyPage::ClockSetup || page_ == PregnancyPage::DateSetup;
  if (editor && pregnancy_action_digit(action, digit)) {
    // An impossible digit (month 13, hour 25...) is refused on the spot.
    input_error_ = !fields.input_digit(digit);
    focus_ = fields.active_field();
    result.render = true;
    return result;
  }
  if (editor && pregnancy_action_field(action, field)) {
    input_error_ = false;
    fields.select_field(field);
    focus_ = field;
    result.render = true;
    return result;
  }
  switch (action) {
  case PregnancyAction::Delete:
    input_error_ = false;
    fields.erase();
    focus_ = fields.active_field();
    result.render = true;
    break;
  case PregnancyAction::Continue:
    if (page_ == PregnancyPage::ClockSetup) {
      apply_clock();
      result.clock_saved = !input_error_;
      result.render = true;
    } else if (page_ == PregnancyPage::DateSetup) {
      result = apply_profile_date();
    }
    break;
  case PregnancyAction::SelectDueDate:
    open_date_setup(true);
    result.render = true;
    break;
  case PregnancyAction::SelectLmp:
    open_date_setup(false);
    result.render = true;
    break;
  case PregnancyAction::ShowOverview:
    page_ = PregnancyPage::Dashboard;
    result.render = true;
    break;
  case PregnancyAction::ShowBaby:
    page_ = PregnancyPage::Baby;
    result.render = true;
    break;
  case PregnancyAction::ShowMom:
    page_ = PregnancyPage::Mom;
    result.render = true;
    break;
  case PregnancyAction::OpenWifi:
    wifi_from_clock_ = page_ == PregnancyPage::ClockSetup;
    wifi_menu();
    result.render = true;
    break;
  case PregnancyAction::ProvisionWifi:
  case PregnancyAction::SyncNow:
  case PregnancyAction::ConfirmForget:
    result.wifi_action = action;
    if (action == PregnancyAction::ProvisionWifi) page_ = PregnancyPage::WifiPortal;
    if (action == PregnancyAction::ConfirmForget) wifi_menu();
    result.render = true;
    break;
  case PregnancyAction::ForgetWifi:
    page_ = PregnancyPage::ForgetWifi;
    focus_ = 0; // Cancel is the default.
    result.render = true;
    break;
  case PregnancyAction::Back:
    save_error_ = false;
    if (page_ == PregnancyPage::WifiPortal || page_ == PregnancyPage::ForgetWifi) {
      if (page_ == PregnancyPage::WifiPortal) result.wifi_action = PregnancyAction::Back;
      wifi_menu();
      result.render = true;
      break;
    }
    if (page_ == PregnancyPage::Wifi) {
      if (wifi_from_clock_) {
        page_ = PregnancyPage::ClockSetup;
        focus_ = clock_fields_.active_field();
      } else {
        page_ = PregnancyPage::Settings;
        focus_ = 4;
      }
      result.render = true;
      break;
    }
    if (page_ == PregnancyPage::ConfirmProfile) {
      page_ = PregnancyPage::DateSetup;
      focus_ = 0;
      date_fields_.select_field(0);
    } else if (page_ == PregnancyPage::DateSetup)
      open_source_setup();
    else if (configured_) {
      if (update_progress_from_clock()) page_ = PregnancyPage::Dashboard;
      else open_clock_setup();
    }
    result.render = true;
    break;
  case PregnancyAction::OpenSettings:
    if (showing_week_pages()) {
      page_ = PregnancyPage::Settings;
      focus_ = 0;
      save_error_ = false;
      result.render = true;
    }
    break;
  case PregnancyAction::EditClock:
    open_clock_setup(); result.render = true; break;
  case PregnancyAction::EditProfile:
    open_source_setup(); result.render = true; break;
  case PregnancyAction::ToggleLanguage:
    result.toggle_language = true; result.render = true; break;
  case PregnancyAction::RefreshDisplay:
    result.full_refresh = true; result.render = true; break;
  case PregnancyAction::SaveProfile:
    if (page_ == PregnancyPage::ConfirmProfile) {
      result.save_profile = true; result.render = true;
    }
    break;
  case PregnancyAction::RetryLoad:
    result.retry_load = page_ == PregnancyPage::StorageError; break;
  case PregnancyAction::ResetConfig:
    result.reset_config = page_ == PregnancyPage::StorageError && can_reset_; break;
  default:
    break;
  }
  return result;
}

void PregnancyFlow::profile_loaded(bool found, const PregnancyProfile &profile) {
  configured_ = found;
  if (configured_)
    profile_ = profile;
}

void PregnancyFlow::profile_saved() {
  profile_ = pending_profile_;
  configured_ = true;
  input_error_ = false;
  save_error_ = false;
  if (!update_progress_from_clock()) open_clock_setup();
}

bool PregnancyFlow::settle_after_storage(bool setup_requested) {
  if (page_ == PregnancyPage::ClockSetup)
    return false;
  if (setup_requested) {
    open_source_setup();
  } else if (configured_ &&
             pregnancy_progress_calculate(today_, profile_, progress_)) {
    page_ = PregnancyPage::Dashboard;
    return true;
  } else {
    open_source_setup();
  }
  return false;
}

bool PregnancyFlow::refresh_for_new_day() {
  PregnancyClockTime time;
  if (!clock_.read(time)) {
    open_clock_setup();
    return true;
  }
  const PregnancyDate today = {time.year, time.month, time.day};
  int32_t day_index = 0;
  if (!pregnancy_date_to_day_index(today, day_index) ||
      day_index == last_day_index_)
    return false;
  today_ = today;
  last_day_index_ = day_index;
  return pregnancy_progress_calculate(today, profile_, progress_);
}

void PregnancyFlow::show_storage_error(bool can_reset) {
  page_ = PregnancyPage::StorageError;
  can_reset_ = can_reset;
  focus_ = 0;
}

PregnancyAction PregnancyFlow::focus_action() const {
  if (page_ == PregnancyPage::ClockSetup || page_ == PregnancyPage::DateSetup) {
    const size_t count = page_ == PregnancyPage::ClockSetup ? 5 : 3;
    if (focus_ < count) return static_cast<PregnancyAction>(int(PregnancyAction::Field0) + focus_);
    return focus_ == count ? PregnancyAction::Continue : PregnancyAction::Back;
  }
  if (page_ == PregnancyPage::SourceSetup) {
    constexpr PregnancyAction actions[] = {PregnancyAction::SelectDueDate,
      PregnancyAction::SelectLmp, PregnancyAction::Back};
    return actions[focus_ % (configured_ ? 3 : 2)];
  }
  if (page_ == PregnancyPage::Settings) {
    constexpr PregnancyAction actions[] = {PregnancyAction::EditClock, PregnancyAction::EditProfile,
      PregnancyAction::ToggleLanguage, PregnancyAction::RefreshDisplay, PregnancyAction::OpenWifi, PregnancyAction::Back};
    return actions[focus_ % 6];
  }
  if (page_ == PregnancyPage::Wifi) {
    constexpr PregnancyAction actions[] = {PregnancyAction::ProvisionWifi, PregnancyAction::SyncNow,
      PregnancyAction::ForgetWifi, PregnancyAction::Back};
    return actions[focus_ % 4];
  }
  if (page_ == PregnancyPage::WifiPortal) return PregnancyAction::Back;
  if (page_ == PregnancyPage::ForgetWifi)
    return focus_ % 2 ? PregnancyAction::ConfirmForget : PregnancyAction::Back;
  if (page_ == PregnancyPage::ConfirmProfile)
    return focus_ % 2 ? PregnancyAction::Back : PregnancyAction::SaveProfile;
  if (page_ == PregnancyPage::StorageError)
    return can_reset_ && focus_ % 2 ? PregnancyAction::ResetConfig : PregnancyAction::RetryLoad;
  return PregnancyAction::None;
}

PregnancyFlowResult PregnancyFlow::handle_key(int key) {
  if (key < 0 || key > 3) return {};
  if (showing_week_pages()) {
    if (key == 3) return page_ == PregnancyPage::Dashboard ? handle_action(PregnancyAction::OpenSettings) : PregnancyFlowResult{};
    if (key == 0) return handle_action(PregnancyAction::ShowOverview);
    const int page = page_ == PregnancyPage::Dashboard ? 0 : page_ == PregnancyPage::Baby ? 1 : 2;
    constexpr PregnancyAction actions[] = {PregnancyAction::ShowOverview, PregnancyAction::ShowBaby, PregnancyAction::ShowMom};
    return handle_action(actions[(page + (key == 1 ? 2 : 1)) % 3]);
  }
  if (key == 3) return page_ == PregnancyPage::ClockSetup ? handle_action(PregnancyAction::OpenWifi) : PregnancyFlowResult{};
  if (page_ == PregnancyPage::ClockSetup || page_ == PregnancyPage::DateSetup) {
    DigitFields &fields = page_ == PregnancyPage::ClockSetup ? clock_fields_ : date_fields_;
    const size_t count = fields.field_count();
    if (key == 0 && focus_ >= count) return handle_action(focus_action());
    if (key == 0) {
      ++focus_;
      if (focus_ < count) fields.select_field(focus_);
    } else if (focus_ < count) {
      fields.select_field(focus_);
      fields.adjust(key == 1 ? 1 : -1);
      input_error_ = false;
    } else {
      // From NEXT/SAVE, side keys can select every field or CANCEL again.
      const size_t total = count + 1 + ((configured_ || page_ == PregnancyPage::DateSetup) ? 1 : 0);
      focus_ = (focus_ + (key == 1 ? total - 1 : 1)) % total;
      if (focus_ < count) fields.select_field(focus_);
    }
  } else {
    if (key == 0) return handle_action(focus_action());
    const size_t count = page_ == PregnancyPage::Settings ? 6 :
                         page_ == PregnancyPage::Wifi ? 4 :
                         page_ == PregnancyPage::WifiPortal ? 1 :
                         page_ == PregnancyPage::SourceSetup ? (configured_ ? 3 : 2) :
                         page_ == PregnancyPage::StorageError ? (can_reset_ ? 2 : 1) : 2;
    focus_ = (focus_ + (key == 1 ? count - 1 : 1)) % count;
  }
  PregnancyFlowResult result;
  result.render = true;
  return result;
}

void PregnancyFlow::network_clock_updated() {
  if (page_ == PregnancyPage::ClockSetup || (wifi_page() && wifi_from_clock_)) {
    // Explicit online setup or automatic recovery of an invalid RTC.
    open_clock_setup();
    if (!clock_fields_.complete()) return;
    if (configured_ && update_progress_from_clock()) page_ = PregnancyPage::Dashboard;
    else if (!configured_) open_source_setup();
  }
}
