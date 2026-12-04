#pragma once

#include <array>
#include <cstdint>
#include "esp_err.h"
#include "pregnancy_state.h"
#include "ui_language.h"

struct BabyWeekConfig {
  PregnancyProfile profile{};
  bool has_profile = false;
  bool clock_confirmed = false;
  UiLanguage language = UiLanguage::ChineseSimplified;
};

using BabyWeekRecord = std::array<uint8_t, 32>;
enum class BabyWeekDecode { Valid, Corrupt, Unsupported };
BabyWeekRecord babyweek_config_encode(const BabyWeekConfig &config, uint32_t generation);
BabyWeekDecode babyweek_config_decode(const BabyWeekRecord &record,
                                      BabyWeekConfig &config, uint32_t &generation);
bool babyweek_config_valid(const BabyWeekConfig &config);

enum class BabyWeekLoad { Missing, Loaded, Recovered, Corrupt, Unsupported, IoError };
// All calls are owned by the pregnancy task. No SD access or automatic erase.
BabyWeekLoad babyweek_config_load(BabyWeekConfig &config);
esp_err_t babyweek_config_save(const BabyWeekConfig &config);
