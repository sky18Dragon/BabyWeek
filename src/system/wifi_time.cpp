#include "wifi_time.h"
#include "wifi_portal.h"
#include "lwip/sockets.h"
#include "time_sync_policy.h"
#include "esp_event.h"
#include "bootloader_random.h"
#include <atomic>
#include "esp_http_server.h"
#include "esp_netif.h"
#include "esp_netif_sntp.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "nvs.h"
#include <cstdio>
#include <cstring>
#include <ctime>

namespace wifi_time {
namespace {
using time_sync::Network;
static_assert(HTTPD_MAX_REQ_HDR_LEN >= 4096,
              "Update CONFIG_HTTPD_MAX_REQ_HDR_LEN in cached sdkconfig to match sdkconfig.defaults");
constexpr char kNamespace[] = "bw_time";
constexpr int64_t kSecond = 1000000;
constexpr char kForm[] =
#include "wifi_setup.inc"
;
TimeSyncView ui;
Network saved, pending;
bool replacing = false;
uint32_t attempted_day = 0;
bool invalid_attempted = false;
bool initialized = false;
std::atomic<bool> got_ip{false};
void ip_ready(void *, esp_event_base_t, int32_t, void *data) {
  auto *event = static_cast<ip_event_got_ip_t *>(data);
  if (event->ip_info.ip.addr) got_ip.store(true);
}
bool running = false;
bool sntp = false;
esp_netif_t *station = nullptr;
esp_netif_t *ap = nullptr;
httpd_handle_t server = nullptr;
QueueHandle_t submissions = nullptr;
char token[33]{};
int64_t deadline = 0;
int64_t close_at = 0;
int64_t next_poll = 0;
bool second_server = false;

// Like ESP-IDF's captive_portal example, answer DNS on the temporary
// SoftAP and redirect HTTP connectivity probes. No listeners remain on STA.
int dns_socket = -1;
uint32_t portal_ip = 0;
wifi_portal::Networks networks;

bool start_dns() {
  esp_netif_ip_info_t info{};
  if (esp_netif_get_ip_info(ap, &info) != ESP_OK || !info.ip.addr) return false;
  portal_ip = info.ip.addr;
  sockaddr_in local{};
  local.sin_family = AF_INET;
  local.sin_port = htons(53);
  local.sin_addr.s_addr = portal_ip;
  dns_socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  return dns_socket >= 0 &&
         bind(dns_socket, reinterpret_cast<sockaddr *>(&local), sizeof local) == 0;
}

void poll_dns() {
  // Bounded work per app tick, even if the phone sends many probes together.
  for (int i = 0; i < 6; ++i) {
    sockaddr_in peer{};
    socklen_t size = sizeof peer;
    uint8_t buf[512];
    auto *addr = reinterpret_cast<sockaddr *>(&peer);
    const auto n = recvfrom(dns_socket, buf, sizeof buf, MSG_DONTWAIT, addr, &size);
    if (n <= 0) break;
    const auto len = wifi_portal::dns_reply(buf, n, sizeof buf, portal_ip);
    if (len) sendto(dns_socket, buf, len, 0, addr, size);
  }
}

esp_err_t redirect(httpd_req_t *req) {
  httpd_resp_set_status(req, "302 Found");
  httpd_resp_set_hdr(req, "Location", "http://192.168.4.1/");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  return httpd_resp_sendstr(req, "<a href='http://192.168.4.1/'>BabyWeek Wi-Fi</a>");
}

// Only the HTTP server task accesses the scan cache while it is running.
// Queue the initial scan while the e-paper shows the temporary credentials.
void scan(void *) {
  networks = {};
  if (esp_wifi_scan_start(nullptr, true) != ESP_OK) return;
  uint16_t count = 0;
  if (esp_wifi_scan_get_ap_num(&count) == ESP_OK) {
    for (uint16_t i = 0; i < count && networks.count < networks.limit; ++i) {
      wifi_ap_record_t record{};
      if (esp_wifi_scan_get_ap_record(&record) != ESP_OK) break;
      switch (record.authmode) {
      case WIFI_AUTH_WPA2_PSK:
      case WIFI_AUTH_WPA_WPA2_PSK:
      case WIFI_AUTH_WPA3_PSK:
      case WIFI_AUTH_WPA2_WPA3_PSK:
        networks.add(reinterpret_cast<const char *>(record.ssid));
        break;
      default: break;
      }
    }
  }
  esp_wifi_clear_ap_list();
  ESP_LOGI("BabyWeek", "portal=scan choices=%u", unsigned(networks.count));
}

esp_err_t choices(httpd_req_t *req, bool manual) {
  auto send = [&](const char *s) { return httpd_resp_sendstr_chunk(req, s); };
  if (manual || !networks.count) {
    if (!manual && send("<small>未发现可用网络，请重新扫描或手动输入。</small>") != ESP_OK)
      return ESP_FAIL;
    return send("<input id=s name=ssid required maxlength=32 placeholder='输入网络名称' autocapitalize=none spellcheck=false>"
                "<nav><a href='/scan'>重新扫描</a><a href='/'>返回列表</a></nav>");
  }
  if (send("<select id=s name=ssid required><option value='' selected disabled>请选择 Wi-Fi</option>") != ESP_OK)
    return ESP_FAIL;
  for (size_t i = 0; i < networks.count; ++i) {
    wifi_portal::Networks::Escaped name;
    networks.escape(i, name);
    char option[440];
    std::snprintf(option, sizeof option, "<option value=\"%s\">%s</option>", name, name);
    if (send(option) != ESP_OK) return ESP_FAIL;
  }
  return send("</select><nav><a href='/scan'>重新扫描</a><a href='/manual'>手动输入网络名</a></nav>");
}

bool put(const char *key, const void *data, size_t length) {
  nvs_handle_t handle;
  if (nvs_open(kNamespace, NVS_READWRITE, &handle) != ESP_OK) return false;
  const bool ok = nvs_set_blob(handle, key, data, length) == ESP_OK && nvs_commit(handle) == ESP_OK;
  nvs_close(handle);
  return ok;
}

bool read_blob(nvs_handle_t handle, const char *key, void *data, size_t length) {
  size_t size = length;
  return nvs_get_blob(handle, key, data, &size) == ESP_OK && size == length;
}

bool mark(uint32_t now) {
  if (!now) { invalid_attempted = true; return true; }
  const auto day = now / 86400;
  if (day == attempted_day) return true;
  attempted_day = day; // even on NVS failure, avoid a retry loop while awake
  return put("attempt", &day, sizeof day);
}

void stop() {
  if (server) { httpd_stop(server); server = nullptr; }
  if (dns_socket >= 0) { close(dns_socket); dns_socket = -1; }
  networks = {};
  if (submissions) { vQueueDelete(submissions); submissions = nullptr; }
  if (sntp) { esp_netif_sntp_deinit(); sntp = false; }
  if (running) { esp_wifi_stop(); running = false; }
  std::memset(ui.access_key, 0, sizeof ui.access_key);
  std::memset(token, 0, sizeof token);
  pending = {};
  replacing = false;
  close_at = 0;
}

void finish(SyncStatus status) {
  stop();
  ui.status = status;
}

bool init() {
  if (initialized) return true;
  // ESP-IDF 5.4.1 examples/protocols/http_server/captive_portal and
  // examples/wifi/getting_started/station. No radio is started on a fresh boot.
  static bool net_ready = false;
  if (!net_ready) {
    if (esp_netif_init() != ESP_OK) return false;
    auto err = esp_event_loop_create_default();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) return false;
    net_ready = true;
  }
  if (!ap) ap = esp_netif_create_default_wifi_ap();
  if (!station) station = esp_netif_create_default_wifi_sta();
  if (!station || !ap) return false;
  esp_log_level_set("wifi", ESP_LOG_NONE);
  // The captive portal can receive unrelated traffic. Do not log request URIs.
  esp_log_level_set("httpd_uri", ESP_LOG_ERROR);
  wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
  cfg.nvs_enable = 0;
  if (esp_wifi_init(&cfg) != ESP_OK) return false;
  if (esp_wifi_set_storage(WIFI_STORAGE_RAM) != ESP_OK) {
    esp_wifi_deinit();
    return false;
  }
  if (esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, ip_ready, nullptr) != ESP_OK) {
    esp_wifi_deinit();
    return false;
  }
  initialized = true;
  return true;
}

bool start(wifi_mode_t mode, wifi_interface_t iface, wifi_config_t &cfg) {
  if (esp_wifi_set_mode(mode) != ESP_OK || esp_wifi_set_config(iface, &cfg) != ESP_OK ||
      esp_wifi_start() != ESP_OK) return false;
  running = true;
  return true;
}

esp_err_t form(httpd_req_t *req) {
  char host[40]{};
  if (httpd_req_get_hdr_value_str(req, "Host", host, sizeof host) != ESP_OK ||
      (std::strcmp(host, "192.168.4.1") && std::strcmp(host, "192.168.4.1:80")))
    return redirect(req);
  const bool manual = !std::strcmp(req->uri, "/manual");
  if (!std::strcmp(req->uri, "/scan")) scan(nullptr);
  constexpr char marker[] = "<!--NETWORKS-->";
  const char *slot = std::strstr(kForm, marker);
  if (!slot) return ESP_FAIL;
  ESP_LOGI("BabyWeek", "portal=form manual=%u", unsigned(manual));
  httpd_resp_set_type(req, "text/html; charset=utf-8");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  httpd_resp_set_hdr(req, "X-Frame-Options", "DENY");
  if (httpd_resp_send_chunk(req, kForm, slot - kForm) != ESP_OK ||
      choices(req, manual) != ESP_OK ||
      httpd_resp_sendstr_chunk(req, slot + sizeof marker - 1) != ESP_OK ||
      httpd_resp_sendstr_chunk(req, token) != ESP_OK ||
      httpd_resp_sendstr_chunk(req, "\"></form></main></html>") != ESP_OK) return ESP_FAIL;
  return httpd_resp_send_chunk(req, nullptr, 0);
}

esp_err_t submit(httpd_req_t *req) {
  char body[513]{};
  if (req->content_len == 0 || req->content_len >= sizeof body)
    return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid form size");
  size_t total = 0;
  const int64_t until = esp_timer_get_time() + 4 * kSecond;
  while (total < req->content_len) {
    if (esp_timer_get_time() > until) return ESP_FAIL;
    int n = httpd_req_recv(req, body + total, req->content_len - total);
    if (n <= 0) return ESP_FAIL;
    total += n;
  }
  Network value;
  httpd_resp_set_type(req, "text/html; charset=utf-8");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  if (!time_sync::parse_form(body, total, token, value))
    return httpd_resp_sendstr(req, "<meta name=viewport content='width=device-width'><p>Check SSID (1-32 bytes) and password (8-63 bytes).</p><a href='/'>Retry</a>");
  if (xQueueSend(submissions, &value, 0) != pdTRUE)
    return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Already submitted");
  ESP_LOGI("BabyWeek", "portal=submitted");
  return httpd_resp_sendstr(req, "<meta name=viewport content='width=device-width'><h2>BabyWeek</h2><p>已接收，请在设备上查看连接结果。</p><p>Check the device for the result.</p>");
}

bool start_server() {
  submissions = xQueueCreate(1, sizeof(Network));
  if (!submissions) return false;
  httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
  cfg.stack_size = 8192;
  cfg.uri_match_fn = httpd_uri_match_wildcard;
  cfg.max_open_sockets = 5;
  cfg.lru_purge_enable = true;
  cfg.recv_wait_timeout = 2;
  cfg.send_wait_timeout = 2;
  if (httpd_start(&server, &cfg) != ESP_OK) return false;
  httpd_uri_t route{};
  route.uri = "/";
  route.method = HTTP_GET;
  route.handler = form;
  if (httpd_register_uri_handler(server, &route) != ESP_OK) return false;
  route.uri = "/manual";
  if (httpd_register_uri_handler(server, &route) != ESP_OK) return false;
  route.uri = "/scan";
  if (httpd_register_uri_handler(server, &route) != ESP_OK) return false;
  route.uri = "/*";
  route.handler = redirect;
  if (httpd_register_uri_handler(server, &route) != ESP_OK) return false;
  route.uri = "/join";
  route.method = HTTP_POST;
  route.handler = submit;
  return httpd_register_uri_handler(server, &route) == ESP_OK &&
         httpd_queue_work(server, scan, nullptr) == ESP_OK;
}

void connect(const Network &network, bool replace) {
  got_ip.store(false);
  wifi_config_t config{};
  std::memcpy(config.sta.ssid, network.ssid, std::strlen(network.ssid));
  std::memcpy(config.sta.password, network.password, std::strlen(network.password));
  config.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
  config.sta.sae_pwe_h2e = WPA3_SAE_PWE_BOTH;
  if (!init() || !start(WIFI_MODE_STA, WIFI_IF_STA, config) || esp_wifi_connect() != ESP_OK) {
    finish(SyncStatus::StartError);
    return;
  }
  replacing = replace;
  if (replace) pending = network;
  deadline = esp_timer_get_time() + 15 * kSecond;
  ui.status = SyncStatus::Connecting;
}

bool start_sntp(bool fallback) {
  if (sntp) { esp_netif_sntp_deinit(); sntp = false; }
  const char *host = fallback ? "pool.ntp.org" : "ntp.aliyun.com";
  esp_sntp_config_t config = ESP_NETIF_SNTP_DEFAULT_CONFIG(host);
  if (esp_netif_sntp_init(&config) != ESP_OK) return false;
  sntp = true;
  second_server = fallback;
  deadline = esp_timer_get_time() + 10 * kSecond;
  ui.status = SyncStatus::Synchronizing;
  return true;
}
} // namespace

void load() {
  nvs_handle_t handle;
  auto err = nvs_open(kNamespace, NVS_READONLY, &handle);
  if (err == ESP_ERR_NVS_NOT_FOUND) return;
  if (err != ESP_OK) { ui.status = SyncStatus::StorageError; return; }
  Network network;
  size_t size = sizeof network;
  err = nvs_get_blob(handle, "network", &network, &size);
  if (err == ESP_OK && size == sizeof network && time_sync::valid(network)) {
    saved = network;
    ui.status = SyncStatus::Ready;
    ui.offset_minutes = (int(saved.zone) - 48) * 15;
    uint32_t value;
    if (read_blob(handle, "attempt", &value, sizeof value)) attempted_day = value;
    if (read_blob(handle, "success", &value, sizeof value)) ui.last_success = value;
  } else if (err != ESP_ERR_NVS_NOT_FOUND) ui.status = SyncStatus::StorageError;
  nvs_close(handle);
}

const TimeSyncView &view() { return ui; }
bool configured() { return time_sync::valid(saved); }
bool busy() { return ui.status == SyncStatus::Portal || ui.status == SyncStatus::Connecting ||
                     ui.status == SyncStatus::Synchronizing; }

void provision() {
  if (busy()) return;
  // Radio is stopped. This board uses an I2C fuel gauge, not the ADC.
  bootloader_random_enable();
  wifi_config_t config{};
  std::snprintf(ui.hotspot, sizeof ui.hotspot, "BABYWEEK-%04X", unsigned(esp_random() & 0xffff));
  std::strcpy(reinterpret_cast<char *>(config.ap.ssid), ui.hotspot);
  config.ap.max_connection = 1;
  config.ap.channel = 1;
  config.ap.authmode = WIFI_AUTH_WPA2_PSK;
  constexpr char alphabet[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
  for (size_t i = 0; i < 12; ++i) ui.access_key[i] = alphabet[esp_random() % (sizeof alphabet - 1)];
  std::strcpy(reinterpret_cast<char *>(config.ap.password), ui.access_key);
  bootloader_random_disable();
  if (!init() || !start(WIFI_MODE_APSTA, WIFI_IF_AP, config)) { finish(SyncStatus::StartError); return; }
  for (int i = 0; i < 4; ++i) std::snprintf(token + 8 * i, 9, "%08x", unsigned(esp_random()));
  if (!start_dns() || !start_server()) { finish(SyncStatus::StartError); return; }
  ui.status = SyncStatus::Portal;
  deadline = esp_timer_get_time() + 300 * kSecond;
}

void cancel() {
  finish(configured() ? SyncStatus::Ready : SyncStatus::NotConfigured);
}

void forget() {
  if (busy()) return;
  nvs_handle_t handle;
  auto err = nvs_open(kNamespace, NVS_READWRITE, &handle);
  if (err == ESP_OK) {
    err = nvs_erase_all(handle); // only the dedicated bw_time namespace
    if (err == ESP_OK) err = nvs_commit(handle);
    nvs_close(handle);
  }
  if (err != ESP_OK) { ui.status = SyncStatus::StorageError; return; }
  saved = {};
  ui = {};
  attempted_day = 0;
  invalid_attempted = false;
}

void sync(uint32_t local_now) {
  if (busy()) return;
  if (!configured()) { ui.status = SyncStatus::NotConfigured; return; }
  if (!mark(local_now)) { ui.status = SyncStatus::StorageError; return; }
  connect(saved, false);
}

void automatic(uint32_t local_now, bool invalid_clock) {
  if (!configured() || busy()) return;
  if (invalid_clock ? !invalid_attempted : time_sync::due(local_now, attempted_day))
    sync(invalid_clock ? 0 : local_now);
}

Change poll(uint32_t local_now, uint32_t &sample) {
  const int64_t now = esp_timer_get_time();
  if (dns_socket >= 0) poll_dns();
  if (!busy() || now < next_poll) return Change::None;
  next_poll = now + 200000;
  if (ui.status == SyncStatus::Portal) {
    if (!close_at && xQueueReceive(submissions, &pending, 0) == pdTRUE)
      close_at = now + 800000; // allow the browser to receive the acknowledgement
    if (close_at && now >= close_at) {
      const auto candidate = pending;
      stop(); // no HTTP server on the home network
      connect(candidate, true);
    } else if (!close_at && now >= deadline) finish(SyncStatus::Expired);
    else return Change::None;
  } else if (ui.status == SyncStatus::Connecting) {
    if (got_ip.load() && esp_netif_is_netif_up(station)) {
      if (replacing) {
        if (!put("network", &pending, sizeof pending)) {
          finish(SyncStatus::StorageError);
          return Change::State;
        }
        saved = pending;
        ui.offset_minutes = (int(saved.zone) - 48) * 15;
        if (!mark(local_now)) { finish(SyncStatus::StorageError); return Change::State; }
      }
      if (!start_sntp(false)) finish(SyncStatus::TimeUnavailable);
    } else if (now >= deadline) finish(SyncStatus::Offline);
    else return Change::None;
  } else {
    if (esp_netif_sntp_sync_wait(0) == ESP_OK) {
      const bool ok = time_sync::local_seconds(std::time(nullptr), saved.zone, sample);
      finish(ok ? SyncStatus::Synced : SyncStatus::TimeUnavailable);
      if (ok) return Change::Sample;
    } else if (now >= deadline) {
      if (second_server || !start_sntp(true)) finish(SyncStatus::TimeUnavailable);
    } else return Change::None;
  }
  return Change::State;
}

void complete(bool clock_written, uint32_t sample) {
  if (!clock_written) { ui.status = SyncStatus::ClockError; return; }
  ui.last_success = sample;
  invalid_attempted = false;
  if (!mark(sample) || !put("success", &sample, sizeof sample)) ui.status = SyncStatus::StorageError;
}
} // namespace wifi_time
