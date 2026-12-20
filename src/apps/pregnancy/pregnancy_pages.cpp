#include "pregnancy_pages.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstdio>
#include <cstring>

#include "battery_status_overlay.h"
#include "canvas.h"
#include "digit_fields.h"
#include "font.h"
#include "pixel_asset.h"
#include "pregnancy_plate_assets.h"
#include "prototype_ui.h"
#include "status_glyphs.h"
#include "text_layout.h"
#include "ui_language.h"
#include "ui_tokens.h"

namespace {

constexpr int kScreenWidth = 800;
constexpr int kScreenHeight = 480;

using prototype_ui::Rect;

// One PageLayout per orientation is the single source of geometry for the
// pregnancy pages: renderers draw these rectangles and pregnancy_page_targets()
// (and so pregnancy_page_action_at()) hit-tests the very same ones.
// 每个方向只有一份布局：页面绘制与点击命中都使用这里的同一组矩形。
struct PageLayout {
  Rect keys[12];      // 1-9, DEL, 0, NEXT
  Rect back;          // CANCEL on the setup pages
  Rect home;          // HOME on the Baby/Mom pages
  Rect due_source;    // source setup: estimated due date
  Rect lmp_source;    // source setup: last menstrual period
  Rect tabs[3];       // Baby/Mom pages: overview, baby, mom
  Rect menu;          // dashboard menu icon (56 px hit area)
  Rect hero;          // dashboard engraving -> Baby page
  Rect numeral;       // dashboard week number block -> Mom page
  Rect input;         // setup pages: box holding the digit fields
  uint8_t input_size; // text size of the digit fields
  int caption_y;      // dashboard caption row (Chinese one-liner; English too in portrait)
  int caption_y_en;   // landscape English two-line caption: lifted so its descenders stay 24 px above the bottom edge
  Rect grid;          // dashboard 8 x 5 week grid (display only)
  int grid_cell;      // grid cell size
  int grid_pitch;     // grid cell spacing
  int block_cx;       // dashboard 孕周 block (numeral + label): centre line x, both lines centred on it
  int block_top;      // ... top of the digits; the label follows kWeeksGap below
  int status_x;       // dashboard status row (battery, moon): left edge, hugging the top-left corner
  int status_y;       // ... top of the 22 px battery
};

constexpr PageLayout kLandscape = {
    {{500, 70, 84, 66},  {594, 70, 84, 66},  {688, 70, 84, 66},
     {500, 146, 84, 66}, {594, 146, 84, 66}, {688, 146, 84, 66},
     {500, 222, 84, 66}, {594, 222, 84, 66}, {688, 222, 84, 66},
     {500, 298, 84, 66}, {594, 298, 84, 66}, {688, 298, 84, 66}},
    {30, 390, 180, ui_tokens::kButtonHeight},
    {656, 20, 120, ui_tokens::kMinimumTouchHeight},
    {54, 150, 320, 170},
    {426, 150, 320, 170},
    {{24, 408, 128, ui_tokens::kMinimumTouchHeight},
     {152, 408, 128, ui_tokens::kMinimumTouchHeight},
     {280, 408, 128, ui_tokens::kMinimumTouchHeight}},
    {720, 24, ui_tokens::kButtonHeight, ui_tokens::kButtonHeight},
    {410, 80, 340, 340},
    {74, 84, 200, 132},
    {30, 118, 430, 86},
    28,
    430,
    417,
    {48, 252, 252, 156},
    28,
    32,
    174,
    92,
    12,
    12,
};

constexpr PageLayout kPortrait = {
    {{24, 278, 132, 72}, {174, 278, 132, 72}, {324, 278, 132, 72},
     {24, 366, 132, 72}, {174, 366, 132, 72}, {324, 366, 132, 72},
     {24, 454, 132, 72}, {174, 454, 132, 72}, {324, 454, 132, 72},
     {24, 542, 132, 72}, {174, 542, 132, 72}, {324, 542, 132, 72}},
    {24, 678, 432, ui_tokens::kButtonHeight},
    {336, 20, 120, ui_tokens::kMinimumTouchHeight},
    {24, 150, 432, 190},
    {24, 370, 432, 190},
    {{24, 728, 144, ui_tokens::kMinimumTouchHeight},
     {168, 728, 144, ui_tokens::kMinimumTouchHeight},
     {312, 728, 144, ui_tokens::kMinimumTouchHeight}},
    {400, 24, ui_tokens::kButtonHeight, ui_tokens::kButtonHeight},
    {70, 130, 340, 340},
    {268, 637, 180, 132},
    {24, 102, 432, 76},
    21,
    488,
    488,
    {24, 630, 236, 146},
    26,
    30,
    358,
    645,
    12,
    12,
};

const PageLayout &layout_for(bool portrait) {
  return portrait ? kPortrait : kLandscape;
}

constexpr PregnancyAction kKeyActions[] = {
    PregnancyAction::Digit1, PregnancyAction::Digit2, PregnancyAction::Digit3,
    PregnancyAction::Digit4, PregnancyAction::Digit5, PregnancyAction::Digit6,
    PregnancyAction::Digit7, PregnancyAction::Digit8, PregnancyAction::Digit9,
    PregnancyAction::Delete, PregnancyAction::Digit0, PregnancyAction::Continue,
};

constexpr const char *kKeyLabels[] = {
    "1", "2", "3", "4", "5", "6", "7", "8", "9", "DEL", "0", "NEXT",
};
bool portrait_layout(const Canvas &canvas) {
  return canvas.height() > canvas.width();
}

// The week page is one plate of an engraved week-by-week sheet: a big condensed
// numeral with WEEKS under it, the stipple engraving, a letter-spaced caption.
// 孕周首页：与参考图的单张图版一致——大号数字、WEEKS、点刻插画、字距拉开的英文名。
constexpr int kCaptionTracking = 1;     // Chinese caption sentence letter spacing
constexpr int kCaptionLineGap = 4;
constexpr int kWeeksTracking = 3;
constexpr int kChineseTracking = 10;    // Chinese captions and the week label need more air
constexpr int kWeeksGap = 12;           // numeral bottom to WEEKS top

// Letter-spaced text. Walks UTF-8 so Chinese captions are spaced per character.
size_t utf8_length(unsigned char lead) {
  return lead < 0x80U ? 1U : (lead < 0xE0U ? 2U : (lead < 0xF0U ? 3U : 4U));
}

int tracked_text_width(const char *text, uint8_t pixel_size, int tracking,
                       FontWeight weight) {
  int width = 0;
  char one[5] = {};
  for (const char *c = text; *c != '\0';) {
    const size_t length = utf8_length(static_cast<unsigned char>(*c));
    std::memcpy(one, c, length);
    one[length] = '\0';
    width += font_text_width_pixels(one, pixel_size, weight) + tracking;
    c += length;
  }
  return width > 0 ? width - tracking : 0;
}

void draw_tracked_text(Canvas &canvas, int x, int y, const char *text,
                       uint8_t pixel_size, int tracking, FontWeight weight) {
  char one[5] = {};
  for (const char *c = text; *c != '\0';) {
    const size_t length = utf8_length(static_cast<unsigned char>(*c));
    std::memcpy(one, c, length);
    one[length] = '\0';
    canvas.draw_text_pixels(x, y, one, pixel_size, GrayLevel::Black, weight);
    x += font_text_width_pixels(one, pixel_size, weight) + tracking;
    c += length;
  }
}

void draw_plate_numeral(Canvas &canvas, int x, int y, const PlateNumeral &font,
                        const char *digits) {
  for (const char *c = digits; *c >= '0' && *c <= '9'; ++c) {
    const int index = *c - '0';
    pixel_asset_draw(canvas, x, y, font.digit[index], 1, GrayLevel::Black);
    x += font.advance[index];
  }
}

int plate_numeral_width(const PlateNumeral &font, const char *digits) {
  int width = 0, gap = 0;
  for (const char *c = digits; *c >= '0' && *c <= '9'; ++c) {
    const int index = *c - '0';
    width += font.advance[index];
    gap = font.advance[index] - static_cast<int>(font.digit[index].width);
  }
  return width - gap;
}

// 8 x 5 week grid, one cell per week. Solid = a finished week, ring with a dot =
// the week in progress, outline = still to come. Display only.
void draw_week_grid(Canvas &canvas, const PageLayout &layout, int finished_weeks) {
  for (int week = 1; week <= 40; ++week) {
    const int column = (week - 1) % 8, row = (week - 1) / 8;
    const Rect cell = {layout.grid.x + column * layout.grid_pitch,
                       layout.grid.y + row * layout.grid_pitch, layout.grid_cell,
                       layout.grid_cell};
    if (week <= finished_weeks) {
      canvas.fill_rect(cell.x, cell.y, cell.width, cell.height, GrayLevel::Black);
    } else if (week == finished_weeks + 1) {
      prototype_ui::draw_frame(canvas, cell, ui_tokens::kEmphasisStroke);
      const int inset = layout.grid_cell / 3;
      canvas.fill_rect(cell.x + inset, cell.y + inset, cell.width - 2 * inset,
                       cell.height - 2 * inset, GrayLevel::Black);
    } else {
      prototype_ui::draw_frame(canvas, cell, ui_tokens::kBorderStroke);
    }
  }
}

// Caption under the picture: a warm sentence that changes every 8 weeks (weeks 1-8, 9-16, ...).
// 图案下方的暖心一句，每 8 周换一句（1–8、9–16 …）。
constexpr const char *kCaptionTailZh[5] = {"悄悄安了家", "每天都在长大", "正熟悉你的声音",
                                            "向你轻轻问好", "等着和你见面"};
constexpr const char *kCaptionTailEn[5] = {"settling in", "growing every day",
                                            "learning your voice", "saying hello",
                                            "waiting to meet you"};

int caption_stage(uint8_t week) {
  return std::min(4, (std::max<int>(week, 1) - 1) / 8);
}

// Draws one centred line.
void draw_centered_line(Canvas &canvas, int cx, int y, const char *text, uint8_t px, int tracking) {
  const int width = tracked_text_width(text, px, tracking, FontWeight::Medium);
  draw_tracked_text(canvas, cx - width / 2, y, text, px, tracking, FontWeight::Medium);
}


// Quiet menu: three strokes, no frame. The hit rectangle is the 56 px square.
void draw_menu_icon(Canvas &canvas, const Rect &rect) {
  for (int line = 0; line < 3; ++line)
    canvas.fill_rect(rect.x + 16, rect.y + 16 + line * 10, 24, 2,
                     GrayLevel::Black);
}

void render_keypad(Canvas &canvas, bool portrait, PregnancyAction focus) {
  for (size_t index = 0U; index < 12U; ++index) {
    const bool primary = index == 11U && (focus == PregnancyAction::None || focus == PregnancyAction::Continue);
    const int scale = index == 9U || index == 11U ? 2 : 4;
    prototype_ui::draw_button(canvas, layout_for(portrait).keys[index],
                kKeyLabels[index], primary, scale);
  }
}

void render_setup(Canvas &canvas, const char *title, const char *caption,
                  const DigitFields &fields, bool input_error, bool can_cancel,
                  PregnancyAction focus = PregnancyAction::None, bool save_error = false) {
  canvas.clear(GrayLevel::White);
  const bool portrait = portrait_layout(canvas);
  const bool field_selected = focus == PregnancyAction::None ||
      (focus >= PregnancyAction::Field0 && focus <= PregnancyAction::Field4);
  const char *footnote = fields.kind() == DigitFieldKind::DateTime ? "DOUBLE TOP: WI-FI SETUP" : "SAVED ONLY ON THIS DEVICE";
  const char *hint = save_error ? "SAVE FAILED - TRY AGAIN" :
      input_error ? "CHECK THE DATE AND TRY AGAIN" : "SIDE: CHANGE   TOP: NEXT";
  if (portrait) {
    canvas.draw_text(24, 24, title, 4, GrayLevel::Black);
    canvas.draw_text_pixels(ui_tokens::kContentMargin, 66, caption,
                            ui_tokens::reading_size(), GrayLevel::Black);
    prototype_ui::draw_frame(canvas, kPortrait.input, ui_tokens::kBorderStroke);
    digit_fields_draw(canvas, kPortrait.input, fields, kPortrait.input_size, field_selected);
    canvas.draw_text(24, 204,
                     hint,
                     2, GrayLevel::Black);
    canvas.draw_text_pixels(ui_tokens::kContentMargin, 242, footnote,
                            ui_tokens::reading_size(), GrayLevel::Black);
    if (can_cancel)
      prototype_ui::draw_button(canvas, kPortrait.back, "CANCEL", focus == PregnancyAction::Back, 3);
    render_keypad(canvas, true, focus);
    return;
  }
  canvas.draw_text(30, 28, title, 4, GrayLevel::Black);
  canvas.draw_text(30, 72, caption, 2, GrayLevel::Black);

  prototype_ui::draw_frame(canvas, kLandscape.input, ui_tokens::kBorderStroke);
  digit_fields_draw(canvas, kLandscape.input, fields, kLandscape.input_size, field_selected);

  canvas.draw_text(30, 235,
                   hint,
                   2, GrayLevel::Black);
  canvas.draw_text(30, 278, footnote, 2, GrayLevel::Black);

  if (can_cancel) {
    prototype_ui::draw_button(canvas, kLandscape.back, "CANCEL", focus == PregnancyAction::Back, 3);
  }
  render_keypad(canvas, false, focus);
}

} // namespace

void pregnancy_page_render_clock_setup(Canvas &canvas,
                                       const DigitFields &fields,
                                       bool input_error, bool can_cancel,
                                       PregnancyAction focus, bool save_error) {
  render_setup(canvas, "SET DEVICE TIME", "YEAR / MONTH / DAY / HOUR / MINUTE",
               fields, input_error, can_cancel, focus, save_error);
}

void pregnancy_page_render_due_date_setup(Canvas &canvas,
                                          const DigitFields &fields,
                                          bool input_error, bool can_cancel) {
  render_setup(canvas, "SET DUE DATE", "USE YOUR CONFIRMED ESTIMATED DUE DATE",
               fields, input_error, can_cancel);
}

void pregnancy_page_render_source_setup(Canvas &canvas, bool can_cancel, PregnancyAction focus) {
  canvas.clear(GrayLevel::White);
  if (portrait_layout(canvas)) {
    canvas.draw_text(24, 26, ui_text("PREGNANCY SETUP"), 4, GrayLevel::Black);
    canvas.draw_text(24, 72, ui_text("CHOOSE THE DATE YOU KNOW"), 2,
                     GrayLevel::Black);
    prototype_ui::draw_button(canvas, kPortrait.due_source, ui_text("ESTIMATED DUE DATE"),
                focus == PregnancyAction::SelectDueDate, 3);
    prototype_ui::draw_button(canvas, kPortrait.lmp_source,
                ui_text("LAST MENSTRUAL PERIOD"), focus == PregnancyAction::SelectLmp, 3);
    ui_draw_wrapped_text_pixels(
        canvas, ui_tokens::kContentMargin, 594, 432,
        ui_text("A CLINICIAN-CONFIRMED DUE DATE IS PREFERRED"),
        ui_tokens::reading_size(), GrayLevel::Black, 2, 2, FontWeight::Regular);
    if (can_cancel)
      prototype_ui::draw_button(canvas, kPortrait.back, "CANCEL", focus == PregnancyAction::Back, 3);
    return;
  }
  canvas.draw_text_pixels(42, 28, ui_text("PREGNANCY SETUP"),
                          ui_language_is_chinese() ? ui_tokens::kPageHeading
                                                   : font_ui_pixel_size(5),
                          GrayLevel::Black);
  canvas.draw_text(42, 86, ui_text("CHOOSE THE DATE YOU KNOW"), 2,
                   GrayLevel::Black);
  prototype_ui::draw_button(canvas, kLandscape.due_source, ui_text("ESTIMATED DUE DATE"), focus == PregnancyAction::SelectDueDate, 3);
  prototype_ui::draw_button(canvas, kLandscape.lmp_source, ui_text("LAST MENSTRUAL PERIOD"), focus == PregnancyAction::SelectLmp,
              3);
  canvas.draw_text(54, 350,
                   ui_text("A CLINICIAN-CONFIRMED DUE DATE IS PREFERRED"), 2,
                   GrayLevel::Black);
  if (can_cancel)
    prototype_ui::draw_button(canvas, kLandscape.back, "CANCEL", focus == PregnancyAction::Back, 3);
}

void pregnancy_page_render_profile_date_setup(Canvas &canvas,
                                              const DigitFields &fields,
                                              bool input_error,
                                              bool due_date_primary, PregnancyAction focus) {
  render_setup(canvas,
               due_date_primary ? ui_text("SET DUE DATE")
                                : ui_text("SET LAST MENSTRUAL PERIOD"),
               due_date_primary
                   ? ui_text("USE YOUR CONFIRMED ESTIMATED DUE DATE")
                   : ui_text("USE THE FIRST DAY OF YOUR LAST PERIOD"),
               fields, input_error, true, focus);
}

void pregnancy_page_caption_text(uint8_t week, bool chinese, char *out, size_t size) {
  const int stage = caption_stage(week);
  if (chinese) {
    std::snprintf(out, size, "宝宝现在约有%s那么大，%s", pregnancy_plate_caption_zh(week),
                  kCaptionTailZh[stage]);
    return;
  }
  char name[32] = {};
  const char *upper = pregnancy_plate_caption(week);
  for (size_t i = 0; upper[i] != '\0' && i + 1 < sizeof(name); ++i)
    name[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(upper[i])));
  const bool vowel = std::strchr("aeiou", name[0]) != nullptr;
  std::snprintf(out, size, "Your baby is about the size of\n%s %s, %s", vowel ? "an" : "a", name,
                kCaptionTailEn[stage]);
}

void pregnancy_page_render_dashboard(Canvas &canvas,
                                     const PregnancyDate &due_date,
                                     const PregnancyProgress &progress) {
  (void)due_date;
  prototype_ui::begin_page(canvas);
  const bool portrait = portrait_layout(canvas);
  const PageLayout &layout = layout_for(portrait);
  const PlateNumeral &numeral = pregnancy_plate_numeral();
  const int weeks = std::max(0, std::min(99, static_cast<int>(progress.weeks)));
  const uint8_t week = static_cast<uint8_t>(weeks);

  // Portrait is a desk calendar: picture on top, week grid bottom left, the 孕周 block in the
  // space to the right of the grid, centred on the grid's centre line. Landscape puts the picture on
  // the right and the 孕周 block centred above the grid. The object's name is centred under the
  // picture in both.
  // 竖屏台历式：图案在上、周图在左下、孕周块在周图右侧空白处并对齐周图中心线；横屏图案在右、孕周块在周图
  // 正上方居中；物件名都在图案正下方。
  draw_week_grid(canvas, layout, weeks);

  const int hero_x = layout.hero.x + layout.hero.width / 2;
  pixel_asset_draw_centered(
      canvas, hero_x, layout.hero.y + layout.hero.height / 2,
      pregnancy_plate_asset(week), 1, GrayLevel::Black);

  // The caption is a sentence naming the object, centred under the picture. Chinese is one line.
  // English is two lines with a fixed break after "of", so long names are never split:
  //   Your baby is about the size of
  //   a butternut squash, saying hello
  // 说明文字是点名物件的一句话，居中在图案下方：中文一行；英文固定在 “of” 后断成两行，长名字不会被折断。
  const bool chinese = ui_language_is_chinese();
  char caption[kCaptionBufferSize] = {};
  pregnancy_page_caption_text(week, chinese, caption, sizeof(caption));
  if (chinese) {
    draw_centered_line(canvas, hero_x, layout.caption_y, caption, ui_tokens::kBody, kCaptionTracking);
  } else {
    const char *second = std::strchr(caption, '\n');
    char first[kCaptionBufferSize] = {};
    std::memcpy(first, caption, static_cast<size_t>(second - caption));
    const uint8_t px = portrait ? ui_tokens::kBody : ui_tokens::reading_size();
    draw_centered_line(canvas, hero_x, layout.caption_y_en, first, px, 0);
    draw_centered_line(canvas, hero_x, layout.caption_y_en + px + kCaptionLineGap, second + 1, px, 0);
  }

  char digits[8] = {};
  std::snprintf(digits, sizeof(digits), "%d", weeks);
  const int weeks_y = layout.block_top + numeral.height + kWeeksGap;
  const int numeral_width = plate_numeral_width(numeral, digits);
  const char *weeks_label = chinese ? "孕周" : "WEEKS";
  const int weeks_tracking = chinese ? kChineseTracking : kWeeksTracking;
  const int weeks_width = tracked_text_width(weeks_label, ui_tokens::kEmphasis,
                                             weeks_tracking, FontWeight::Medium);
  // Both lines are centred on one vertical line: above the grid's centre line in landscape, in the
  // free space to the right of the grid in portrait.
  // 数字与“孕周”共用一条竖直中线：横屏在周图中心线上方，竖屏在周图右侧空白处。
  draw_plate_numeral(canvas, layout.block_cx - numeral_width / 2, layout.block_top, numeral, digits);
  draw_tracked_text(canvas, layout.block_cx - weeks_width / 2, weeks_y, weeks_label,
                    ui_tokens::kEmphasis, weeks_tracking, FontWeight::Medium);

  draw_menu_icon(canvas, layout.menu);
}

void pregnancy_page_status_battery_origin(bool portrait, int &x, int &y) {
  const PageLayout &layout = layout_for(portrait);
  x = layout.status_x;
  y = layout.status_y;
}

void pregnancy_page_render_sleep_moon(Canvas &canvas) {
  constexpr int kGapAfterBattery = 14;
  const bool portrait = portrait_layout(canvas);
  int bx = 0;
  int by = 0;
  pregnancy_page_status_battery_origin(portrait, bx, by);
  moon_icon_draw(canvas, bx + kBatteryStatusCompactWidth + kGapAfterBattery + kMoonIconSize / 2,
                 by + kBatteryStatusCompactHeight / 2, GrayLevel::Black, GrayLevel::White);
}

void pregnancy_page_render_detail(Canvas &canvas, PregnancyPage page,
                                  const PregnancyProgress &progress,
                                  const WeekContent &content) {
  prototype_ui::begin_page(canvas);
  const bool chinese = ui_language_is_chinese();
  char title[48] = {};
  std::snprintf(title, sizeof(title),
                chinese ? "第 %u 周 · %s" : "WEEK %u · %s",
                static_cast<unsigned>(progress.weeks),
                chinese ? (page == PregnancyPage::Baby ? "宝宝" : "妈妈")
                        : (page == PregnancyPage::Baby ? "BABY" : "MOM"));
  if (portrait_layout(canvas)) {
    canvas.draw_text_pixels(ui_tokens::kContentMargin, 22, title,
                            chinese ? ui_tokens::kPageHeading
                                    : font_ui_pixel_size(3), GrayLevel::Black);
    prototype_ui::draw_button(canvas, kPortrait.home, chinese ? "返回" : "HOME", false, 2);
    canvas.draw_line(24, 82, 456, 82, GrayLevel::Black);
    canvas.draw_text(24, 108, chinese ? "孕周" : "WEEK", 2, GrayLevel::Black);
    char stat[20] = {};
    std::snprintf(stat, sizeof(stat), "%u+%u",
                  static_cast<unsigned>(progress.weeks),
                  static_cast<unsigned>(progress.days));
    canvas.draw_text(24, 140, stat, 6, GrayLevel::Black);
    canvas.draw_text(230, 150, ui_text(pregnancy_stage_name(progress.stage)), 2,
                     GrayLevel::Black);
    char remaining[48] = {};
    std::snprintf(remaining, sizeof(remaining),
                  chinese ? "距离预产期约 %d 天" : "ABOUT %d DAYS TO DUE DATE",
                  progress.days_until_due_date);
    ui_draw_wrapped_text_pixels(canvas, 230, 176, 226, remaining,
                                ui_tokens::reading_size(), GrayLevel::Black, 2, 2,
                                FontWeight::Regular);
    canvas.draw_line(24, 220, 456, 220, GrayLevel::Black);

    if (page == PregnancyPage::Baby) {
      canvas.draw_text(24, 246,
                       chinese ? "宝宝正在感知外面的世界"
                               : "BABY IS DISCOVERING THE WORLD",
                       3, GrayLevel::Black);
      ui_draw_wrapped_text(canvas, 24, 292, 432,
                           chinese ? content.baby_development_zh
                                   : content.baby_development,
                           2, GrayLevel::Black, 5, 8);
      canvas.draw_line(24, 450, 456, 450, GrayLevel::Black);
      canvas.draw_text_pixels(ui_tokens::kContentMargin, 474,
                              chinese ? "身长参考" : "SIZE GUIDE",
                              ui_tokens::reading_size(), GrayLevel::Black);
      const uint8_t reference_size = chinese ? ui_tokens::kEmphasis
                                             : font_ui_pixel_size(3);
      ui_draw_wrapped_text_pixels(canvas, ui_tokens::kContentMargin, 502, 196,
                                  ui_text(content.baby_size_text), reference_size,
                                  GrayLevel::Black, 3, 4, FontWeight::Medium);
      canvas.draw_text_pixels(250, 474, chinese ? "体重参考" : "WEIGHT GUIDE",
                              ui_tokens::reading_size(), GrayLevel::Black);
      ui_draw_wrapped_text_pixels(canvas, 250, 502, 206,
                                  ui_text(content.baby_weight_text), reference_size,
                                  GrayLevel::Black, 3, 4, FontWeight::Medium);
    } else {
      canvas.draw_text(24, 246,
                       chinese ? "身体负担正在逐渐增加"
                               : "YOUR BODY IS CARRYING MORE",
                       3, GrayLevel::Black);
      ui_draw_wrapped_text(canvas, 24, 292, 432,
                           chinese ? content.mother_changes_zh
                                   : content.mother_changes,
                           2, GrayLevel::Black, 5, 8);
      canvas.draw_line(24, 450, 456, 450, GrayLevel::Black);
      canvas.draw_text_pixels(ui_tokens::kContentMargin, 474,
                              chinese ? "本周建议" : "SUGGESTION",
                              ui_tokens::reading_size(), GrayLevel::Black);
      ui_draw_wrapped_text(canvas, 24, 504, 432,
                           chinese ? content.daily_advice_zh
                                   : content.daily_advice,
                           2, GrayLevel::Black, 4, 8);
    }
    prototype_ui::draw_button(canvas, kPortrait.tabs[0], ui_text("OVERVIEW"), false, 2);
    prototype_ui::draw_button(canvas, kPortrait.tabs[1], ui_text("BABY"),
                page == PregnancyPage::Baby, 2);
    prototype_ui::draw_button(canvas, kPortrait.tabs[2], ui_text("MOM"),
                page == PregnancyPage::Mom, 2);
    return;
  }
  canvas.draw_text(24, 22, title, 4, GrayLevel::Black);
  canvas.draw_text(
      24, 57,
      chinese ? (page == PregnancyPage::Baby ? "本周发育变化"
                                             : "常见变化与温和提醒")
              : (page == PregnancyPage::Baby ? "THIS WEEK'S DEVELOPMENT"
                                             : "CHANGES AND GENTLE REMINDERS"),
      2, GrayLevel::Black);
  prototype_ui::draw_button(canvas, kLandscape.home, chinese ? "返回首页" : "HOME", false, 2);
  canvas.draw_line(214, 86, 214, 348, GrayLevel::Black);
  if (page == PregnancyPage::Baby) {
    canvas.draw_text(24, 108, chinese ? "孕周" : "WEEK", 2, GrayLevel::Black);
    char stat[20] = {};
    std::snprintf(stat, sizeof(stat), "%u+%u",
                  static_cast<unsigned>(progress.weeks),
                  static_cast<unsigned>(progress.days));
    canvas.draw_text(24, 142, stat, 7, GrayLevel::Black);
    const int stage_lines = ui_draw_wrapped_text_pixels(
        canvas, ui_tokens::kContentMargin, 210, 166,
        ui_text(pregnancy_stage_name(progress.stage)), ui_tokens::kBody,
        GrayLevel::Black, 2, 4, FontWeight::Medium);
    char remaining[48] = {};
    std::snprintf(remaining, sizeof(remaining),
                  chinese ? "距离预产期约 %d 天" : "ABOUT %d DAYS TO DUE DATE",
                  progress.days_until_due_date);
    ui_draw_wrapped_text_pixels(canvas, ui_tokens::kContentMargin,
                                210 + stage_lines * (ui_tokens::kBody + 4) + 8,
                                166, remaining, ui_tokens::reading_size(),
                                GrayLevel::Black, 3, 4, FontWeight::Medium);
    canvas.draw_text(238, 94,
                     chinese ? "宝宝正在感知外面的世界"
                             : "BABY IS DISCOVERING THE WORLD",
                     3, GrayLevel::Black);
    ui_draw_wrapped_text(canvas, 238, 136, 538,
                         chinese ? content.baby_development_zh
                                 : content.baby_development,
                         2, GrayLevel::Black, 4, 8);
    canvas.draw_line(238, 252, 410, 252, GrayLevel::Black);
    canvas.draw_line(426, 252, 598, 252, GrayLevel::Black);
    canvas.draw_line(614, 252, 776, 252, GrayLevel::Black);
    canvas.draw_text_pixels(238, 266, chinese ? "身长参考" : "SIZE GUIDE",
                            ui_tokens::reading_size(), GrayLevel::Black);
    ui_draw_wrapped_text_pixels(canvas, 238, 287, 172,
                                ui_text(content.baby_size_text), ui_tokens::kBody,
                                GrayLevel::Black, 3, 4, FontWeight::Medium);
    canvas.draw_text_pixels(426, 266, chinese ? "体重参考" : "WEIGHT GUIDE",
                            ui_tokens::reading_size(), GrayLevel::Black);
    ui_draw_wrapped_text_pixels(canvas, 426, 287, 172,
                                ui_text(content.baby_weight_text), ui_tokens::kBody,
                                GrayLevel::Black, 3, 4, FontWeight::Medium);
    canvas.draw_text_pixels(614, 266, chinese ? "本周关键词" : "KEYWORD",
                            ui_tokens::reading_size(), GrayLevel::Black);
    ui_draw_wrapped_text_pixels(canvas, 614, 287, 162,
                                chinese ? "感知 · 活动" : "SENSES · MOTION",
                                ui_tokens::kBody, GrayLevel::Black, 2, 2,
                                FontWeight::Medium);
  } else {
    canvas.draw_text(24, 108, chinese ? "本周重点" : "THIS WEEK", 2,
                     GrayLevel::Black);
    canvas.draw_text(24, 146, chinese ? "休息" : "REST", 5, GrayLevel::Black);
    canvas.draw_text(24, 194, chinese ? "补水" : "HYDRATE", 5,
                     GrayLevel::Black);
    ui_draw_wrapped_text_pixels(canvas, ui_tokens::kContentMargin, 254, 166,
                         chinese ? "关注身体变化，按医护建议安排产检。"
                                 : "NOTICE CHANGES AND FOLLOW YOUR CARE PLAN.",
                         ui_tokens::reading_size(), GrayLevel::Black, 4, 5,
                         FontWeight::Regular);
    canvas.draw_text(238, 94,
                     chinese ? "身体负担正在逐渐增加"
                             : "YOUR BODY IS CARRYING MORE",
                     3, GrayLevel::Black);
    ui_draw_wrapped_text(canvas, 238, 136, 538,
                         chinese ? content.mother_changes_zh
                                 : content.mother_changes,
                         2, GrayLevel::Black, 4, 8);
    canvas.draw_line(238, 252, 410, 252, GrayLevel::Black);
    canvas.draw_line(426, 252, 598, 252, GrayLevel::Black);
    canvas.draw_line(614, 252, 776, 252, GrayLevel::Black);
    canvas.draw_text_pixels(238, 266, chinese ? "建议" : "SUGGESTION",
                            ui_tokens::reading_size(), GrayLevel::Black);
    canvas.draw_text(238, 287, chinese ? "分段活动" : "PACE ACTIVITY", 2,
                     GrayLevel::Black);
    canvas.draw_text_pixels(426, 266, chinese ? "记录" : "RECORD",
                            ui_tokens::reading_size(), GrayLevel::Black);
    canvas.draw_text(426, 287, chinese ? "体重趋势" : "WEIGHT TREND", 2,
                     GrayLevel::Black);
    canvas.draw_text_pixels(614, 266, chinese ? "如感不适" : "IF UNWELL",
                            ui_tokens::reading_size(), GrayLevel::Black);
    canvas.draw_text(614, 287, chinese ? "联系医护" : "CONTACT CARE", 2,
                     GrayLevel::Black);
  }
  prototype_ui::draw_button(canvas, kLandscape.tabs[0], ui_text("OVERVIEW"), false, 2);
  prototype_ui::draw_button(canvas, kLandscape.tabs[1], ui_text("BABY"), page == PregnancyPage::Baby,
              2);
  prototype_ui::draw_button(canvas, kLandscape.tabs[2], ui_text("MOM"), page == PregnancyPage::Mom, 2);
}

size_t pregnancy_page_targets(PregnancyPage page, bool can_cancel, int width,
                              int height, PregnancyTarget *out,
                              size_t capacity) {
  const PageLayout &layout = layout_for(height > width);
  size_t count = 0U;
  const auto add = [&](const Rect &rect, PregnancyAction action) {
    if (out != nullptr && count < capacity)
      out[count] = {rect, action};
    ++count;
  };
  if (page == PregnancyPage::Settings) {
    constexpr PregnancyAction actions[] = {PregnancyAction::EditClock, PregnancyAction::EditProfile,
      PregnancyAction::ToggleLanguage, PregnancyAction::RefreshDisplay, PregnancyAction::OpenWifi, PregnancyAction::Back};
    const int x = height > width ? ui_tokens::kContentMargin : 100;
    const int w = width - 2 * x;
    const int start = height > width ? 136 : 94;
    const int pitch = height > width ? 88 : 61;
    for (int i = 0; i < 6; ++i) add({x, start + pitch * i, w, ui_tokens::kButtonHeight}, actions[i]);
  } else if (page == PregnancyPage::Wifi) {
    constexpr PregnancyAction actions[] = {PregnancyAction::ProvisionWifi, PregnancyAction::SyncNow,
        PregnancyAction::ForgetWifi, PregnancyAction::Back};
    const int x = height > width ? ui_tokens::kContentMargin : 100;
    for (int i = 0; i < 4; ++i)
      add({x, height > width ? 300 + i * 88 : 185 + i * 68, width - 2*x, ui_tokens::kButtonHeight}, actions[i]);
  } else if (page == PregnancyPage::WifiPortal || page == PregnancyPage::ForgetWifi) {
    const int x = ui_tokens::kContentMargin;
    const int w = page == PregnancyPage::WifiPortal ? width - 2*x : (width - 3*x)/2;
    add({x, height - 90, w, ui_tokens::kButtonHeight}, PregnancyAction::Back);
    if (page == PregnancyPage::ForgetWifi)
      add({2*x + w, height - 90, w, ui_tokens::kButtonHeight}, PregnancyAction::ConfirmForget);
  } else if (page == PregnancyPage::ConfirmProfile || page == PregnancyPage::StorageError) {
    const int x = ui_tokens::kContentMargin;
    const int w = (width - 3 * x) / 2;
    add({x, height - 96, w, ui_tokens::kButtonHeight},
        page == PregnancyPage::ConfirmProfile ? PregnancyAction::SaveProfile : PregnancyAction::RetryLoad);
    if (page == PregnancyPage::ConfirmProfile || can_cancel)
      add({2 * x + w, height - 96, w, ui_tokens::kButtonHeight},
          page == PregnancyPage::ConfirmProfile ? PregnancyAction::Back : PregnancyAction::ResetConfig);
  } else if (page == PregnancyPage::SourceSetup) {
    add(layout.due_source, PregnancyAction::SelectDueDate);
    add(layout.lmp_source, PregnancyAction::SelectLmp);
    if (can_cancel)
      add(layout.back, PregnancyAction::Back);
  } else if (page == PregnancyPage::Dashboard) {
    add(layout.menu, PregnancyAction::OpenSettings);
    add(layout.hero, PregnancyAction::ShowBaby);
    add(layout.numeral, PregnancyAction::ShowMom);
  } else if (page == PregnancyPage::Baby || page == PregnancyPage::Mom) {
    add(layout.home, PregnancyAction::ShowOverview);
    add(layout.tabs[0], PregnancyAction::ShowOverview);
    add(layout.tabs[1], PregnancyAction::ShowBaby);
    add(layout.tabs[2], PregnancyAction::ShowMom);
  } else {
    if (can_cancel)
      add(layout.back, PregnancyAction::Back);
    // The value fields (year, month, ...) select which part the keys edit.
    Rect cells[DigitFields::kMaxFields];
    const size_t fields = digit_field_cells(
        layout.input,
        page == PregnancyPage::ClockSetup ? DigitFieldKind::DateTime
                                          : DigitFieldKind::Date,
        layout.input_size, cells, DigitFields::kMaxFields);
    for (size_t index = 0U; index < fields; ++index)
      add(cells[index], static_cast<PregnancyAction>(
                            static_cast<int>(PregnancyAction::Field0) +
                            static_cast<int>(index)));
    for (size_t index = 0U; index < 12U; ++index)
      add(layout.keys[index], kKeyActions[index]);
  }
  return count < capacity ? count : capacity;
}

PregnancyAction pregnancy_page_action_at(PregnancyPage page, bool can_cancel,
                                         int width, int height, int x, int y) {
  if (x < 0 || y < 0 || x >= width || y >= height) {
    return PregnancyAction::None;
  }
  PregnancyTarget targets[kMaxPregnancyTargets];
  const size_t count = pregnancy_page_targets(
      page, can_cancel, width, height, targets, kMaxPregnancyTargets);
  for (size_t index = 0U; index < count; ++index) {
    if (targets[index].rect.contains(x, y))
      return targets[index].action;
  }
  return PregnancyAction::None;
}

PregnancyAction pregnancy_page_action_at(PregnancyPage page, bool can_cancel,
                                         int x, int y) {
  return pregnancy_page_action_at(page, can_cancel, kScreenWidth, kScreenHeight,
                                  x, y);
}

bool pregnancy_action_field(PregnancyAction action, size_t &field) {
  if (action < PregnancyAction::Field0 || action > PregnancyAction::Field4) {
    return false;
  }
  field = static_cast<size_t>(static_cast<int>(action) -
                              static_cast<int>(PregnancyAction::Field0));
  return true;
}

bool pregnancy_action_digit(PregnancyAction action, char &digit) {
  if (action < PregnancyAction::Digit0 || action > PregnancyAction::Digit9) {
    return false;
  }
  digit = static_cast<char>('0' + static_cast<int>(action) -
                            static_cast<int>(PregnancyAction::Digit0));
  return true;
}

const char *pregnancy_page_name(PregnancyPage page) {
  switch (page) {
  case PregnancyPage::ClockSetup:
    return "clock_setup";
  case PregnancyPage::SourceSetup:
    return "source_setup";
  case PregnancyPage::DateSetup:
    return "date_setup";
  case PregnancyPage::Dashboard:
    return "dashboard";
  case PregnancyPage::Baby:
    return "baby";
  case PregnancyPage::Mom:
    return "mom";
  case PregnancyPage::Settings: return "settings";
  case PregnancyPage::ConfirmProfile: return "confirm_profile";
  case PregnancyPage::StorageError: return "storage_error";
  case PregnancyPage::Wifi: return "wifi";
  case PregnancyPage::WifiPortal: return "wifi_portal";
  case PregnancyPage::ForgetWifi: return "forget_wifi";
  }
  return "unknown";
}

const char *pregnancy_action_name(PregnancyAction action) {
  switch (action) {
  case PregnancyAction::None:
    return "none";
  case PregnancyAction::Digit0:
    return "digit_0";
  case PregnancyAction::Digit1:
    return "digit_1";
  case PregnancyAction::Digit2:
    return "digit_2";
  case PregnancyAction::Digit3:
    return "digit_3";
  case PregnancyAction::Digit4:
    return "digit_4";
  case PregnancyAction::Digit5:
    return "digit_5";
  case PregnancyAction::Digit6:
    return "digit_6";
  case PregnancyAction::Digit7:
    return "digit_7";
  case PregnancyAction::Digit8:
    return "digit_8";
  case PregnancyAction::Digit9:
    return "digit_9";
  case PregnancyAction::Delete:
    return "delete";
  case PregnancyAction::Continue:
    return "continue";
  case PregnancyAction::Back:
    return "back";
  case PregnancyAction::SelectDueDate:
    return "select_due_date";
  case PregnancyAction::SelectLmp:
    return "select_lmp";
  case PregnancyAction::ShowOverview:
    return "show_overview";
  case PregnancyAction::ShowBaby:
    return "show_baby";
  case PregnancyAction::ShowMom:
    return "show_mom";
  case PregnancyAction::OpenSettings:
    return "open_settings";
  case PregnancyAction::Field0:
    return "field_0";
  case PregnancyAction::Field1:
    return "field_1";
  case PregnancyAction::Field2:
    return "field_2";
  case PregnancyAction::Field3:
    return "field_3";
  case PregnancyAction::Field4:
    return "field_4";
  case PregnancyAction::EditClock: return "edit_clock";
  case PregnancyAction::EditProfile: return "edit_profile";
  case PregnancyAction::ToggleLanguage: return "language";
  case PregnancyAction::RefreshDisplay: return "refresh";
  case PregnancyAction::SaveProfile: return "save";
  case PregnancyAction::RetryLoad: return "retry";
  case PregnancyAction::ResetConfig: return "reset_config";
  case PregnancyAction::OpenWifi: return "open_wifi";
  case PregnancyAction::ProvisionWifi: return "provision_wifi";
  case PregnancyAction::SyncNow: return "sync_now";
  case PregnancyAction::ForgetWifi: return "forget_wifi";
  case PregnancyAction::ConfirmForget: return "confirm_forget";
  }
  return "unknown";
}

void pregnancy_page_render_settings(Canvas &canvas, PregnancyAction focus, bool save_error) {
  prototype_ui::begin_page(canvas);
  prototype_ui::draw_header(canvas, "SETTINGS", save_error ? "SAVE FAILED - TRY AGAIN" : "SIDE: SELECT   TOP: OPEN");
  const char *labels[] = {"SET DEVICE TIME", "PREGNANCY SETTINGS",
    ui_language_is_chinese() ? "LANGUAGE: CHINESE" : "LANGUAGE: ENGLISH",
    "DISPLAY CLEAN REFRESH", "WI-FI TIME SYNC", "RETURN TO BABY WEEK"};
  PregnancyTarget targets[6];
  const size_t count = pregnancy_page_targets(PregnancyPage::Settings, true, canvas.width(), canvas.height(), targets, 6);
  for (size_t i = 0; i < count; ++i)
    prototype_ui::draw_button(canvas, targets[i].rect, labels[i], targets[i].action == focus);
}

void pregnancy_page_render_confirmation(Canvas &canvas, const PregnancyProfile &profile,
                                        PregnancyAction focus, bool save_error) {
  prototype_ui::begin_page(canvas);
  prototype_ui::draw_header(canvas, "CONFIRM PREGNANCY", save_error ? "SAVE FAILED - TRY AGAIN" : "CHECK BEFORE SAVING");
  const PregnancyDate &date = profile.use_due_date_as_primary ? profile.estimated_due_date : profile.last_menstrual_period;
  canvas.draw_text_pixels(ui_tokens::kContentMargin, 140,
      ui_text(profile.use_due_date_as_primary ? "ESTIMATED DUE DATE" : "LAST MENSTRUAL PERIOD"),
      ui_tokens::kSectionHeading, GrayLevel::Black);
  char text[20];
  std::snprintf(text, sizeof(text), "%04u-%02u-%02u", date.year, date.month, date.day);
  canvas.draw_text_pixels(ui_tokens::kContentMargin, 192, text, ui_tokens::kPageHeading, GrayLevel::Black);
  canvas.draw_text_pixels(ui_tokens::kContentMargin, 260, ui_text("SAVED ONLY ON THIS DEVICE"), ui_tokens::reading_size(), GrayLevel::Black);
  PregnancyTarget targets[2];
  pregnancy_page_targets(PregnancyPage::ConfirmProfile, true, canvas.width(), canvas.height(), targets, 2);
  prototype_ui::draw_button(canvas, targets[0].rect, "SAVE", focus == PregnancyAction::SaveProfile);
  prototype_ui::draw_button(canvas, targets[1].rect, "CANCEL", focus == PregnancyAction::Back);
}

void pregnancy_page_render_storage_error(Canvas &canvas, bool can_reset, PregnancyAction focus) {
  prototype_ui::begin_page(canvas);
  prototype_ui::draw_header(canvas, "CONFIGURATION UNAVAILABLE", "SAVED VALUES WERE NOT LOADED");
  ui_draw_wrapped_text_pixels(canvas, ui_tokens::kContentMargin, 150,
      canvas.width() - 2 * ui_tokens::kContentMargin,
      ui_text(can_reset ? "RETRY OR SET UP AGAIN. OLD SD DATA IS UNCHANGED."
                        : "RESTART AND RETRY. STORAGE WAS NOT ERASED."),
      ui_tokens::reading_size(), GrayLevel::Black, 4, 8, FontWeight::Regular);
  PregnancyTarget targets[2];
  const size_t count = pregnancy_page_targets(PregnancyPage::StorageError, can_reset, canvas.width(), canvas.height(), targets, 2);
  prototype_ui::draw_button(canvas, targets[0].rect, "RETRY", focus == PregnancyAction::RetryLoad);
  if (count == 2) prototype_ui::draw_button(canvas, targets[1].rect, "SET UP AGAIN", focus == PregnancyAction::ResetConfig);
}

void pregnancy_page_render_wifi(Canvas &canvas, PregnancyPage page,
                                PregnancyAction focus, const TimeSyncView &view) {
  prototype_ui::begin_page(canvas);
  const int x = ui_tokens::kContentMargin;
  const bool portrait = canvas.height() > canvas.width();
  PregnancyTarget targets[4];
  const size_t count = pregnancy_page_targets(page, true, canvas.width(), canvas.height(), targets, 4);
  auto line = [&](int y, const char *label, uint8_t size) {
    canvas.draw_text_pixels(x, y, label, size, GrayLevel::Black);
  };
  if (page == PregnancyPage::WifiPortal) {
    prototype_ui::draw_header(canvas, "WI-FI SETUP", "HOTSPOT CLOSES IN 5 MIN");
    const int y = portrait ? 155 : 101;
    const int step = portrait ? 130 : 90;
    line(y, "1. JOIN ON YOUR PHONE", ui_tokens::kBody);
    line(y + 30, view.hotspot, ui_tokens::kSectionHeading);
    line(y + step, "2. HOTSPOT PASSWORD", ui_tokens::kBody);
    line(y + step + 30, view.access_key, ui_tokens::kSectionHeading);
    line(y + 2*step, "3. IF NO POPUP, OPEN", ui_tokens::kBody);
    line(y + 2*step + 30, "http://192.168.4.1", ui_tokens::kSectionHeading);
    prototype_ui::draw_button(canvas, targets[0].rect, "CANCEL", true);
    return;
  }
  if (page == PregnancyPage::ForgetWifi) {
    prototype_ui::draw_header(canvas, "FORGET WI-FI?", "DAILY TIME SYNC WILL STOP");
    line(160, "DEVICE CLOCK WILL KEEP RUNNING", ui_tokens::kBody);
    prototype_ui::draw_button(canvas, targets[0].rect, "CANCEL", focus == PregnancyAction::Back);
    prototype_ui::draw_button(canvas, targets[1].rect, "FORGET WI-FI", focus == PregnancyAction::ConfirmForget);
    return;
  }
  const char *status = "SET UP WI-FI TO START";
  switch (view.status) {
  case SyncStatus::Ready: status = "DAILY SYNC ENABLED"; break;
  case SyncStatus::Connecting: status = "CONNECTING TO WI-FI"; break;
  case SyncStatus::Synchronizing: status = "GETTING NETWORK TIME"; break;
  case SyncStatus::Synced: status = "TIME UPDATED"; break;
  case SyncStatus::Offline: status = "WI-FI FAILED - CHECK PASSWORD"; break;
  case SyncStatus::TimeUnavailable: status = "TIME SERVER UNAVAILABLE"; break;
  case SyncStatus::ClockError: status = "CLOCK WRITE FAILED"; break;
  case SyncStatus::StorageError: status = "SAVE FAILED - TRY AGAIN"; break;
  case SyncStatus::Expired: status = "HOTSPOT TIMED OUT"; break;
  case SyncStatus::StartError: status = "WI-FI COULD NOT START"; break;
  default: break;
  }
  prototype_ui::draw_header(canvas, "WI-FI TIME SYNC", status);
  const int zone = std::abs(view.offset_minutes);
  char text[40];
  std::snprintf(text, sizeof text, "00:01   UTC%c%02d:%02d", view.offset_minutes < 0 ? '-' : '+', zone/60, zone%60);
  const int y = portrait ? 135 : 95;
  line(y, "DAILY", ui_tokens::kBody);
  canvas.draw_text_pixels(155, y, text, ui_tokens::kBody, GrayLevel::Black);
  line(y + 36, "LAST SYNC", ui_tokens::kBody);
  PregnancyDate date{};
  if (view.last_success && pregnancy_date_from_day_index(view.last_success / 86400, date))
    std::snprintf(text, sizeof text, "%04u-%02u-%02u  %02u:%02u", date.year, date.month, date.day,
                  unsigned(view.last_success / 3600 % 24), unsigned(view.last_success / 60 % 60));
  else std::snprintf(text, sizeof text, "--");
  canvas.draw_text_pixels(155, y + 36, text, ui_tokens::kBody, GrayLevel::Black);
  const char *labels[] = {"SET UP WI-FI", "SYNC NOW", "FORGET WI-FI", "BACK"};
  for (size_t i = 0; i < count; ++i)
    prototype_ui::draw_button(canvas, targets[i].rect, labels[i], targets[i].action == focus);
}
