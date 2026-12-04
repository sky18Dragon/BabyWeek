#include "babyweek_config.h"

namespace {
uint32_t get32(const BabyWeekRecord &r, size_t at) {
  return uint32_t(r[at]) | uint32_t(r[at + 1]) << 8 |
         uint32_t(r[at + 2]) << 16 | uint32_t(r[at + 3]) << 24;
}
void put32(BabyWeekRecord &r, size_t at, uint32_t value) {
  for (size_t i = 0; i < 4; ++i) r[at + i] = uint8_t(value >> (8 * i));
}
uint32_t checksum(const BabyWeekRecord &r) {
  uint32_t hash = 2166136261U;
  for (size_t i = 0; i < 28; ++i) { hash ^= r[i]; hash *= 16777619U; }
  return hash;
}
void put_date(BabyWeekRecord &r, size_t at, const PregnancyDate &d) {
  r[at] = uint8_t(d.year); r[at + 1] = uint8_t(d.year >> 8);
  r[at + 2] = d.month; r[at + 3] = d.day;
}
PregnancyDate get_date(const BabyWeekRecord &r, size_t at) {
  return {uint16_t(r[at] | uint16_t(r[at + 1]) << 8), r[at + 2], r[at + 3]};
}
} // namespace

bool babyweek_config_valid(const BabyWeekConfig &c) {
  return (c.language == UiLanguage::English || c.language == UiLanguage::ChineseSimplified) &&
         (!c.has_profile || (c.clock_confirmed && pregnancy_profile_valid(c.profile)));
}
BabyWeekRecord babyweek_config_encode(const BabyWeekConfig &c, uint32_t generation) {
  BabyWeekRecord r{};
  put32(r, 0, 0x314b5742U); // BWK1, canonical little-endian format
  r[4] = 1; r[5] = (c.has_profile ? 1 : 0) | (c.clock_confirmed ? 2 : 0);
  r[6] = static_cast<uint8_t>(c.language);
  put32(r, 8, generation);
  if (c.has_profile) {
    put_date(r, 12, c.profile.last_menstrual_period);
    put_date(r, 16, c.profile.estimated_due_date);
    r[20] = c.profile.use_due_date_as_primary ? 1 : 0;
  }
  put32(r, 28, checksum(r));
  return r;
}
BabyWeekDecode babyweek_config_decode(const BabyWeekRecord &r,
                                      BabyWeekConfig &c, uint32_t &generation) {
  if (get32(r, 0) != 0x314b5742U) return BabyWeekDecode::Corrupt;
  if (r[4] != 1) return BabyWeekDecode::Unsupported;
  if (get32(r, 28) != checksum(r) || (r[5] & ~3U) || r[7] || r[20] > 1)
    return BabyWeekDecode::Corrupt;
  for (size_t i = 21; i < 28; ++i) if (r[i]) return BabyWeekDecode::Corrupt;
  BabyWeekConfig candidate{};
  candidate.has_profile = (r[5] & 1) != 0;
  candidate.clock_confirmed = (r[5] & 2) != 0;
  candidate.language = static_cast<UiLanguage>(r[6]);
  if (candidate.has_profile) {
    candidate.profile.last_menstrual_period = get_date(r, 12);
    candidate.profile.estimated_due_date = get_date(r, 16);
    candidate.profile.use_due_date_as_primary = r[20] != 0;
  }
  if (!babyweek_config_valid(candidate) || get32(r, 8) == 0)
    return BabyWeekDecode::Corrupt;
  c = candidate;
  generation = get32(r, 8);
  return BabyWeekDecode::Valid;
}
