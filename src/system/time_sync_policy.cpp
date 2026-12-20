#include "time_sync_policy.h"
#include <cstring>

namespace time_sync {
bool valid(const Network &n) {
  const size_t name = strnlen(n.ssid, sizeof n.ssid);
  const size_t pass = strnlen(n.password, sizeof n.password);
  return n.version == 1 && n.zone <= 104 && name > 0 && name <= 32 &&
         pass >= 8 && pass <= 63;
}

static int hex(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

static bool decode(char *text) {
  char *dst = text;
  while (*text) {
    unsigned char c = *text++;
    if (c == '+') c = ' ';
    else if (c == '%') {
      if (!text[0] || !text[1] || hex(text[0]) < 0 || hex(text[1]) < 0) return false;
      c = hex(text[0]) * 16 + hex(text[1]);
      text += 2;
    }
    if (c < 32 || c == 127) return false;
    *dst++ = char(c);
  }
  *dst = 0;
  return true;
}

// The HTTP handler supplies a writable, length + 1 byte buffer.
bool parse_form(char *body, size_t length, const char *token, Network &out) {
  if (!body || !token || !*token || length == 0 || length > 512 ||
      std::memchr(body, 0, length)) return false;
  body[length] = 0;
  Network candidate;
  unsigned seen = 0;
  while (body) {
    char *part = body;
    body = std::strchr(part, '&');
    if (body) *body++ = 0;
    char *value = std::strchr(part, '=');
    if (!value) return false;
    *value++ = 0;
    if (!decode(value)) return false;
    unsigned field = 0;
    if (!std::strcmp(part, "ssid")) {
      field = 1;
      if (std::strlen(value) > 32) return false;
      std::strcpy(candidate.ssid, value);
    } else if (!std::strcmp(part, "password")) {
      field = 2;
      if (std::strlen(value) > 63) return false;
      std::strcpy(candidate.password, value);
    } else if (!std::strcmp(part, "offset")) {
      field = 4;
      const bool negative = *value == '-';
      if (negative) ++value;
      if (!*value || std::strlen(value) > 3) return false;
      int minutes = 0;
      while (*value) {
        if (*value < '0' || *value > '9') return false;
        minutes = minutes * 10 + *value++ - '0';
      }
      if (negative) minutes = -minutes;
      if (minutes < -720 || minutes > 840 || minutes % 15) return false;
      candidate.zone = (minutes + 720) / 15;
    } else if (!std::strcmp(part, "token")) {
      field = 8;
      if (std::strcmp(value, token)) return false;
    } else return false;
    if (seen & field) return false;
    seen |= field;
  }
  if (seen != 15 || !valid(candidate)) return false;
  out = candidate;
  return true;
}

bool due(uint32_t rtc_seconds, uint32_t attempted_day) {
  // Same 00:01 event as the coordinator. A late boot catches up once.
  return rtc_seconds % 86400 >= 60 && rtc_seconds / 86400 != attempted_day;
}

bool local_seconds(int64_t utc, uint8_t zone, uint32_t &local) {
  if (zone > 104 || utc < 1704067200LL || utc >= 4102495200LL) return false;
  const int64_t seconds = utc + (int(zone) - 48) * 900;
  if (seconds >= 4102444800LL) return false; // RTC only through 2099
  local = uint32_t(seconds);
  return true;
}
} // namespace time_sync
