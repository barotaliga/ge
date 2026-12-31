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
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "gen3/screen_field.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_language.hpp"
#include "shooters_edge/games/rtcw/menu/rtcw_look.hpp"
#include "shooters_edge/games/rtcw/menu/rtcw_look_internal.hpp"
#include "shooters_edge/games/rtcw/menu/rtcw_menu.hpp"
#include "shooters_edge/menu/controls_page.hpp"
#include "shooters_edge/menu/main_menu.hpp"
#include "shooters_edge/menu/modern/modern_menu.hpp"
#include "shooters_edge/menu/page_room.hpp"

namespace shooters_edge::menu {

namespace {

namespace ui = ge::ui;
using ge::gen3::kFieldHigh;
using ge::gen3::kFieldWide;
using ge::gen3::MenuColour;
using ge::gen3::MenuFonts;
using namespace detail::rtcw_look;

constexpr MenuColour kGold{1, 0.75f, 0, 1};             // the focus on every page but the root
constexpr MenuColour kRootFocus{0.9f, 0.85f, 1, 0.8f};  // and on the root
constexpr MenuColour kTabStrip{0.3f, 0.5f, 0.2f, 0.25f};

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
// How far down a longer page its window is, beside the rows (the modern menu's pages).
constexpr float kScrollRight = 10, kScrollWide = 4;
// What a smaller menu shrinks and stands as one block, under the banner: the title, the window and
// the foot.
constexpr ui::Rect kBlock{0, 112, kFieldWide, 358};
constexpr float kBlockMidX = kBlock.x + kBlock.w / 2, kBlockMidY = kBlock.y + kBlock.h / 2;
constexpr float kHintLeft = 110, kHintFoot = 462, kHintPitch = 14;

MenuColour ink(const ui::Item& it, bool focus, const MenuColour& lit = kGold) {
  return it.disabled ? kDim : focus ? lit : kPale;
}

// The rows `items` on one line from `left`, or ending at `right`, as far apart as the room allows.
void root_words(Page& p, const ui::Page& page, std::span<const size_t> items, float left,
                float right, bool ends_right, float size, std::vector<ui::Rect>& boxes) {
  if (items.empty()) return;
  float wide = 0;
  float scale = kWordScale * size, gap = kRootGap;
  for (const size_t i : items) wide += p.width(page.items[i].text, scale, kShadowed);
  const auto gaps = static_cast<float>(items.size() - 1);
  if (gaps > 0) gap = std::clamp((right - left - wide) / gaps, kRootLeastGap, kRootGap);
  if (const float all = wide + gap * gaps; all > right - left) {
    const float by = (right - left) / all;
    scale *= by, gap *= by, wide *= by;
  }
  float x = ends_right ? right - wide - gap * gaps : left;
  for (const size_t i : items) {
    const ui::Item& it = page.items[i];
    const float w = p.width(it.text, scale, kShadowed);
    const bool focus = static_cast<int>(i) == page.focus && it.stop();
    p.words(it.text, x, kRootFoot, scale, ink(it, focus, kRootFocus), kShadowed);
    boxes[i] = {x - 2, kRootFoot - 14, w + 4, 18};
    x += w + gap;
  }
}

// The rows a page shows, but for its headings: the simple menu hides the advanced ones.
std::vector<size_t> shown_words(const ui::Menu& menu, const ui::Page& page) {
  std::vector<size_t> out;
  for (size_t i = 0; i < page.items.size(); ++i)
    if (page.items[i].kind != ui::ItemKind::label && menu.shown(page, i)) out.push_back(i);
  return out;
}

void root_page(Page& p, const ui::Menu& menu, const ui::Page& page, float size,
               std::vector<ui::Rect>& boxes) {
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
  const std::vector<size_t> items = shown_words(menu, page);
  const std::span<const size_t> all = items;
  const size_t half = all.size() / 2;
  root_words(p, page, all.first(half), kRootEdge, kEmblemLeft, false, size, boxes);
  root_words(p, page, all.subspan(half), kEmblemRight, kFieldWide - kRootEdge, true, size, boxes);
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
    boxes[shown[k]] = p.at(box);
    x += box.w + gap;
  }
}

void strip_page(Page& p, const ui::Menu& menu, const ui::Page& page, float size,
                std::vector<ui::Rect>& boxes) {
  banner(p);
  spread_words(p, page, shown_words(menu, page),
               {kStripLeft, kStripTop, kStripRight - kStripLeft, kStripTall}, kStripFoot,
               kWordScale * size, kShadowed, boxes);
}

// A row of the window: its words up to the line the values start at and its value past it, or its
// words alone in the middle of its box. A row held at one value says why in its value's place.
void row(Page& p, const ui::Item& it, const ui::Rect& box, float middle, bool focus, bool modern,
         double seconds) {
  const bool heading = it.kind == ui::ItemKind::label;
  if (!heading) p.fill(box, focus ? kRowLit : kRowBack);
  if (heading && modern && it.id.starts_with("head")) p.fill(box, kTabStrip);
  const MenuColour c = heading || (it.stop() && !focus) ? kPlain : ink(it, focus);
  const float foot = box.y + kRowFoot;
  std::string value = ui::item_value(it, hud::rtcw_say(modern ? "On" : "Yes"),
                                     hud::rtcw_say(modern ? "Off" : "No"));
  const bool typed = it.kind == ui::ItemKind::text;
  if (value.empty() && !typed && it.kind != ui::ItemKind::slider) {
    const std::string text = p.cut(it.text, kRowScale, box.w);
    p.words(text, box.x + (box.w - p.width(text, kRowScale)) / 2, foot, kRowScale, c);
    return;
  }
  const std::string text = p.cut(it.text + ":", kRowScale, middle - box.x);
  p.words(text, middle - p.width(text, kRowScale), foot, kRowScale, c);
  float x = middle + kValueGap;
  if (it.kind == ui::ItemKind::slider && !(it.disabled && !it.why.empty())) {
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

// The focused row's hint on the line `foot`: on one line, or broken between words onto two.
void hint_words(Page& p, const std::string& hint, float foot) {
  const float kWide = (kFieldWide - kRootEdge - kBlockMidX) / p.shrunk() + kBlockMidX - kHintLeft;
  const std::string whole = p.cut(hint, kRowScale, kWide);
  const size_t gap = whole.size() < hint.size() ? hint.rfind(' ', whole.size()) : hint.npos;
  if (gap == hint.npos) {
    p.words(whole, kHintLeft, foot, kRowScale, kPale);
    return;
  }
  p.words(hint.substr(0, gap), kHintLeft, foot - kHintPitch / 2, kRowScale, kPale);
  p.words(p.cut(hint.substr(gap + 1), kRowScale, kWide), kHintLeft, foot + kHintPitch / 2,
          kRowScale, kPale);
}

// The room a page gets whose rows are `needs` field units taller than the window's own. It is taken
// down only: the rows are a column of words, no longer for being more.
PageRoom room_for(float needs, const ui::MenuSize& size, int width, int height) {
  const float full =
      std::min(static_cast<float>(width) / kFieldWide, static_cast<float>(height) / kFieldHigh);
  return page_room(height, full, full * size.clamped(), kBlock.w, kBlock.h, needs, size);
}

void window_page(Page& p, const ui::Menu& menu, const ui::Page& page, const OwnLookFrame& frame,
                 RtcwLookPage& out) {
  const bool modern = menu.page(modern::kSearchPage) != nullptr;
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
    if (!menu.shown(page, i)) continue;
    if (it.kind == ui::ItemKind::back) {
      back = i;
    } else if (it.id.starts_with(kTabPrefix)) {
      tabs.push_back(i);
    } else {
      if (static_cast<int>(i) == page.focus) focus = rows.size();
      rows.push_back(i);
    }
  }
  const float by = frame.size.clamped();
  const PageRoom room =
      room_for((static_cast<float>(rows.size()) - static_cast<float>(kRowsShown)) * kRowPitch,
               frame.size, frame.width, frame.height);
  const auto lifted = [&room](const ui::Rect& r) -> ui::Rect {
    return {r.x, r.y - room.lift, r.w, r.h};
  };
  ui::Rect window = lifted(kWindow);
  window.h += room.down;
  const ui::Rect shot = lifted(kShot);
  const float rows_top = kRowsTop - room.lift;
  p.shrink(by, kBlockMidX, kBlockMidY);
  const size_t fit = kRowsShown + static_cast<size_t>(room.down / kRowPitch);
  const size_t count = std::min(rows.size(), fit);
  const size_t first =
      std::min(focus > count / 2 ? focus - count / 2 : size_t{0}, rows.size() - count);

  p.fill(window, frame.in_level ? kShadeInLevel : kShade);
  p.frame(window, kEdge);
  p.words(page.title, window.x + (window.w - p.width(page.title, kRowScale, kShadowed)) / 2,
          kTitleFoot - room.lift, kRowScale, kPale, kShadowed);
  const ui::Rect strip = lifted(kTabs);
  if (!tabs.empty()) p.fill(strip, kTabStrip);
  const bool shots =
      std::ranges::any_of(page.items, [](const ui::Item& it) { return it.picture != nullptr; });
  if (shots) {
    p.frame(shot, kEdge);
    out.shot_at = p.at({shot.x + 1, shot.y + 1, shot.w - 2, shot.h - 2});
    if (page.focus >= 0 && static_cast<size_t>(page.focus) < page.items.size())
      out.shot = page.items[static_cast<size_t>(page.focus)].picture;
  }
  spread_words(p, page, tabs, strip, strip.y + (kTabFoot - kTabs.y), kRowScale, 0, boxes);
  for (size_t k = first; k < first + count; ++k) {
    const size_t i = rows[k];
    const ui::Rect box{shots ? kSavesLeft : kRowsLeft,
                       rows_top + static_cast<float>(k - first) * kRowPitch,
                       shots ? kSavesWide : kRowsWide, kRowTall};
    row(p, page.items[i], box, kRowsMiddle,
        static_cast<int>(i) == page.focus && page.items[i].stop(), modern, frame.t);
    boxes[i] = p.at(box);
  }
  if (modern && count < rows.size()) {
    const float tall = static_cast<float>(fit) * kRowPitch - (kRowPitch - kRowTall);
    const float all = static_cast<float>(rows.size()), x = window.x + window.w - kScrollRight;
    p.fill({x, rows_top, kScrollWide, tall}, kRowBack);
    p.fill({x, rows_top + tall * static_cast<float>(first) / all, kScrollWide,
            tall * static_cast<float>(count) / all},
           kEdge);
  }
  const float lower = room.down - room.lift;
  if (back < page.items.size()) {
    const ui::Item& it = page.items[back];
    const ui::Rect at{kBackPlace.x, kBackPlace.y + lower, kBackPlace.w, kBackPlace.h};
    p.words(it.text, at.x + 6, at.y + 12, kWordScale, ink(it, static_cast<int>(back) == page.focus),
            kShadowed);
    boxes[back] = p.at(at);
  }
  if (page.focus >= 0 && static_cast<size_t>(page.focus) < page.items.size())
    hint_words(p, page.items[static_cast<size_t>(page.focus)].hint, kHintFoot + lower);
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
    const bool key = is_controls_page(page.id) && it.id.size() > 1 && it.id[0] == 'c' &&
                     it.id[1] >= '0' && it.id[1] <= '9';
    it.text = label(it.text);
    it.hint = hud::rtcw_say(it.hint);
    for (std::string& choice : it.choices) choice = key ? keys_label(choice) : label(choice);
  }
  return page;
}

}  // namespace

ui::Rect rtcw_window_box(const ui::Rect& box, const OwnLookFrame& frame) {
  const PageRoom room = room_for(0, frame.size, frame.width, frame.height);
  const float by = frame.size.clamped();
  return {kBlockMidX + (box.x - kBlockMidX) * by,
          kBlockMidY + (box.y - room.lift - kBlockMidY) * by, box.w * by, box.h * by};
}

RtcwLookPage rtcw_look_page(const ui::Menu& menu, const MenuFonts& fonts,
                            const OwnLookFrame& frame) {
  RtcwLookPage out;
  std::optional<ui::Page> said;
  if (hud::rtcw_language() != hud::kRtcwEnglish) said = told(menu.top());
  const ui::Page& page = said ? *said : menu.top();
  out.items.assign(page.items.size(), {});
  Page p(fonts, out.pieces);
  if (frame.level_page)
    strip_page(p, menu, page, frame.size.clamped(), out.items);
  else if (page.title.empty())
    root_page(p, menu, page, frame.size.clamped(), out.items);
  else
    window_page(p, menu, page, frame, out);
  return out;
}

}  // namespace shooters_edge::menu
