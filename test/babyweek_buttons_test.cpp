#include <cassert>
#include <cstring>
#include "pregnancy_flow.h"

class Clock final : public PregnancyClockPort {
public:
  bool ready = true;
  PregnancyClockTime time{2026, 12, 4, 12, 30, 0};
  unsigned writes = 0;
  bool read(PregnancyClockTime &v) override { v = time; return ready; }
  bool write(const PregnancyClockTime &v) override { time = v; ready = true; ++writes; return true; }
};
int main() {
  Clock clock;
  PregnancyFlow flow(clock);
  flow.begin(true); // First use requires explicit clock confirmation even if RTC is valid.
  assert(flow.page() == PregnancyPage::ClockSetup);
  for (int i = 0; i < 5; ++i) flow.handle_key(0);
  assert(flow.focus_action() == PregnancyAction::Continue);
  const auto clock_result = flow.handle_key(0);
  assert(clock_result.clock_saved && clock.writes == 1);
  assert(flow.page() == PregnancyPage::SourceSetup);
  flow.handle_key(2); // LMP
  assert(flow.focus_action() == PregnancyAction::SelectLmp);
  flow.handle_key(0);
  assert(flow.page() == PregnancyPage::DateSetup && !flow.due_date_primary());
  for (int i = 0; i < 3; ++i) { flow.handle_key(1); flow.handle_key(0); }
  assert(std::strcmp(flow.date_fields().digits(), "20000101") == 0);
  // A date is not committed until a separate summary confirmation.
  assert(!flow.handle_key(0).save_profile);
  assert(flow.page() == PregnancyPage::ConfirmProfile);
  assert(flow.handle_key(0).save_profile);
  flow.storage_failed();
  assert(flow.save_error() && !flow.configured());
  assert(flow.handle_key(0).save_profile); // retry is possible without losing the candidate
  flow.profile_saved(); flow.settle_after_storage(false);
  assert(flow.configured() && flow.showing_week_pages());
  const auto prior = flow.profile();
  flow.handle_key(2); assert(flow.page() == PregnancyPage::Baby);
  flow.handle_key(2); assert(flow.page() == PregnancyPage::Mom);
  flow.handle_key(0); assert(flow.page() == PregnancyPage::Dashboard);
  flow.handle_key(3); assert(flow.page() == PregnancyPage::Settings);
  flow.handle_key(2); flow.handle_key(0); // pregnancy settings
  assert(flow.page() == PregnancyPage::SourceSetup);
  flow.handle_key(0); // due date
  flow.handle_key(1); // edit year
  for (int i = 0; i < 3; ++i) flow.handle_key(0); // next/save
  flow.handle_key(2); // cancel
  assert(flow.focus_action() == PregnancyAction::Back);
  flow.handle_key(0);
  assert(flow.profile().estimated_due_date.year == prior.estimated_due_date.year);
  flow.handle_action(PregnancyAction::Back);
  flow.handle_key(3); // settings
  flow.handle_key(2); flow.handle_key(2);
  assert(flow.handle_key(0).toggle_language);
  flow.handle_key(2); assert(flow.handle_key(0).full_refresh);
  flow.handle_key(2); flow.handle_key(0);
  assert(flow.page() == PregnancyPage::Wifi);
  assert(flow.handle_key(0).wifi_action == PregnancyAction::ProvisionWifi);
  assert(flow.page() == PregnancyPage::WifiPortal);
  assert(flow.handle_key(0).wifi_action == PregnancyAction::Back);
  flow.handle_key(2);
  assert(flow.handle_key(0).wifi_action == PregnancyAction::SyncNow);
  flow.handle_key(2); flow.handle_key(0);
  assert(flow.page() == PregnancyPage::ForgetWifi);
  assert(flow.handle_key(0).wifi_action == PregnancyAction::None); // defaults to cancel
  flow.handle_key(1); flow.handle_key(0);
  assert(flow.page() == PregnancyPage::Settings);
  flow.handle_key(2); flow.handle_key(0); // back
  assert(flow.page() == PregnancyPage::Dashboard);
  clock.ready = false;
  assert(flow.refresh_for_new_day() && flow.page() == PregnancyPage::ClockSetup);
  // Touch entry auto-advances the same focus used by physical keys.
  flow.handle_action(PregnancyAction::Field1);
  flow.handle_action(PregnancyAction::Digit1);
  flow.handle_action(PregnancyAction::Digit2);
  assert(flow.focus_action() == PregnancyAction::Field2);
  flow.handle_key(0);
  assert(flow.focus_action() == PregnancyAction::Field3);
  flow.handle_key(3);
  assert(flow.page() == PregnancyPage::Wifi);
  flow.handle_action(PregnancyAction::Back);
  assert(flow.page() == PregnancyPage::ClockSetup && flow.focus_action() == PregnancyAction::Field3);
  clock.ready = true;
  flow.network_clock_updated();
  assert(flow.page() == PregnancyPage::Dashboard);
  flow.show_storage_error(false);
  flow.handle_key(2); assert(flow.focus_action() == PregnancyAction::RetryLoad);
  assert(flow.handle_key(0).retry_load);
  flow.show_storage_error(true); flow.handle_key(2);
  assert(flow.handle_key(0).reset_config);
}
