#include "wifi_portal.h"
#include <cstring>

namespace wifi_portal {
size_t dns_reply(uint8_t *packet, size_t length, size_t capacity, uint32_t address) {
  if (!packet || length < 17 || length > capacity || (packet[2] & 0xf8) ||
      packet[4] != 0 || packet[5] != 1) return 0;
  size_t end = 12;
  while (end < length && packet[end]) {
    const size_t label = packet[end++];
    if (label > 63 || label > length - end) return 0;
    end += label;
  }
  if (end > 266 || length - end < 5 || packet[end + 3] || packet[end + 4] != 1)
    return 0;
  const bool ipv4 = packet[end + 1] == 0 && packet[end + 2] == 1;
  end += 5;
  // Ignore EDNS additions. A short TTL avoids polluting the phone's cache.
  constexpr uint8_t answer[] = {0xc0, 12, 0, 1, 0, 1, 0, 0, 0, 0, 0, 4};
  if (ipv4 && capacity - end < sizeof answer + sizeof address) return 0;
  packet[2] = 0x84 | (packet[2] & 1);
  packet[3] = 0;
  std::memset(packet + 6, 0, 6);
  if (!ipv4) return end;
  packet[7] = 1;
  std::memcpy(packet + end, answer, sizeof answer);
  std::memcpy(packet + end + sizeof answer, &address, sizeof address);
  return end + sizeof answer + sizeof address;
}

void Networks::add(const char *name) {
  if (count == limit || !name || !*name || strnlen(name, 33) > 32) return;
  for (const auto *p = name; *p; ++p)
    if (static_cast<unsigned char>(*p) < 32 || *p == 127) return;
  for (size_t i = 0; i < count; ++i)
    if (!std::strcmp(names[i], name)) return;
  std::strcpy(names[count++], name);
}

void Networks::escape(size_t index, Escaped &out) const {
  char *dst = out;
  if (index < count) {
    for (const char *p = names[index]; *p; ++p) {
      const char *entity = nullptr;
      switch (*p) {
        case '&': entity = "&amp;"; break;
        case '<': entity = "&lt;"; break;
        case '>': entity = "&gt;"; break;
        case '"': entity = "&quot;"; break;
        case 39: entity = "&#39;"; break;
        default: *dst++ = *p; continue;
      }
      while (*entity) *dst++ = *entity++;
    }
  }
  *dst = 0;
}
} // namespace wifi_portal
