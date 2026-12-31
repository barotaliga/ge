// PLAYER SETTINGS in Quake III Arena's own layout (q3_look.hpp): NAME, HANDICAP and EFFECTS in the
// game's proportional letters down the middle, each value under its label (the name typed in the
// small letters, the handicap in the proportional ones, the effects' colour bar with its marker),
// our own figure and skin rows small under them, the player's name large along the bottom, BACK
// and the MODEL picture (to PLAYER MODEL) in the corners. The figure stands right (the menu draws
// it in `figure_own`'s box).
//
// ge:summary Quake III Arena's PLAYER SETTINGS laid out and drawn as the game's own
// ge:keywords q3-menu player-settings setup name handicap effects rail-colour model-button
// ge:keywords layout draw
// ge:skill ui
// ge:test tests/shooters_edge_q3_look_test.cpp
#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <string>
#include <vector>

#include "shooters_edge/games/q3/menu/q3_look.hpp"

namespace shooters_edge::menu {

namespace ui = ge::ui;

namespace {

constexpr float kScreenW = 640;
constexpr float kSmallW = kQ3SmallW, kSmallH = kQ3SmallH;
constexpr float kButtonW = 128, kButtonH = 64, kButtonsY = 480 - kButtonH;
// The three settings: labels from x 192, each three proportional lines below the last; a value
// one line under its label and 64 right.
constexpr float kLabelsX = 192, kLabelsTop = 144, kProp = 27, kLabelsStep = 3 * kProp;
constexpr float kSize = 0.75f;  // the labels' proportional letters, three quarters
constexpr float kValueX = kLabelsX + 64;
constexpr int kNameFit = 15;  // the name's letters shown
// EFFECTS: the bar of colours and the marker over the picked one, 16 a colour.
constexpr float kBarW = 128, kBarH = 8, kMarkW = 16, kMarkH = 12;
constexpr std::array<std::string_view, 7> kMarks = {"fx_red",  "fx_yel",  "fx_grn",  "fx_teal",
                                                    "fx_blue", "fx_cyan", "fx_white"};
// Our own rows (the figure, its skin, anything else) small under EFFECTS, as many as fit.
constexpr float kMoreTop = kLabelsTop + 3 * kLabelsStep - kProp / 2, kMoreStep = 18;
constexpr float kMoreFloor = 420;
constexpr float kNameY = 440;  // the player's name along the bottom

constexpr ui::Color kOrange = ui::hex(0xff6e00), kYellow = ui::hex(0xffff00);
constexpr ui::Color kGrey = ui::hex(0x808080), kWhite = ui::hex(0xffffff);

ui::Color dim(ui::Color c, float alpha) { return {c.r, c.g, c.b, alpha}; }
float wide(std::string_view s) { return kSmallW * static_cast<float>(s.size()); }

// The name as the others read it: colour codes and unprintable letters left out.
std::string plain(std::string_view s) {
  std::string out;
  for (size_t i = 0; i < s.size(); ++i) {
    if (s[i] == '^' && i + 1 < s.size()) {
      ++i;
      continue;
    }
    if (std::isprint(static_cast<unsigned char>(s[i])) != 0) out += s[i];
  }
  return out;
}

std::string capitals(std::string_view s) {
  std::string out(s);
  for (char& c : out) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  return out;
}

enum class Spot : uint8_t { none, back, model, setting, more };

struct Placed {
  Spot spot = Spot::none;
  float y = 0;
};

// Where each of the page's items stands (above): NAME, HANDICAP and EFFECTS by their ids, PLAYER
// MODEL the corner's picture, the rest small rows under them.
std::vector<Placed> places(const ui::Page& page) {
  std::vector<Placed> out(page.items.size());
  float more = kMoreTop;
  for (size_t i = 0; i < page.items.size(); ++i) {
    const ui::Item& it = page.items[i];
    if (it.kind == ui::ItemKind::back) {
      out[i] = {Spot::back, kButtonsY};
    } else if (it.id == "playermodel") {
      out[i] = {Spot::model, kButtonsY};
    } else if (it.id == "name") {
      out[i] = {Spot::setting, kLabelsTop};
    } else if (it.id == "handicap") {
      out[i] = {Spot::setting, kLabelsTop + kLabelsStep};
    } else if (it.id == "color1") {
      out[i] = {Spot::setting, kLabelsTop + 2 * kLabelsStep};
    } else if (it.kind != ui::ItemKind::label && more + kSmallH <= kMoreFloor) {
      out[i] = {Spot::more, more};
      more += kMoreStep;
    }
  }
  return out;
}

std::string value_of(const ui::Item& it) { return ui::item_value(it, "on", "off"); }

}  // namespace

void layout_q3_player(const ui::Page& page, const Q3MenuArt& art, Q3Layout& l) {
  l.kind = Q3Layout::Kind::rows;
  l.player_settings = true;
  const auto at = [&l](float x, float y, float w, float h) {
    return ui::Rect{l.x + x * l.scale, l.y + y * l.scale, w * l.scale, h * l.scale};
  };
  const std::vector<Placed> placed = places(page);
  for (size_t i = 0; i < page.items.size(); ++i) {
    const ui::Item& it = page.items[i];
    const Placed& p = placed[i];
    switch (p.spot) {
      case Spot::none:
        break;
      case Spot::back:
        l.back = static_cast<int>(i);
        l.items[i] = at(0, p.y, kButtonW, kButtonH);
        break;
      case Spot::model:
        l.items[i] = at(kScreenW - kButtonW, p.y, kButtonW, kButtonH);
        break;
      case Spot::setting: {  // the label and the value under it, one box
        const float label = std::max(art.words.width(it.text) * kSize, kSmallW * 4);
        const float right =
            std::max(kLabelsX + label, kValueX + (it.id == "color1" ? kBarW : wide(value_of(it))));
        l.items[i] = at(kLabelsX, p.y, right - kLabelsX, 2 * kProp);
        break;
      }
      case Spot::more:
        l.items[i] = at(kLabelsX, p.y, kValueX - kLabelsX + wide(value_of(it)), kSmallH);
        break;
    }
  }
}

void draw_q3_player(const Q3Pen& pen, const ui::Page& page, const Q3MenuArt& art, float pulse,
                    bool blink) {
  const std::vector<Placed> placed = places(page);
  const ui::Color lit = dim(kYellow, 0.75f + 0.25f * pulse);
  for (size_t i = 0; i < page.items.size(); ++i) {
    const ui::Item& it = page.items[i];
    const Placed& p = placed[i];
    const bool focus = static_cast<int>(i) == page.focus && it.stop();
    const ui::Color ink = it.disabled ? kGrey : focus ? lit : kOrange;
    const std::string value = value_of(it);
    switch (p.spot) {
      case Spot::none:
      case Spot::back:  // the look's own corner
        break;
      case Spot::model:
        pen.picture(art.find("model_0"), {kScreenW - kButtonW, p.y, kButtonW, kButtonH},
                    it.disabled ? kGrey : kWhite);
        if (focus && !it.disabled)
          pen.picture(art.find("model_1"), {kScreenW - kButtonW, p.y, kButtonW, kButtonH},
                      dim(kWhite, pulse));
        break;
      case Spot::setting: {
        if (art.words.spells(it.text))
          pen.words(art.words, it.text, kLabelsX, p.y, kSize, ink);
        else
          pen.small(art.small, it.text, kLabelsX, p.y, ink);
        const float vy = p.y + kProp;
        if (it.id == "name") {  // the name typed in the small letters, white
          const std::string typed = focus ? it.entry.empty() ? value : it.entry : plain(value);
          std::string_view shown = typed;
          if (const auto fit = size_t(kNameFit); shown.size() > fit)  // its end while typed in
            shown = focus ? shown.substr(shown.size() - fit) : shown.substr(0, fit);
          pen.small(art.small, shown, kValueX, vy, kWhite);
          if (focus && blink) pen.sign(art.small, 10, kValueX + wide(shown), vy, kWhite);
        } else if (it.id == "color1") {  // the bar, the marker over the picked colour
          pen.picture(art.find("fx_base"), {kValueX, vy + 8, kBarW, kBarH});
          const size_t c = static_cast<size_t>(std::clamp(it.choice, 0, int(kMarks.size()) - 1));
          pen.picture(art.find(kMarks[c]),
                      {kValueX + static_cast<float>(c) * kMarkW + 8, vy + 6, kMarkW, kMarkH});
        } else if (art.words.spells(value)) {
          pen.words(art.words, value, kValueX, vy, kSize, ink);
        } else {
          pen.small(art.small, value, kValueX, vy, ink);
        }
        break;
      }
      case Spot::more:
        pen.small(art.small, it.text, kLabelsX, p.y, ink);
        pen.small(art.small, value, kValueX, p.y, focus ? lit : kWhite);
        if (focus && blink) pen.sign(art.small, 13, kLabelsX - 2 * kSmallW, p.y, ink);
        break;
    }
  }
  // The player's name large along the bottom, as the others will read it.
  if (const ui::Item* name = page.find("name")) {
    std::string big = capitals(plain(value_of(*name)));
    if (!art.words.spells(big)) big = capitals(plain(big));
    const float w = art.words.width(big);
    const float size = std::min(1.0f, (kScreenW - 2 * kButtonW) / std::max(1.0f, w));
    if (art.words.ready() && art.words.spells(big))
      pen.words(art.words, big, kScreenW / 2 - w * size / 2, kNameY, size, kOrange);
    else
      pen.small(art.small, big, kScreenW / 2 - wide(big) / 2, kNameY, kOrange);
  }
}

}  // namespace shooters_edge::menu
