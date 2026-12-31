// GAME SERVER's first step in Quake III Arena's own layout (q3_look.hpp): the maps four at a time
// between the frames, the game type under them, the arrows between the fours, the picked map's
// name large, BACK and NEXT along the bottom.
//
// ge:summary Quake III Arena's first GAME SERVER step laid out and drawn as the game's own
// ge:keywords q3-menu game-server host skirmish create maps pictures game-type arrows next layout
// ge:keywords draw
// ge:skill ui
// ge:test tests/shooters_edge_q3_menu_test.cpp
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <string>

#include "shooters_edge/games/q3/menu/q3_look.hpp"

namespace shooters_edge::menu {

namespace ui = ge::ui;

namespace {

constexpr float kScreenW = 640, kMiddle = kScreenW / 2;
constexpr float kSmallW = 8, kSmallH = 16;
constexpr float kShotW = 128, kShotH = 96, kUnder = 28;  // a picture and the black under it
constexpr float kShotStep = kShotW + 8;                  // two across, two down, this far apart
constexpr float kShotsLeft = kMiddle - kShotStep + 4, kShotsTop = 96;
constexpr float kTypeX = kMiddle - 3 * kSmallW, kTypeY = kShotsTop + 2 * kShotStep;
constexpr float kArrowsW = 2 * kSmallW * 8, kArrowsH = 2 * kSmallH;
constexpr float kArrowsX = kMiddle - kArrowsW / 2 + 4, kArrowsY = kTypeY + kArrowsH;
constexpr float kNameY = kArrowsY + 40;
constexpr float kButtonW = 128, kButtonH = 64, kButtonsY = 480 - kButtonH;

constexpr ui::Color kOrange = ui::hex(0xff6e00), kYellow = ui::hex(0xffff00);
constexpr ui::Color kGrey = ui::hex(0x808080), kWhite = ui::hex(0xffffff);
constexpr ui::Color kBlack = ui::hex(0x000000);

ui::Color pulsed(float alpha) { return {1, 1, 1, alpha}; }

ui::Rect shot_box(int k) {
  return {kShotsLeft + static_cast<float>(k % 2) * kShotStep,
          kShotsTop + static_cast<float>(k / 2) * kShotStep, kShotW, kShotH + kUnder};
}

std::string capitals(std::string_view s) {
  std::string out(s);
  for (char& c : out) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  return out;
}

// A game type in the game's own case: each word's first letter a capital ("Free For All").
std::string words_case(std::string_view s) {
  std::string out(s);
  bool first = true;
  for (char& c : out) {
    const auto u = static_cast<unsigned char>(c);
    c = static_cast<char>(first ? std::toupper(u) : std::tolower(u));
    first = c == ' ';
  }
  return out;
}

constexpr std::string_view kTypeLabel = "Game Type:";

std::string type_value(const ui::Item& it) {
  return it.choices.empty()
             ? std::string()
             : words_case(it.choices[static_cast<size_t>(it.choice) % it.choices.size()]);
}

}  // namespace

void layout_q3_host_maps(const ui::Page& page, Q3Layout& l) {
  l.kind = Q3Layout::Kind::rows;
  l.host_maps = true;
  const auto at = [&l](float x, float y, float w, float h) {
    return ui::Rect{l.x + x * l.scale, l.y + y * l.scale, w * l.scale, h * l.scale};
  };
  for (size_t i = 0; i < page.items.size(); ++i) {
    const ui::Item& it = page.items[i];
    if (it.kind == ui::ItemKind::back) {
      l.back = static_cast<int>(i);
      l.items[i] = at(0, kButtonsY, kButtonW, kButtonH);
    } else if (it.id.starts_with("pic") && !it.text.empty()) {
      const ui::Rect b = shot_box(std::atoi(it.id.c_str() + 3) - 1);
      l.items[i] = at(b.x, b.y, b.w, b.h);
    } else if (it.id == "prev" && !it.disabled) {
      l.items[i] = at(kArrowsX, kArrowsY, kArrowsW / 2, kArrowsH);
    } else if (it.id == "next" && !it.disabled) {
      l.items[i] = at(kArrowsX + kArrowsW / 2 - 3, kArrowsY, kArrowsW / 2, kArrowsH);
    } else if (it.id == "go") {
      l.items[i] = at(kScreenW - kButtonW, kButtonsY, kButtonW, kButtonH);
    } else if (it.id == "gametype") {
      const float left = kTypeX - kSmallW - kSmallW * static_cast<float>(kTypeLabel.size());
      const float right = kTypeX + kSmallW + kSmallW * static_cast<float>(type_value(it).size());
      l.items[i] = at(left, kTypeY, right - left, kSmallH);
    }
  }
}

void draw_q3_host_maps(const Q3Pen& pen, const ui::Page& page, const Q3MenuArt& art, float pulse) {
  const Q3HostMapsShown& shown = q3_host_maps_shown();
  const auto focused = [&page](const ui::Item& it) {
    return page.focus >= 0 && static_cast<size_t>(page.focus) < page.items.size() &&
           &page.items[static_cast<size_t>(page.focus)] == &it && it.stop();
  };

  // The maps: each picture over its name on black; the picked one framed, a focused one ringed.
  for (int k = 0; k < 4; ++k) {
    const ui::Item* it = page.find("pic" + std::to_string(k + 1));
    if (it == nullptr || it->text.empty()) continue;
    const ui::Rect b = shot_box(k);
    const ui::Image* shot = art.shot(it->text);
    pen.picture(shot != nullptr ? shot : art.find("unknownmap"), {b.x, b.y, kShotW, kShotH});
    pen.dl.rect(pen.at(b.x, b.y + kShotH, kShotW, kUnder), kBlack);
    const std::string name = capitals(it->text).substr(0, 16);
    pen.small(art.small, name, b.x + (kShotW - kSmallW * static_cast<float>(name.size())) / 2,
              b.y + kShotH + 4, kOrange);
    if (shown.first + k == shown.picked) pen.picture(art.find("maps_selected"), b);
    if (focused(*it))
      pen.picture(art.find("maps_select"), {b.x - 30, b.y - 32, 2 * kShotW, 2 * kShotW - 8},
                  pulsed(0.5f + 0.5f * pulse));
  }

  // The game type, its words right of the label, yellow while focused.
  if (const ui::Item* type = page.find("gametype")) {
    const ui::Color ink = focused(*type) ? kYellow : kOrange;
    pen.small(art.small, kTypeLabel,
              kTypeX - kSmallW - kSmallW * static_cast<float>(kTypeLabel.size()), kTypeY, ink);
    pen.small(art.small, type_value(*type), kTypeX + kSmallW, kTypeY, ink);
  }

  // The arrows between the fours, the half pressed lit.
  pen.picture(art.find("gs_arrows_0"), {kArrowsX, kArrowsY, kArrowsW, kArrowsH});
  for (const char* id : {"prev", "next"}) {
    const ui::Item* it = page.find(id);
    if (it == nullptr || it->disabled || !focused(*it)) continue;
    const bool right = std::string_view(id) == "next";
    pen.picture(art.find(right ? "gs_arrows_r" : "gs_arrows_l"),
                {kArrowsX + (right ? kArrowsW / 2 - 3 : 0), kArrowsY, kArrowsW / 2, kArrowsH},
                pulsed(pulse));
  }

  // The picked map's name, large.
  if (shown.picked >= 0 && static_cast<size_t>(shown.picked) < shown.maps.size()) {
    const std::string name = capitals(shown.maps[static_cast<size_t>(shown.picked)]);
    pen.words(art.words, name, kMiddle - art.words.width(name) / 2, kNameY, 1, kOrange);
  }

  // BACK and NEXT.
  for (const ui::Item& it : page.items) {
    const bool back = it.kind == ui::ItemKind::back;
    if (!back && it.id != "go") continue;
    const ui::Rect to{back ? 0 : kScreenW - kButtonW, kButtonsY, kButtonW, kButtonH};
    const std::string base = back ? "back" : "next";
    pen.picture(art.find(base + "_0"), to, it.disabled ? kGrey : kWhite);
    if (focused(it) && !it.disabled) pen.picture(art.find(base + "_1"), to, pulsed(pulse));
  }
}

}  // namespace shooters_edge::menu
