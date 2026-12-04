#include "app_registry.h"

#include "pregnancy_app.h"

namespace {

const StickyAppDescriptor kApps[] = {
    {StickyAppId::Pregnancy, "pregnancy", "Baby Week",
     StickyAppRotationPolicy::FollowDevice, pregnancy_app_start,
     pregnancy_app_pause, pregnancy_app_resume,
     pregnancy_app_prepare_power_sleep, pregnancy_app_power_sleep_timeout_ms,
     pregnancy_app_sleep_allowed, nullptr, pregnancy_app_draw_sleep_status},

};

} // namespace

const StickyAppDescriptor *sticky_app_registry_data() { return kApps; }
size_t sticky_app_registry_count() { return sizeof(kApps) / sizeof(kApps[0]); }

const StickyAppDescriptor *sticky_app_registry_find(StickyAppId id) {
  for (const StickyAppDescriptor &app : kApps) {
    if (app.id == id)
      return &app;
  }
  return nullptr;
}
