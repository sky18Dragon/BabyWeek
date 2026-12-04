#include "babyweek_config.h"

#include "nvs.h"

namespace {
constexpr const char *kKeys[] = {"cfg_a", "cfg_b"};
struct Slot {
  BabyWeekConfig config{};
  uint32_t generation = 0;
  BabyWeekLoad state = BabyWeekLoad::Missing;
};
Slot read_slot(nvs_handle_t handle, const char *key) {
  Slot slot;
  BabyWeekRecord bytes{};
  size_t size = bytes.size();
  const esp_err_t err = nvs_get_blob(handle, key, bytes.data(), &size);
  if (err == ESP_ERR_NVS_NOT_FOUND) return slot;
  if (err == ESP_ERR_NVS_INVALID_LENGTH) {
    // A larger record may belong to newer firmware: never overwrite it.
    slot.state = BabyWeekLoad::Unsupported;
    return slot;
  }
  if (err == ESP_OK && size != bytes.size()) {
    slot.state = BabyWeekLoad::Corrupt;
    return slot;
  }
  if (err != ESP_OK) { slot.state = BabyWeekLoad::IoError; return slot; }
  const auto decoded = babyweek_config_decode(bytes, slot.config, slot.generation);
  slot.state = decoded == BabyWeekDecode::Valid ? BabyWeekLoad::Loaded :
               decoded == BabyWeekDecode::Unsupported ? BabyWeekLoad::Unsupported :
                                                        BabyWeekLoad::Corrupt;
  return slot;
}
BabyWeekLoad select(const Slot (&slots)[2], int &selected) {
  selected = -1;
  for (const auto &s : slots) {
    if (s.state == BabyWeekLoad::Unsupported) return BabyWeekLoad::Unsupported;
    if (s.state == BabyWeekLoad::IoError) return BabyWeekLoad::IoError;
  }
  for (int i = 0; i < 2; ++i)
    if (slots[i].state == BabyWeekLoad::Loaded &&
        (selected < 0 || slots[i].generation > slots[selected].generation)) selected = i;
  if (selected >= 0)
    return slots[1 - selected].state == BabyWeekLoad::Corrupt ? BabyWeekLoad::Recovered
                                                            : BabyWeekLoad::Loaded;
  return slots[0].state == BabyWeekLoad::Missing && slots[1].state == BabyWeekLoad::Missing
             ? BabyWeekLoad::Missing : BabyWeekLoad::Corrupt;
}
} // namespace

BabyWeekLoad babyweek_config_load(BabyWeekConfig &config) {
  config = {};
  nvs_handle_t handle = 0;
  const esp_err_t err = nvs_open("babyweek", NVS_READONLY, &handle);
  if (err == ESP_ERR_NVS_NOT_FOUND) return BabyWeekLoad::Missing;
  if (err != ESP_OK) return BabyWeekLoad::IoError;
  const Slot slots[] = {read_slot(handle, kKeys[0]), read_slot(handle, kKeys[1])};
  nvs_close(handle);
  int selected;
  const auto result = select(slots, selected);
  if (selected >= 0) config = slots[selected].config;
  return result;
}

esp_err_t babyweek_config_save(const BabyWeekConfig &config) {
  if (!babyweek_config_valid(config)) return ESP_ERR_INVALID_ARG;
  nvs_handle_t handle = 0;
  esp_err_t err = nvs_open("babyweek", NVS_READWRITE, &handle);
  if (err != ESP_OK) return err;
  const Slot slots[] = {read_slot(handle, kKeys[0]), read_slot(handle, kKeys[1])};
  int selected;
  const auto state = select(slots, selected);
  if (state == BabyWeekLoad::Unsupported || state == BabyWeekLoad::IoError ||
      (selected >= 0 && slots[selected].generation == UINT32_MAX)) {
    nvs_close(handle);
    return ESP_ERR_INVALID_STATE;
  }
  const uint32_t generation = selected < 0 ? 1 : slots[selected].generation + 1;
  const int destination = selected < 0 ? 0 : 1 - selected;
  const BabyWeekRecord bytes = babyweek_config_encode(config, generation);
  // ESP-IDF 5.4.1 nvs.h: a successful set is not a committed save. The other
  // slot remains intact until commit and a close/reopen readback both succeed.
  err = nvs_set_blob(handle, kKeys[destination], bytes.data(), bytes.size());
  if (err == ESP_OK) err = nvs_commit(handle);
  nvs_close(handle);
  if (err != ESP_OK) return err;
  err = nvs_open("babyweek", NVS_READONLY, &handle);
  if (err != ESP_OK) return err;
  BabyWeekRecord check{};
  size_t size = check.size();
  err = nvs_get_blob(handle, kKeys[destination], check.data(), &size);
  nvs_close(handle);
  return err != ESP_OK ? err : size == bytes.size() && check == bytes ? ESP_OK : ESP_FAIL;
}
