// Host-side UI preview renderer.
//
// Compiles the real page renderers and hit-test functions (no hardware, no
// ESP-IDF) and, for every page x orientation x language, writes:
//   <name>.mono   logical-size bytes, 0 = black, 255 = white, after the same
//                 gray->1-bit threshold the firmware applies before sending
//                 to the SSD1677 (gray level 0/1 -> black, 2/3 -> white)
//   <name>.meta   size, count of pre-threshold gray pixels, action names, and
//                 the hit rectangles recovered from <page>_action_at()
// tools/ui_preview/render_png.py turns these into PNGs.
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <functional>
#include <set>
#include <string>
#include <vector>

#include "canvas.h"
#include "pregnancy_pages.h"
#include "press_feedback.h"
#include "prototype_ui.h"
#include "status_glyphs.h"
#include "text_layout.h"
#include "ui_language.h"

namespace {

struct Case {
  std::string id;
  std::function<void(Canvas &)> render;
  // Returns an index into `names`, or -1 when the point hits nothing.
  std::function<int(int, int, int, int)> hit;
  std::vector<std::string> names;
};

std::vector<Case> g_cases;

// ---- sample data -----------------------------------------------------------

PregnancyProgress sample_progress() {
  PregnancyProgress progress = {};
  pregnancy_progress_calculate({2026U, 10U, 10U}, PregnancyDate{2027U, 2U, 20U},
                               progress);
  return progress;
}

// ---- case registration -----------------------------------------------------

#define NAMES(...) std::vector<std::string>{__VA_ARGS__}

void add(const std::string &id, std::function<void(Canvas &)> render,
         std::function<int(int, int, int, int)> hit,
         std::vector<std::string> names) {
  g_cases.push_back({id, std::move(render), std::move(hit), std::move(names)});
}

void draw_standin_battery(Canvas &c) {
  int x = 0, y = 0;
  pregnancy_page_status_battery_origin(c.height() > c.width(), x, y);
  c.draw_rect(x, y, 44, 22, GrayLevel::Black);
  c.draw_rect(x + 1, y + 1, 42, 20, GrayLevel::Black);
  c.fill_rect(x + 44, y + 7, 4, 8, GrayLevel::Black);
  c.fill_rect(x + 4, y + 4, 36 * 70 / 100, 14, GrayLevel::Black);   // sample: 70 % full
}

void register_pregnancy() {
  static const std::vector<std::string> names = {
      "None", "Digit0", "Digit1", "Digit2", "Digit3", "Digit4", "Digit5",
      "Digit6", "Digit7", "Digit8", "Digit9", "Delete", "Continue", "Back",
      "SelectDueDate", "SelectLmp", "ShowOverview", "ShowBaby",
      "ShowMom", "OpenSettings", "Field0", "Field1", "Field2", "Field3", "Field4", "EditClock", "EditProfile", "ToggleLanguage", "RefreshDisplay", "SaveProfile", "RetryLoad", "ResetConfig", "OpenWifi", "ProvisionWifi", "SyncNow", "ForgetWifi", "ConfirmForget"};
  auto hit = [](PregnancyPage page, bool cancel) {
    return [page, cancel](int w, int h, int x, int y) {
      const int a = static_cast<int>(pregnancy_page_action_at(page, cancel, w, h, x, y));
      return a == 0 ? -1 : a;
    };
  };
  for (int status = 0; status <= int(SyncStatus::StartError); ++status) {
    const auto page = status == int(SyncStatus::Portal) ? PregnancyPage::WifiPortal : PregnancyPage::Wifi;
    add("pregnancy_wifi_" + std::to_string(status), [page, status](Canvas &c) {
      TimeSyncView view{static_cast<SyncStatus>(status), "BABYWEEK-ABCD", "ZX78ABCDE234",
                        1796304000, 480};
      pregnancy_page_render_wifi(c, page, page == PregnancyPage::WifiPortal ?
                                 PregnancyAction::Back : PregnancyAction::ProvisionWifi, view);
    }, hit(page, true), names);
  }
  add("pregnancy_wifi_forget", [](Canvas &c) {
    pregnancy_page_render_wifi(c, PregnancyPage::ForgetWifi, PregnancyAction::Back, {});
  }, hit(PregnancyPage::ForgetWifi, true), names);
  add("pregnancy_settings", [](Canvas &c) {
    pregnancy_page_render_settings(c, PregnancyAction::EditClock, false);
  }, hit(PregnancyPage::Settings, true), names);
  add("pregnancy_settings_error", [](Canvas &c) {
    pregnancy_page_render_settings(c, PregnancyAction::ToggleLanguage, true);
  }, hit(PregnancyPage::Settings, true), names);
  add("pregnancy_confirm", [](Canvas &c) {
    PregnancyProfile p{}; pregnancy_profile_from_due_date({2027, 2, 20}, p);
    pregnancy_page_render_confirmation(c, p, PregnancyAction::SaveProfile, false);
  }, hit(PregnancyPage::ConfirmProfile, true), names);
  add("pregnancy_storage_error", [](Canvas &c) {
    pregnancy_page_render_storage_error(c, true, PregnancyAction::RetryLoad);
  }, hit(PregnancyPage::StorageError, true), names);
  add("pregnancy_clock_setup",
      [](Canvas &c) {
        DigitFields fields(DigitFieldKind::DateTime);
        fields.set_digits("202610101530");
        fields.select_field(3U); // editing the hour
        pregnancy_page_render_clock_setup(c, fields, false, true);
      },
      hit(PregnancyPage::ClockSetup, true), names);
  add("pregnancy_source_setup",
      [](Canvas &c) { pregnancy_page_render_source_setup(c, true); },
      hit(PregnancyPage::SourceSetup, true), names);
  add("pregnancy_date_setup",
      [](Canvas &c) {
        DigitFields fields(DigitFieldKind::Date);
        fields.set_digits("20270220");
        pregnancy_page_render_profile_date_setup(c, fields, false, true);
      },
      hit(PregnancyPage::DateSetup, true), names);
  for (int i = 0; i < 7; ++i) {
    const auto focus = i < 5 ? static_cast<PregnancyAction>(int(PregnancyAction::Field0) + i) :
                       i == 5 ? PregnancyAction::Continue : PregnancyAction::Back;
    add("pregnancy_clock_focus_" + std::to_string(i), [focus](Canvas &c) {
      DigitFields fields(DigitFieldKind::DateTime); fields.set_digits("202612041230");
      if (focus >= PregnancyAction::Field0 && focus <= PregnancyAction::Field4)
        fields.select_field(int(focus) - int(PregnancyAction::Field0));
      pregnancy_page_render_clock_setup(c, fields, false, true, focus);
    }, hit(PregnancyPage::ClockSetup, true), names);
  }
  add("pregnancy_clock_save_error", [](Canvas &c) {
    DigitFields fields(DigitFieldKind::DateTime); fields.set_digits("202612041230");
    pregnancy_page_render_clock_setup(c, fields, false, false, PregnancyAction::Continue, true);
  }, hit(PregnancyPage::ClockSetup, false), names);
  add("pregnancy_source_lmp", [](Canvas &c) {
    pregnancy_page_render_source_setup(c, true, PregnancyAction::SelectLmp);
  }, hit(PregnancyPage::SourceSetup, true), names);
  add("pregnancy_confirm_error", [](Canvas &c) {
    PregnancyProfile p{}; pregnancy_profile_from_due_date({2027, 2, 20}, p);
    pregnancy_page_render_confirmation(c, p, PregnancyAction::Back, true);
  }, hit(PregnancyPage::ConfirmProfile, true), names);
  add("pregnancy_storage_retry_only", [](Canvas &c) {
    pregnancy_page_render_storage_error(c, false, PregnancyAction::RetryLoad);
  }, hit(PregnancyPage::StorageError, false), names);
  add("pregnancy_dashboard",
      [](Canvas &c) { pregnancy_page_render_dashboard(c, {2027U, 2U, 20U}, sample_progress()); },
      hit(PregnancyPage::Dashboard, false), names);
  // Status row. The real indicator needs the battery driver, so a stand-in with the same footprint
  // (44x22 battery with nub, no label) is drawn at the origin the page reports.
  add("pregnancy_dashboard_status",
      [](Canvas &c) {
        pregnancy_page_render_dashboard(c, {2027U, 2U, 20U}, sample_progress());
        draw_standin_battery(c);
      },
      hit(PregnancyPage::Dashboard, false), names);
  add("pregnancy_dashboard_sleep",
      [](Canvas &c) {
        pregnancy_page_render_dashboard(c, {2027U, 2U, 20U}, sample_progress());
        draw_standin_battery(c);
        pregnancy_page_render_sleep_moon(c);
      },
      hit(PregnancyPage::Dashboard, false), names);
  // Caption sentences: first and last stage, and the longest object names (English two-liners).
  for (int w : {7, 28, 33, 39}) {
    add("pregnancy_caption_w" + std::to_string(w),
        [w](Canvas &c) {
          PregnancyProgress p = sample_progress();
          p.weeks = static_cast<uint8_t>(w);
          pregnancy_page_render_dashboard(c, {2027U, 2U, 20U}, p);
          draw_standin_battery(c);
        },
        hit(PregnancyPage::Dashboard, false), names);
  }
  add("pregnancy_baby",
      [](Canvas &c) {
        const PregnancyProgress p = sample_progress();
        pregnancy_page_render_detail(c, PregnancyPage::Baby, p, pregnancy_content_for_week(p.weeks));
      },
      hit(PregnancyPage::Baby, false), names);
  add("pregnancy_mom",
      [](Canvas &c) {
        const PregnancyProgress p = sample_progress();
        pregnancy_page_render_detail(c, PregnancyPage::Mom, p, pregnancy_content_for_week(p.weeks));
      },
      hit(PregnancyPage::Mom, false), names);
  // Font/line-break changes must fit every shipped week's reading copy, not
  // just the week-21 fixture above.
  for (int week = 1; week <= 40; ++week) {
    if (week == sample_progress().weeks) continue;
    for (PregnancyPage page : {PregnancyPage::Baby, PregnancyPage::Mom}) {
      const std::string id = page == PregnancyPage::Baby ? "pregnancy_baby_w"
                                                        : "pregnancy_mom_w";
      add(id + std::to_string(week),
          [week, page](Canvas &c) {
            const PregnancyDate due = {2027U, 2U, 20U};
            int32_t due_index = 0;
            pregnancy_date_to_day_index(due, due_index);
            PregnancyDate today;
            pregnancy_date_from_day_index(due_index - kPregnancyNominalDays +
                                              week * 7, today);
            PregnancyProgress progress;
            pregnancy_progress_calculate(today, due, progress);
            pregnancy_page_render_detail(c, page, progress,
                                        pregnancy_content_for_week(week));
          }, hit(page, false), names);
    }
  }
}

// ---- text lint hook --------------------------------------------------------

struct TextItem { int x, y, width, size; std::string text; };
std::vector<TextItem> g_texts;

std::set<std::string> g_missing;
void observe_missing(const char *english) {
  // Generated network identifiers, UTC offsets and the mock one-time password.
  const std::string value(english);
  if (value == "BABYWEEK-ABCD" || value == "ZX78ABCDE234" || value.find("00:01   UTC") == 0) return;
  // Already-Chinese text that only embeds an identifier (a dataset id such as "00b454dc") is data, not a gap.
  for (const char *c = english; *c != '\0'; ++c)
    if (static_cast<unsigned char>(*c) >= 0xE3) return;
  for (const char *c = english; *c != '\0'; ++c)
    if ((*c >= 'A' && *c <= 'Z') || (*c >= 'a' && *c <= 'z')) { g_missing.insert(english); return; }
}

std::vector<std::string> g_truncated;
void observe_truncation(const char *text) { g_truncated.push_back(text); }

void observe_text(int x, int y, int width, int size, const char *text) {
  g_texts.push_back({x, y, width, size, text});
}

// ---- output ----------------------------------------------------------------

struct Rect { int id, x0, y0, x1, y1; };

std::vector<Rect> hit_rects(const std::vector<int> &map, int w, int h) {
  std::vector<Rect> rects;
  std::vector<uint8_t> seen(map.size(), 0U);
  std::vector<int> stack;
  for (int start = 0; start < w * h; ++start) {
    if (map[start] < 0 || seen[start]) continue;
    Rect r = {map[start], w, h, 0, 0};
    stack.assign(1, start);
    seen[start] = 1U;
    while (!stack.empty()) {
      const int p = stack.back();
      stack.pop_back();
      const int x = p % w, y = p / w;
      if (x < r.x0) r.x0 = x;
      if (y < r.y0) r.y0 = y;
      if (x > r.x1) r.x1 = x;
      if (y > r.y1) r.y1 = y;
      const int nx[4] = {x - 1, x + 1, x, x};
      const int ny[4] = {y, y, y - 1, y + 1};
      for (int i = 0; i < 4; ++i) {
        if (nx[i] < 0 || ny[i] < 0 || nx[i] >= w || ny[i] >= h) continue;
        const int q = ny[i] * w + nx[i];
        if (!seen[q] && map[q] == r.id) { seen[q] = 1U; stack.push_back(q); }
      }
    }
    rects.push_back(r);
  }
  return rects;
}

void emit(const Case &c, Canvas &canvas, const char *orientation,
          const char *language, const std::string &dir) {
  const int w = canvas.width(), h = canvas.height();
  const std::string base = dir + "/" + c.id + "_" + orientation + "_" + language;

  // Pre-threshold statistics: gray pixels never survive on the real panel.
  size_t dark = 0U, light = 0U;
  std::vector<uint8_t> mono(static_cast<size_t>(w) * h);
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      const GrayLevel g = canvas.pixel_at(x, y);
      if (g == GrayLevel::DarkGray) ++dark;
      if (g == GrayLevel::LightGray) ++light;
      mono[static_cast<size_t>(y) * w + x] = static_cast<uint8_t>(g) >= 2U ? 255U : 0U;
    }
  if (FILE *f = std::fopen((base + ".mono").c_str(), "wb")) {
    std::fwrite(mono.data(), 1U, mono.size(), f);
    std::fclose(f);
  }

  std::vector<int> map(static_cast<size_t>(w) * h, -1);
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      const int id = c.hit(w, h, x, y);
      map[static_cast<size_t>(y) * w + x] =
          (id >= 0 && id < static_cast<int>(c.names.size())) ? id : (id >= 0 ? 999 : -1);
    }
  const std::vector<Rect> rects = hit_rects(map, w, h);
  if (FILE *f = std::fopen((base + ".meta").c_str(), "w")) {
    std::fprintf(f, "size %d %d\ngray_dark %zu\ngray_light %zu\n", w, h, dark, light);
    for (const Rect &r : rects) {
      const char *name = r.id < static_cast<int>(c.names.size()) ? c.names[r.id].c_str() : "?";
      std::fprintf(f, "hit %s %d %d %d %d\n", name, r.x0, r.y0, r.x1 - r.x0 + 1,
                   r.y1 - r.y0 + 1);
    }
    for (const std::string &t : g_truncated)
      std::fprintf(f, "truncated %s\n", t.c_str());
    for (const TextItem &t : g_texts) {
      std::string flat = t.text;
      for (char &ch : flat) if (ch == '\n' || ch == '\r') ch = ' ';
      std::fprintf(f, "text %d %d %d %d %s\n", t.size, t.x, t.y, t.width, flat.c_str());
    }
    std::fclose(f);
  }

  // Every hit target drawn in its pressed state (what the tap feedback shows).
  // This mutates the canvas, so it must stay the last step.
  for (const Rect &r : rects)
    press_feedback::draw(canvas, {r.x0, r.y0, r.x1 - r.x0 + 1, r.y1 - r.y0 + 1});
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x)
      mono[static_cast<size_t>(y) * w + x] =
          static_cast<uint8_t>(canvas.pixel_at(x, y)) >= 2U ? 255U : 0U;
  if (FILE *f = std::fopen((base + ".pressed.raw").c_str(), "wb")) {
    std::fwrite(mono.data(), 1U, mono.size(), f);
    std::fclose(f);
  }
}

} // namespace

int main(int argc, char **argv) {
  const std::string dir = argc > 1 ? argv[1] : ".";
  const std::string filter = argc > 2 ? argv[2] : "";
  register_pregnancy();

  std::vector<uint8_t> pixels(800U * 480U / 4U);
  Canvas canvas(800U, 480U, pixels.data(), pixels.size());
  int count = 0;
  for (const Case &c : g_cases) {
    if (!filter.empty() && c.id.find(filter) == std::string::npos) continue;
    for (int lang = 0; lang < 2; ++lang) {
      ui_language_set(lang == 0 ? UiLanguage::English : UiLanguage::ChineseSimplified);
      for (int portrait = 0; portrait < 2; ++portrait) {
        canvas.set_rotation(portrait ? CanvasRotation::Deg90Clockwise : CanvasRotation::Deg0);
        g_texts.clear();
        g_truncated.clear();
        canvas_set_text_observer(observe_text);
        ui_set_truncation_observer(observe_truncation);
        ui_set_missing_translation_observer(lang == 1 ? observe_missing : nullptr);
        c.render(canvas);
        // UI_PREVIEW_SLEEP=1 shows every page as the sleep frame would: the status replaces the
        // header action button slot (battery at 70 %, not charging).
        if (const char *sleep_env = std::getenv("UI_PREVIEW_SLEEP"); sleep_env != nullptr && *sleep_env != '\0') {
          const prototype_ui::Rect slot = prototype_ui::header_action_rect(canvas.width(), canvas.height());
          sleep_status_draw(canvas, slot.x, slot.y, slot.width, slot.height, 70, false, GrayLevel::Black,
                            GrayLevel::White);
        }
        ui_set_missing_translation_observer(nullptr);
        canvas_set_text_observer(nullptr);
        ui_set_truncation_observer(nullptr);
        emit(c, canvas, portrait ? "portrait" : "landscape", lang == 0 ? "en" : "zh", dir);
        ++count;
      }
    }
  }
  if (FILE *f = std::fopen((dir + "/missing_translations.txt").c_str(), "w")) {
    for (const std::string &key : g_missing) std::fprintf(f, "%s\n", key.c_str());
    std::fclose(f);
  }
  std::printf("rendered %d previews into %s (%zu untranslated strings)\n", count,
              dir.c_str(), g_missing.size());
  return 0;
}
