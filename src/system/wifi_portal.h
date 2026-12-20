#pragma once
#include <cstddef>
#include <cstdint>

namespace wifi_portal {
// Respond only to a single IN question. Address bytes are in network order.
size_t dns_reply(uint8_t *packet, size_t length, size_t capacity, uint32_t address);

struct Networks {
  static constexpr size_t limit = 24;
  char names[limit][33]{};
  size_t count = 0;
  void add(const char *name);
  // Worst case for a 32-byte SSID is 32 HTML entities of six bytes each.
  using Escaped = char[193];
  void escape(size_t index, Escaped &out) const;
};
} // namespace wifi_portal
