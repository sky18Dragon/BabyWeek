#include "wifi_portal.h"
#include <cassert>
#include <cstring>
#include <string>

int main() {
  using namespace wifi_portal;
  uint8_t query[] = {1, 2, 1, 0, 0, 1, 0, 0, 0, 0, 0, 1,
                     3, 'w', 'w', 'w', 4, 't', 'e', 's', 't', 0, 0, 1, 0, 1};
  uint8_t buf[512]{};
  const uint8_t ip[] = {192, 168, 4, 1};
  uint32_t address;
  std::memcpy(&address, ip, sizeof address);
  std::memcpy(buf, query, sizeof query);
  for (size_t n = 0; n < sizeof query; ++n)
    assert(!dns_reply(buf, n, sizeof buf, address));
  assert(!dns_reply(buf, sizeof query, sizeof query, address));
  const size_t len = dns_reply(buf, sizeof query + 11, sizeof buf, address);
  assert(len == sizeof query + 16 && buf[0] == 1 && buf[1] == 2);
  assert(buf[2] == 0x85 && buf[7] == 1 && !buf[11]);
  assert(std::memcmp(buf + len - 4, ip, 4) == 0);
  assert(!dns_reply(buf, len, sizeof buf, address)); // never answer responses
  std::memcpy(buf, query, sizeof query);
  buf[23] = 28; // AAAA
  assert(dns_reply(buf, sizeof query, sizeof buf, address) == sizeof query && !buf[7]);
  std::memcpy(buf, query, sizeof query);
  buf[12] = 0xc0;
  assert(!dns_reply(buf, sizeof query, sizeof buf, address));

  Networks list;
  list.add("");
  list.add("invalid\n");
  list.add(std::string(33, 'a').c_str());
  list.add("家里 & <'>\"");
  list.add("家里 & <'>\"");
  assert(list.count == 1);
  Networks::Escaped name;
  list.escape(0, name);
  assert(std::string(name) == "家里 &amp; &lt;&#39;&gt;&quot;");
  list.add(std::string(32, '"').c_str());
  list.escape(1, name);
  assert(std::strlen(name) == 192);
  for (unsigned i = 0; i < 50; ++i) list.add(std::to_string(i).c_str());
  assert(list.count == Networks::limit);
}
