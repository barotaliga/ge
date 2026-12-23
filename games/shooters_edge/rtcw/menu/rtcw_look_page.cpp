// Return to Castle Wolfenstein's menu look, laid out (rtcw_look.hpp): the root's line of words, the
// strip over a level, and the window of rows, as pieces on the 640 by 480 field.
//
// ge:summary Return to Castle Wolfenstein's menu pages laid out: root, strip and window of rows
// ge:keywords rtcw menu rtcw_look_page layout root-words strip-buttons window-rows tabs hint slider
// ge:skill ui gen3
// ge:test tests/rtcw_look_test.cpp
#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "gen3/screen_field.hpp"
#include "shooters_edge/menu/controls_page.hpp"
#include "shooters_edge/menu/main_menu.hpp"
#include "shooters_edge/rtcw/hud/rtcw_language.hpp"
#include "shooters_edge/rtcw/menu/rtcw_look.hpp"
#include "shooters_edge/rtcw/menu/rtcw_menu.hpp"

namespace shooters_edge::menu {

namespace {

namespace ui = ge::ui;
using ge::gen3::kFieldHigh;
using ge::gen3::kFieldWide;
using ge::gen3::MenuColour;
using ge::gen3::MenuFonts;
using ge::gen3::MenuPiece;
using ge::gen3::MenuPieceKind;

constexpr float kWordScale = 0.23f, kRowScale = 0.22f;
// The words outside the window: the normal font whatever their size, a deep shadow under them.
constexpr int32_t kNormalFont = 1, kShadowed = 6;

constexpr MenuColour kPlain{1, 1, 1, 1}, kPale{0.9f, 0.9f, 0.9f, 0.9f};
constexpr MenuColour kDim{0.6f, 0.6f, 0.6f, 0.6f};
constexpr MenuColour kGold{1, 0.75f, 0, 1};             // the focus on every page but the root
constexpr MenuColour kRootFocus{0.9f, 0.85f, 1, 0.8f};  // and on the root
constexpr MenuColour kShade{0, 0, 0, 0.25f}, kEdge{0.5f, 0.5f, 0.5f, 0.5f};
constexpr MenuColour kShadeInLevel{0, 0, 0, 0.5f};  // the game behind it is brighter
constexpr MenuColour kTabStrip{0.3f, 0.5f, 0.2f, 0.25f};
constexpr MenuColour kRowBack{1, 1, 1, 0.07f}, kRowLit{1, 1, 1, 0.18f};

// The root's words: their feet's line, and the ground left and right of the emblem.
constexpr float kRootFoot = 410, kRootEdge = 16, kRootGap = 18, kRootLeastGap = 8;
constexpr float kEmblemLeft = 226, kEmblemRight = 414;

// The strip's words.
constexpr float kStripTop = 88, kStripTall = 20, kStripWide = 58, kStripFoot = 104;
constexpr float kStripLeft = 36, kStripRight = 606, kStripPad = 6;

// The window, its title above it, the strip of its set's pages and its rows.
constexpr ui::Rect kWindow{100, 127, 443, 300};
constexpr float kTitleFoot = 124;
constexpr ui::Rect kTabs{102, 131, 439, 20};
constexpr float kTabFoot = 145;
constexpr float kRowsTop = 155, kRowPitch = 15, kRowTall = 12, kRowFoot = 10;
constexpr size_t kRowsShown = 17;
constexpr float kRowsLeft = 152, kRowsWide = 340, kRowsMiddle = 316, kValueGap = 16;
constexpr float kSliderWide = ge::gen3::kMenuSliderWidth, kSliderTall = 16;
constexpr float kThumbWide = 12, kThumbTall = 20;

// A page of saves: its rows give way to the picture of the one in focus, in a grey line.
constexpr float kSavesLeft = 112, kSavesWide = 262;
constexpr ui::Rect kShot{385, 189, 148, 110};

constexpr ui::Rect kBackPlace{30, 450, 64, 16};
constexpr float kHintLeft = 110, kHintFoot = 462;

class Page {
 public:
  Page(const MenuFonts& fonts, RtcwLookPage& out) : fonts_(fonts), out_(out) {}

  void picture(std::string_view name, const ui::Rect& r, const MenuColour& c = kPlain) {
    MenuPiece p;
    p.kind = MenuPieceKind::picture;
    p.rect = {r.x, r.y, r.w, r.h};
    p.picture = name;
    p.colour = c;
    out_.pieces.push_back(std::move(p));
  }

  void fill(const ui::Rect& r, const MenuColour& c) {
    MenuPiece p;
    p.rect = {r.x, r.y, r.w, r.h};
    p.colour = c;
    out_.pieces.push_back(std::move(p));
  }

  void frame(const ui::Rect& r, const MenuColour& c) {
    fill({r.x, r.y, r.w, 1}, c);
    fill({r.x, r.y + r.h - 1, r.w, 1}, c);
    fill({r.x, r.y + 1, 1, r.h - 2}, c);
    fill({r.x + r.w - 1, r.y + 1, 1, r.h - 2}, c);
  }

  float width(std::string_view words, float scale, int32_t style = 0) const {
    return static_cast<float>(fonts_.width(words, scale, font_of(style)));
  }

  void words(std::string text, float x, float foot, float scale, const MenuColour& c,
             int32_t style = 0) {
    MenuPiece p;
    p.kind = MenuPieceKind::text;
    p.text.text = std::move(text);
    p.text.x = x;
    p.text.y = foot;
    p.text.scale = scale;
    p.text.style = style;
    p.text.font = font_of(style);
    p.text.colour = c;
    out_.pieces.push_back(std::move(p));
  }

  // `text` cut to what `room` holds.
  std::string cut(std::string text, float scale, float room) const {
    while (!text.empty() && width(text, scale) > room) text.pop_back();
    return text;
  }

 private:
  static int32_t font_of(int32_t style) { return style == kShadowed ? kNormalFont : 0; }

  const MenuFonts& fonts_;
  RtcwLookPage& out_;
};

// The dark top with the flaming name between its two gold lines.
void banner(Page& p) {
  p.picture("BLACKGRAD", {0, -4, kFieldWide, 132});
  p.picture("FLAME", {210, 20, 220, 67});
  p.picture("WOLFFLAMELOGO", {200, -5, 240, 120});
  p.picture("gold_line", {0, 76, 226, 10});
  p.picture("gold_line", {414, 76, 230, 10});
}

void bands(Page& p) {
  p.picture("band2", {360, 20, 128, 640});
  p.picture("bands", {0, -480, kFieldWide, 1024});
}

MenuColour ink(const ui::Item& it, bool focus, const MenuColour& lit = kGold) {
  return it.disabled ? kDim : focus ? lit : kPale;
}

// `items` on one line from `left`, or ending at `right`, as far apart as the room allows.
void root_words(Page& p, const ui::Page& page, size_t from, size_t to, float left, float right,
                bool ends_right, std::vector<ui::Rect>& boxes) {
  if (from >= to) return;
  float wide = 0;
  for (size_t i = from; i < to; ++i) wide += p.width(page.items[i].text, kWordScale, kShadowed);
  const auto gaps = static_cast<float>(to - from - 1);
  float scale = kWordScale, gap = kRootGap;
  if (gaps > 0) gap = std::clamp((right - left - wide) / gaps, kRootLeastGap, kRootGap);
  if (const float all = wide + gap * gaps; all > right - left) {
    const float by = (right - left) / all;
    scale *= by, gap *= by, wide *= by;
  }
  float x = ends_right ? right - wide - gap * gaps : left;
  for (size_t i = from; i < to; ++i) {
    const ui::Item& it = page.items[i];
    const float w = p.width(it.text, scale, kShadowed);
    const bool focus = static_cast<int>(i) == page.focus && it.stop();
    p.words(it.text, x, kRootFoot, scale, ink(it, focus, kRootFocus), kShadowed);
    boxes[i] = {x - 2, kRootFoot - 14, w + 4, 18};
    x += w + gap;
  }
}

void root_page(Page& p, const ui::Page& page, std::vector<ui::Rect>& boxes) {
  p.fill({0, 0, kFieldWide, kFieldHigh}, {0, 0, 0, 1});
  p.picture("backimage2", {0, 0, kFieldWide, kFieldHigh});
  p.picture("video_over1", {230, 0, 410, kFieldHigh});
  bands(p);
  p.picture("backimage4", {0, 0, 343, kFieldHigh});
  banner(p);
  p.picture("BLACKGRAD", {0, 370, kFieldWide, -128});  // upside down: dark at the foot
  p.picture("WOLFICON", {220, 380, 200, 100});
  p.picture("gold_line", {0, 410, 250, 10});
  p.picture("gold_line", {390, 410, 250, 10});
  const size_t half = page.items.size() / 2;
  root_words(p, page, 0, half, kRootEdge, kEmblemLeft, false, boxes);
  root_words(p, page, half, page.items.size(), kEmblemRight, kFieldWide - kRootEdge, true, boxes);
}

// `shown` on one line spread from `left` to `right`, each in a box `tall` high from `top`.
void spread_words(Page& p, const ui::Page& page, const std::vector<size_t>& shown,
                  const ui::Rect& line, float foot, float scale, int32_t style,
                  std::vector<ui::Rect>& boxes) {
  if (shown.empty()) return;
  std::vector<float> wide;
  float all = 0;
  for (const size_t i : shown) {
    wide.push_back(std::max(kStripWide, p.width(page.items[i].text, scale, style) + 2 * kStripPad));
    all += wide.back();
  }
  const float squeeze = std::min(1.0f, line.w / all);
  const float gap =
      shown.size() > 1 ? (line.w - all * squeeze) / static_cast<float>(shown.size() - 1) : 0;
  float x = line.x;
  for (size_t k = 0; k < shown.size(); ++k) {
    const ui::Item& it = page.items[shown[k]];
    const bool focus = static_cast<int>(shown[k]) == page.focus && it.stop();
    const ui::Rect box{x, line.y, wide[k] * squeeze, line.h};
    const float w = p.width(it.text, scale * squeeze, style);
    p.words(it.text, box.x + (box.w - w) / 2, foot, scale * squeeze, ink(it, focus), style);
    boxes[shown[k]] = box;
    x += box.w + gap;
  }
}

void strip_page(Page& p, const ui::Page& page, std::vector<ui::Rect>& boxes) {
  banner(p);
  std::vector<size_t> shown;
  for (size_t i = 0; i < page.items.size(); ++i)
    if (page.items[i].kind != ui::ItemKind::label) shown.push_back(i);
  spread_words(p, page, shown, {kStripLeft, kStripTop, kStripRight - kStripLeft, kStripTall},
               kStripFoot, kWordScale, kShadowed, boxes);
}

// A row of the window: its words up to the line the values start at and its value past it, or its
// words alone in the middle.
void row(Page& p, const ui::Item& it, const ui::Rect& box, bool focus, double seconds) {
  const bool heading = it.kind == ui::ItemKind::label;
  if (!heading) p.fill(box, focus ? kRowLit : kRowBack);
  const MenuColour c = heading || (it.stop() && !focus) ? kPlain : ink(it, focus);
  const float foot = box.y + kRowFoot;
  std::string value = ui::item_value(it, hud::rtcw_say("Yes"), hud::rtcw_say("No"));
  const bool typed = it.kind == ui::ItemKind::text;
  if (value.empty() && !typed && it.kind != ui::ItemKind::slider) {
    const std::string text = p.cut(it.text, kRowScale, box.w);
    p.words(text, box.x + (box.w - p.width(text, kRowScale)) / 2, foot, kRowScale, c);
    return;
  }
  const std::string text = p.cut(it.text + ":", kRowScale, kRowsMiddle - box.x);
  p.words(text, kRowsMiddle - p.width(text, kRowScale), foot, kRowScale, c);
  float x = kRowsMiddle + kValueGap;
  if (it.kind == ui::ItemKind::slider) {
    const double span = it.max - it.min;
    const auto share =
        static_cast<float>(span > 0 ? std::clamp((it.value - it.min) / span, 0.0, 1.0) : 0.0);
    p.picture("ui/assets/slider2", {x, box.y - 2, kSliderWide, kSliderTall}, c);
    p.picture("ui/assets/sliderbutt_1",
              {x + share * kSliderWide - kThumbWide / 2, box.y - 4, kThumbWide, kThumbTall}, c);
    x += kSliderWide + kValueGap / 2;
  }
  if (typed && focus && static_cast<int64_t>(seconds * 4) % 2 == 0) value += '_';
  p.words(p.cut(value, kRowScale, box.x + box.w - x), x, foot, kRowScale, c);
}

void window_page(Page& p, const ui::Page& page, const OwnLookFrame& frame, RtcwLookPage& out) {
  std::vector<ui::Rect>& boxes = out.items;
  if (!frame.in_level) {
    p.fill({0, 0, kFieldWide, kFieldHigh}, {0, 0, 0, 1});
    p.picture("menu_select", {0, 0, kFieldWide, kFieldHigh});
    bands(p);
  }
  banner(p);
  if (!frame.in_level) p.picture("BLACKGRAD", {0, 420, kFieldWide, -128});
  std::vector<size_t> rows, tabs;
  size_t focus = 0, back = page.items.size();
  for (size_t i = 0; i < page.items.size(); ++i) {
    const ui::Item& it = page.items[i];
    if (it.kind == ui::ItemKind::back) {
      back = i;
    } else if (it.id.starts_with(kTabPrefix)) {
      tabs.push_back(i);
    } else {
      if (static_cast<int>(i) == page.focus) focus = rows.size();
      rows.push_back(i);
    }
  }
  const size_t count = std::min(rows.size(), kRowsShown);
  const size_t first =
      std::min(focus > count / 2 ? focus - count / 2 : size_t{0}, rows.size() - count);

  p.fill(kWindow, frame.in_level ? kShadeInLevel : kShade);
  p.frame(kWindow, kEdge);
  p.words(page.title, kWindow.x + (kWindow.w - p.width(page.title, kRowScale, kShadowed)) / 2,
          kTitleFoot, kRowScale, kPale, kShadowed);
  if (!tabs.empty()) p.fill(kTabs, kTabStrip);
  const bool shots =
      std::ranges::any_of(page.items, [](const ui::Item& it) { return it.picture != nullptr; });
  if (shots) {
    p.frame(kShot, kEdge);
    out.shot_at = {kShot.x + 1, kShot.y + 1, kShot.w - 2, kShot.h - 2};
    if (page.focus >= 0 && static_cast<size_t>(page.focus) < page.items.size())
      out.shot = page.items[static_cast<size_t>(page.focus)].picture;
  }
  spread_words(p, page, tabs, kTabs, kTabFoot, kRowScale, 0, boxes);
  for (size_t k = first; k < first + count; ++k) {
    const size_t i = rows[k];
    const ui::Rect box{shots ? kSavesLeft : kRowsLeft,
                       kRowsTop + static_cast<float>(k - first) * kRowPitch,
                       shots ? kSavesWide : kRowsWide, kRowTall};
    row(p, page.items[i], box, static_cast<int>(i) == page.focus && page.items[i].stop(), frame.t);
    boxes[i] = box;
  }
  if (back < page.items.size()) {
    const ui::Item& it = page.items[back];
    p.words(it.text, kBackPlace.x + 6, kBackPlace.y + 12, kWordScale,
            ink(it, static_cast<int>(back) == page.focus), kShadowed);
    boxes[back] = kBackPlace;
  }
  if (page.focus >= 0 && static_cast<size_t>(page.focus) < page.items.size()) {
    const std::string& hint = page.items[static_cast<size_t>(page.focus)].hint;
    if (!hint.empty())
      p.words(p.cut(hint, kRowScale, kFieldWide - kHintLeft - kRootEdge), kHintLeft, kHintFoot,
              kRowScale, kPale);
  }
}

// A label in the language spoken: in capitals where the English one is.
std::string label(const std::string& english) {
  std::string said = hud::rtcw_say(english);
  if (said == english || std::ranges::any_of(english, [](char c) { return c >= 'a' && c <= 'z'; }))
    return said;
  constexpr uint8_t kFirstSmall = 0xE0, kLastSmall = 0xFE, kDivision = 0xF7, kDown = 0x20;
  for (char& c : said) {
    const auto letter = uint8_t(c);
    const bool accented = letter >= kFirstSmall && letter <= kLastSmall && letter != kDivision;
    if (accented || (c >= 'a' && c <= 'z')) c = char(letter - kDown);
  }
  return said;
}

// The keys an action is on, as the page of keys lists them ("UP, WHEEL UP"), by the language's own
// names.
std::string keys_label(std::string_view shown) {
  constexpr std::string_view kBetween = ", ";
  constexpr std::pair<std::string_view, std::string_view> kWheel[] = {{"wheel up", "mwheelup"},
                                                                      {"wheel dn", "mwheeldown"}};
  std::string out;
  while (!shown.empty()) {
    const size_t end = shown.find(kBetween);
    std::string bind = hud::rtcw_text_key(shown.substr(0, end));
    for (const auto& [listed, name] : kWheel)
      if (bind == listed) bind = name;
    if (!out.empty()) out += kBetween;
    out += hud::rtcw_key_name(bind);
    if (end == shown.npos) break;
    shown.remove_prefix(end + kBetween.size());
  }
  return out;
}

// `page` in the language spoken.
ui::Page told(ui::Page page) {
  page.title = label(page.title);
  for (ui::Item& it : page.items) {
    const bool key = control_of(it.id, rtcw_menu().controls) != nullptr;
    it.text = label(it.text);
    it.hint = hud::rtcw_say(it.hint);
    for (std::string& choice : it.choices) choice = key ? keys_label(choice) : label(choice);
  }
  return page;
}

}  // namespace

RtcwLookPage rtcw_look_page(const ui::Menu& menu, const MenuFonts& fonts,
                            const OwnLookFrame& frame) {
  RtcwLookPage out;
  std::optional<ui::Page> said;
  if (hud::rtcw_language() != hud::kRtcwEnglish) said = told(menu.top());
  const ui::Page& page = said ? *said : menu.top();
  out.items.assign(page.items.size(), {});
  Page p(fonts, out);
  if (frame.level_page)
    strip_page(p, page, out.items);
  else if (page.title.empty())
    root_page(p, page, out.items);
  else
    window_page(p, page, frame, out);
  return out;
}

}  // namespace shooters_edge::menu
