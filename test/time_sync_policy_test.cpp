#include "time_sync_policy.h"
#include "sticky_sleep_schedule.h"
#include <cassert>
#include <cstring>
#include <string>

int main() {
  using namespace time_sync;
  Network out;
  auto parse = [&](std::string form) {
    return parse_form(form.data(), form.size(), "abc", out);
  };
  assert(parse("token=abc&password=good%26%2B%3D%25&ssid=%E5%AE%B6+WiFi&offset=480"));
  assert(std::string(out.ssid) == "家 WiFi" && std::string(out.password) == "good&+=%");
  assert(out.zone == 80 && valid(out));
  assert(!parse("ssid=a&password=12345678&offset=480&token=wrong"));
  assert(!parse("ssid=a&ssid=b&password=12345678&offset=480&token=abc"));
  assert(!parse("ssid=a&password=12345678&offset=480"));
  assert(!parse("ssid=a&password=12345678&offset=480&token=abc&extra=x"));
  assert(!parse(std::string(513, 'x')));
  assert(!parse("ssid=x%00y&password=12345678&offset=480&token=abc"));
  assert(!parse("ssid=x%1&password=12345678&offset=480&token=abc"));
  assert(!parse("ssid=a&password=1234567&offset=480&token=abc"));
  assert(!parse("ssid=a&password=12345678&offset=841&token=abc"));
  assert(!parse("ssid=a&password=12345678&offset=1&token=abc"));
  assert(!parse("ssid=" + std::string(33,'x') + "&password=12345678&offset=480&token=abc"));
  assert(std::string(out.ssid) == "家 WiFi"); // invalid forms cannot replace existing details
  assert(parse("ssid=" + std::string(32,'x') + "&password=" + std::string(63,'y') + "&offset=-210&token=abc"));
  assert(out.zone == 34);
  constexpr uint32_t midnight = 1735689600U; // 2025-01-01 UTC
  const uint32_t today = midnight / 86400;
  StickyScheduler schedule;
  sticky_sleep_schedule_configure(schedule, midnight - 600, 0);
  const auto wake = midnight - 600 + sticky_sleep_schedule_wake_us(schedule, midnight - 600) / 1000000;
  assert(wake == midnight + 45 && !due(wake, today - 1));
  // Model a failed connection on day one and a reboot after each attempt.
  uint32_t marker = today - 1;
  unsigned attempts = 0;
  for (uint32_t t = wake; t < midnight + 2 * 86400; ++t) {
    if (due(t, marker)) {
      assert(t % 86400 == 60);
      marker = t / 86400;
      ++attempts;
    }
  }
  assert(attempts == 2);
  assert(due(midnight + 60, today - 1));
  assert(!due(midnight + 61, today));
  assert(!due(midnight + 86399, today)); // same-day reboot after an offline attempt
  assert(due(midnight + 86400 + 43200, today)); // late boot
  uint32_t local = 0;
  assert(local_seconds(midnight - 60, 80, local) && local == midnight + 28740);
  assert(local_seconds(midnight, 34, local) && local == midnight - 12600);
  assert(local_seconds(midnight, 0, local) && local == midnight - 43200);
  assert(local_seconds(midnight, 104, local) && local == midnight + 50400);
  assert(!local_seconds(0, 80, local));
  assert(!local_seconds(4102444800LL, 80, local));
  assert(!local_seconds(midnight, 105, local));
}
