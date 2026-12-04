#include <cassert>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include "babyweek_config.h"
#include "nvs.h"

namespace {
std::map<std::string, std::vector<uint8_t>> disk, staged;
bool exists = false, write_fail = false, commit_fail = false, read_fail = false, truncate_commit = false;
unsigned writes = 0;
BabyWeekConfig sample() {
  BabyWeekConfig c;
  c.has_profile = true; c.clock_confirmed = true;
  assert(pregnancy_profile_from_due_date({2027, 2, 20}, c.profile));
  return c;
}
void reset() {
  disk.clear(); staged.clear(); exists = false;
  write_fail = commit_fail = read_fail = truncate_commit = false;
  writes = 0;
}
void store(const char *key, const BabyWeekRecord &r) {
  exists = true; disk[key] = {r.begin(), r.end()};
}
}
esp_err_t nvs_open(const char *name, nvs_open_mode_t mode, nvs_handle_t *h) {
  assert(std::strcmp(name, "babyweek") == 0); // never touches legacy namespaces
  if (!exists && mode == NVS_READONLY) return ESP_ERR_NVS_NOT_FOUND;
  exists = true; *h = 1; return ESP_OK;
}
esp_err_t nvs_get_blob(nvs_handle_t, const char *key, void *out, size_t *size) {
  if (read_fail) return ESP_FAIL;
  const auto it = disk.find(key);
  if (it == disk.end()) return ESP_ERR_NVS_NOT_FOUND;
  if (*size < it->second.size()) return ESP_ERR_NVS_INVALID_LENGTH;
  *size = it->second.size();
  std::memcpy(out, it->second.data(), *size); return ESP_OK;
}
esp_err_t nvs_set_blob(nvs_handle_t, const char *key, const void *data, size_t size) {
  ++writes;
  if (write_fail) return ESP_FAIL;
  const auto *p = static_cast<const uint8_t *>(data);
  staged[key] = {p, p + size}; return ESP_OK;
}
esp_err_t nvs_commit(nvs_handle_t) {
  if (commit_fail) return ESP_FAIL;
  for (auto entry : staged) {
    if (truncate_commit) entry.second.resize(8);
    disk[entry.first] = entry.second;
  }
  staged.clear(); return ESP_OK;
}
void nvs_close(nvs_handle_t) { staged.clear(); }

int main() {
  reset();
  BabyWeekConfig loaded;
  assert(babyweek_config_load(loaded) == BabyWeekLoad::Missing && writes == 0);
  auto config = sample();
  assert(babyweek_config_save(config) == ESP_OK);
  assert(disk.size() == 1 && writes == 1);
  assert(babyweek_config_load(loaded) == BabyWeekLoad::Loaded);
  assert(loaded.has_profile && loaded.clock_confirmed && loaded.profile.estimated_due_date.day == 20);
  const auto first = disk.at("cfg_a");
  config.language = UiLanguage::English;
  assert(babyweek_config_save(config) == ESP_OK);
  assert(disk.at("cfg_a") == first && disk.size() == 2);
  assert(babyweek_config_load(loaded) == BabyWeekLoad::Loaded && loaded.language == UiLanguage::English);

  // A torn latest slot recovers the previous committed generation, read-only.
  disk["cfg_b"].resize(9);
  const auto before = disk;
  assert(babyweek_config_load(loaded) == BabyWeekLoad::Recovered);
  assert(loaded.language == UiLanguage::ChineseSimplified && disk == before);
  assert(babyweek_config_save(config) == ESP_OK);

  // Every byte corruption in a single record fails validation (schema is protected).
  const auto valid = babyweek_config_encode(config, 7);
  for (size_t i = 0; i < valid.size(); ++i) {
    auto bad = valid; bad[i] ^= 0x40;
    uint32_t generation = 0;
    assert(babyweek_config_decode(bad, loaded, generation) != BabyWeekDecode::Valid);
  }
  auto future = valid; future[4] = 2;
  store("cfg_b", future);
  auto preserved = disk;
  assert(babyweek_config_load(loaded) == BabyWeekLoad::Unsupported);
  assert(babyweek_config_save(config) != ESP_OK && disk == preserved);

  disk["cfg_b"].resize(64);
  preserved = disk;
  assert(babyweek_config_load(loaded) == BabyWeekLoad::Unsupported);
  assert(babyweek_config_save(config) != ESP_OK && disk == preserved);

  // Failed writes/commits and readback mismatch must never report success.
  reset(); assert(babyweek_config_save(sample()) == ESP_OK);
  preserved = disk;
  write_fail = true;
  assert(babyweek_config_save(config) != ESP_OK && disk == preserved);
  write_fail = false; commit_fail = true;
  assert(babyweek_config_save(config) != ESP_OK && disk == preserved);
  commit_fail = false; truncate_commit = true;
  assert(babyweek_config_save(config) != ESP_OK && disk.at("cfg_a") == first);
  assert(babyweek_config_load(loaded) == BabyWeekLoad::Recovered);
  truncate_commit = false; read_fail = true;
  assert(babyweek_config_load(loaded) == BabyWeekLoad::IoError);
  assert(babyweek_config_save(config) != ESP_OK);
  read_fail = false;

  // No automatic reset for a newer format or exhausted generation counter.
  reset(); store("cfg_a", babyweek_config_encode(config, UINT32_MAX));
  preserved = disk;
  assert(babyweek_config_save(config) != ESP_OK && disk == preserved);
  reset(); disk["cfg_a"] = {1, 2}; exists = true;
  assert(babyweek_config_load(loaded) == BabyWeekLoad::Corrupt);
  // Explicit setup may replace a corrupt record; ordinary loading never does.
  assert(babyweek_config_save(config) == ESP_OK);
  assert(babyweek_config_load(loaded) == BabyWeekLoad::Loaded);
  config.profile.estimated_due_date.day = 32;
  assert(babyweek_config_save(config) == ESP_ERR_INVALID_ARG);
  return 0;
}
