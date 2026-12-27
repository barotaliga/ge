// Return to Castle Wolfenstein's letters for the pages over the whole window (rtcw_sheet.hpp).
//
// ge:summary Writes a whole-window page's words in Return to Castle Wolfenstein's menu letters
// ge:keywords rtcw menu full-screen letters kit cells runs figures backdrop corner words
// ge:skill ui gen3
// ge:test tests/rtcw_look_servers_test.cpp
#include "shooters_edge/rtcw/menu/rtcw_sheet.hpp"

#include <algorithm>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "shooters_edge/classic/glyph_caption.hpp"
#include "shooters_edge/rtcw/hud/rtcw_language.hpp"
#include "shooters_edge/rtcw/menu/rtcw_look_internal.hpp"

namespace shooters_edge::menu {

namespace {

using namespace detail::rtcw_look;

constexpr float kLeastWide = 380, kLeastHigh = 480;  // the window in units, at least
constexpr float kTitleScale = 0.3f, kTitleTall = 14;
constexpr float kLetterTall = 11, kLetterFoot = 9;
constexpr float kMargin = 12, kOuterWide = 64, kInnerWide = 100, kFootTall = 18;
constexpr MenuColour kLabel{0.75f, 0.75f, 0.75f, 0.9f};

// What a letter takes, a little more than the mean so that most words fit their cells.
float cell_of(const MenuFonts& fonts) {
  constexpr std::string_view kAll = "abcdefghijklmnopqrstuvwxyz ABCDEFGHI 0123456789";
  return std::max(1.0f, 1.04f * static_cast<float>(fonts.width(kAll, kRowScale)) /
                            static_cast<float>(kAll.size()));
}

bool figure(std::string_view run) {
  return std::ranges::all_of(
      run, [](char c) { return (c >= '0' && c <= '9') || c == '/' || c == '-' || c == '.'; });
}

struct Run {
  size_t at = 0, n = 0;
};

// The runs of words two spaces or more stand between.
std::vector<Run> runs_of(std::string_view s) {
  std::vector<Run> out;
  for (size_t i = 0; i < s.size();) {
    if (s[i] == ' ') {
      ++i;
      continue;
    }
    size_t end = std::min(s.find("  ", i), s.size());
    while (end > i && s[end - 1] == ' ') --end;
    out.push_back({i, end - i});
    i = end;
  }
  return out;
}

std::vector<MenuPiece> laid(const MenuFonts& fonts, const auto& draw) {
  std::vector<MenuPiece> out;
  Page pen(fonts, out);
  draw(pen);
  return out;
}

void hand_over(std::vector<MenuPiece> pieces, const RtcwPut& put) {
  for (MenuPiece& p : pieces) put(std::move(p));
}

}  // namespace

float rtcw_sheet_scale(const OwnLookFrame& frame) {
  return std::min(static_cast<float>(std::max(frame.width, 1)) / kLeastWide,
                  static_cast<float>(std::max(frame.height, 1)) / kLeastHigh);
}

void rtcw_backdrop(const RtcwPut& put, const OwnLookFrame& frame) {
  const float s = rtcw_sheet_scale(frame);
  const float wide = static_cast<float>(frame.width) / s;
  const float high = static_cast<float>(frame.height) / s;
  static const MenuFonts kNone;
  hand_over(laid(kNone, [&](Page& pen) { whole_backdrop(pen, wide, high, frame.in_level); }), put);
}

LetterKit rtcw_letters(const MenuFonts& fonts, const OwnLookFrame& frame, const RtcwPut& put) {
  const float s = rtcw_sheet_scale(frame), cell = cell_of(fonts);
  LetterKit k;
  k.w = cell * s, k.h = kLetterTall * s, k.pitch = kRowTall * s, k.title_h = kTitleTall * s;
  k.foot_side = (kMargin + kOuterWide + kInnerWide) * s, k.foot_h = (kFootTall + 6) * s;
  k.centred = true;
  k.caret = "_";
  k.plain = [](std::string_view text) {
    std::string out;
    for (const char c : ge::classic::plain_text(text))
      if (static_cast<unsigned char>(c) >= ' ') out += c;
    return out;
  };
  k.text = [&fonts, put, s, cell](std::string_view text, float x, float y, LetterInk ink) {
    const MenuColour& colour = ink == LetterInk::label   ? kLabel
                               : ink == LetterInk::lit   ? kYellow
                               : ink == LetterInk::value ? kPlain
                                                         : kDim;
    hand_over(laid(fonts,
                   [&](Page& pen) {
                     const bool label = text.ends_with(": ");  // it stands against its value
                     for (const Run& run : runs_of(text)) {
                       const std::string_view words = text.substr(run.at, run.n);
                       const float room = cell * static_cast<float>(run.n);
                       float scale = kRowScale;
                       float across = pen.width(words, scale);
                       if (across > room) {
                         scale *= room / across;
                         across = room;
                       }
                       const float from = x / s + cell * static_cast<float>(run.at) +
                                          (figure(words) || label ? room - across : 0);
                       pen.words(std::string(words), from, y / s + kLetterFoot, scale, colour);
                     }
                   }),
              put);
  };
  k.title = [&fonts, put, s](std::string_view text, float x, float y) {
    hand_over(laid(fonts,
                   [&](Page& pen) {
                     pen.words(hud::rtcw_say(text), x / s, y / s + kTitleTall - 2, kTitleScale,
                               kPlain, kShadowed);
                   }),
              put);
  };
  k.mark = [&fonts, put, s](const ui::Rect& row, float) {
    hand_over(
        laid(fonts,
             [&](Page& pen) { pen.fill({row.x / s, row.y / s, row.w / s, row.h / s}, kChosen); }),
        put);
  };
  return k;
}

ui::Rect rtcw_foot_word(const MenuFonts& fonts, const OwnLookFrame& frame, const RtcwPut& put,
                        std::string_view word, RtcwFoot place, bool lit) {
  const float s = rtcw_sheet_scale(frame);
  const float wide = static_cast<float>(frame.width) / s;
  const float high = static_cast<float>(frame.height) / s;
  const bool right = place == RtcwFoot::right || place == RtcwFoot::right_inner;
  const bool inner = place == RtcwFoot::left_inner || place == RtcwFoot::right_inner;
  ui::Rect box{kMargin + (inner ? kOuterWide : 0), high - kFootTall - 6,
               inner ? kInnerWide : kOuterWide, kFootTall};
  if (right) box.x = wide - box.x - box.w;
  hand_over(laid(fonts,
                 [&](Page& pen) {
                   const std::string said = hud::rtcw_say(word);
                   const float across = pen.width(said, kWordScale, kShadowed);
                   pen.words(said, right ? box.x + box.w - across : box.x, box.y + 12, kWordScale,
                             lit ? kPale : kDim, kShadowed);
                 }),
            put);
  return {box.x * s, box.y * s, box.w * s, box.h * s};
}

}  // namespace shooters_edge::menu
