#pragma once
#include <cstddef>
#include <cstdint>

namespace time_sync {
// A stable NVS blob. Quarter hours from UTC-12 support fractional offsets.
struct Network {
  uint8_t version = 1;
  uint8_t zone = 80; // UTC+8
  char ssid[33]{};
  char password[64]{};
};
static_assert(sizeof(Network) == 99);
bool valid(const Network &network);
bool parse_form(char *body, size_t length, const char *token, Network &out);
bool due(uint32_t rtc_seconds, uint32_t attempted_day);
bool local_seconds(int64_t utc, uint8_t zone, uint32_t &local);
} // namespace time_sync
