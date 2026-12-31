// CHOOSE LEVEL in Quake III Arena's own layout (q3_look.hpp): the tier's arena pictures between
// the arrows, the picked arena's long name and bots, the player with the medals round the head,
// and the round buttons along the bottom.
//
// ge:summary Quake III Arena's CHOOSE LEVEL page laid out and drawn as the game's own
// ge:keywords q3-menu choose-level single-player tier arena pictures arrows medals opponents
// ge:keywords access-denied reset skirmish fight layout draw
// ge:skill ui
// ge:test tests/shooters_edge_q3_look_test.cpp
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
constexpr float kShotW = 128, kShotH = 96, kNameH = 18;  // a picture and the black under its name
constexpr float kShotsTop = 64, kShotGap = 12;
constexpr float kArrowW = 16, kArrowH = kShotH + kNameH, kArrowSide = 18;
// The four pictures of a tier, a gap apart, centred between the arrows; a lone one in the middle.
constexpr float kShotsLeft = kMiddle - 2 * kShotW - 1.5f * kShotGap;
constexpr float kTitleY = kShotsTop + kShotH + kNameH + 14;  // the arena's long name
constexpr float kFoesY = kTitleY + 24, kFoeSize = 64, kFoeStep = kFoeSize + 26;
constexpr int kFoesRoom = 7;                                          // bots the line has room for
constexpr float kPlayerNameY = kFoesY + kFoeSize + kSmallH + kNameH;  // over the head
constexpr float kHead = 64, kHeadY = kPlayerNameY + 26;
constexpr float kMedal = 48, kMedalStep = kMedal + 16;
constexpr float kButtonW = 128, kButtonH = 64, kButtonsY = 480 - kButtonH;
constexpr float kWordsSmall = 0.75f;  // the game's small proportional
constexpr int kSkills = 5;
constexpr const char* kMedals[] = {"medal_accuracy", "medal_impressive", "medal_excellent",
                                   "medal_gauntlet", "medal_frags",      "medal_victory"};

constexpr ui::Color kRed = ui::hex(0xff0000), kOrange = ui::hex(0xff6e00);
constexpr ui::Color kYellow = ui::hex(0xffff00), kGrey = ui::hex(0x808080);
constexpr ui::Color kWhite = ui::hex(0xffffff), kBlack = ui::hex(0x000000);

ui::Color pulsed(float pulse) { return {1, 1, 1, pulse}; }

// The round buttons along the bottom: BACK in the corner, RESET and SKIRMISH between, FIGHT in the
// other corner; the picture's name and its place by item.
struct Button {
  const char* id;
  const char* picture;
  float x;
};
constexpr Button kButtons[] = {{"reset", "reset", kMiddle - kButtonW - 22},
                               {"skirmish", "skirmish", kMiddle + 22},
                               {"fight", "fight", kScreenW - kButtonW}};

// Where the k-th of a tier's `count` pictures stands.
float shot_x(int k, int count) {
  if (count <= 1) return kMiddle - kShotW / 2;
  return kShotsLeft + static_cast<float>(k) * (kShotW + kShotGap);
}

int shots_in(const ui::Page& page) {
  int n = 0;
  for (int k = 1; k <= 4; ++k)
    if (const ui::Item* it = page.find("arena" + std::to_string(k)); it && !it->text.empty()) ++n;
  return n;
}

// A medal's place round the player's head: the first right of it, the next left, outwards.
float medal_x(int i) {
  const float right = kMiddle + kHead / 2 + 16, left = kMiddle - kHead / 2 - 16 - kMedal;
  return i % 2 == 0 ? right + static_cast<float>(i / 2) * kMedalStep
                    : left - static_cast<float>(i / 2) * kMedalStep;
}

std::string tier_words(int set) { return "TIER " + std::to_string(set + 1); }

}  // namespace

void layout_q3_levels(const ui::Page& page, Q3Layout& l) {
  l.kind = Q3Layout::Kind::rows;
  l.levels = true;
  const auto at = [&l](float x, float y, float w, float h) {
    return ui::Rect{l.x + x * l.scale, l.y + y * l.scale, w * l.scale, h * l.scale};
  };
  const int count = shots_in(page);
  for (size_t i = 0; i < page.items.size(); ++i) {
    const ui::Item& it = page.items[i];
    if (static_cast<int>(i) == l.back || it.kind == ui::ItemKind::back) {
      l.items[i] = at(0, kButtonsY, kButtonW, kButtonH);
    } else if ((it.id == "prev" || it.id == "next") && it.disabled) {
      continue;  // no tier beside: the arrow is not there
    } else if (it.id == "prev") {
      l.items[i] = at(kArrowSide, kShotsTop, kArrowW, kArrowH);
    } else if (it.id == "next") {
      l.items[i] = at(kScreenW - kArrowSide - kArrowW, kShotsTop, kArrowW, kArrowH);
    } else if (it.id.starts_with("arena") && !it.text.empty()) {
      const int k = std::atoi(it.id.c_str() + 5) - 1;
      l.items[i] = at(shot_x(k, count), kShotsTop, kShotW, kShotH + kNameH);
    } else if (it.id == "player") {
      l.player = static_cast<int>(i);
      l.items[i] = at(kMiddle - kHead / 2, kHeadY, kHead, kHead);
    } else {
      for (const Button& b : kButtons)
        if (it.id == b.id) l.items[i] = at(b.x, kButtonsY, kButtonW, kButtonH);
    }
  }
}

void draw_q3_levels(const Q3Pen& pen, const ui::Page& page, const Q3MenuArt& art, float pulse) {
  const Q3LevelsShown& shown = q3_levels_shown();
  const auto focused = [&page](const ui::Item& it) {
    return page.focus >= 0 && static_cast<size_t>(page.focus) < page.items.size() &&
           &page.items[static_cast<size_t>(page.focus)] == &it && it.stop();
  };
  const auto proportional = [&](std::string_view text, float y, float size, ui::Color c) {
    pen.words(art.words, text, kMiddle - art.words.width(text) * size / 2, y, size, c);
  };

  // The tier at the top left, the arrows at the sides (the right one the left one turned round).
  pen.words(art.words, tier_words(shown.set), kArrowSide, 38, kWordsSmall, kOrange);
  for (const char* id : {"prev", "next"}) {
    const ui::Item* it = page.find(id);
    if (it == nullptr || it->disabled) continue;
    const bool right = std::string_view(id) == "next";
    const ui::Rect to{right ? kScreenW - kArrowSide - kArrowW : kArrowSide, kShotsTop, kArrowW,
                      kArrowH};
    const std::string name =
        std::string(focused(*it) ? "narrow_1" : "narrow_0") + (right ? "_r" : "");
    pen.picture(art.find(name), to);
  }

  // The player: the name over the head, the medals round it, each with its count under it.
  {
    const ui::Item* player = page.find("player");
    if (player != nullptr) proportional(player->text, kPlayerNameY, kWordsSmall, kOrange);
    const ui::Rect head{kMiddle - kHead / 2, kHeadY, kHead, kHead};
    if (const ui::Image* pic = art.loose(shown.player_head))
      pen.picture(pic, head,
                  player != nullptr && focused(*player) ? pulsed(0.6f + 0.4f * pulse) : kWhite);
    int i = 0;
    for (size_t m = 0; m < shown.medals.size(); ++m) {
      if (shown.medals[m] <= 0) continue;
      const float x = medal_x(i++);
      pen.picture(art.find(kMedals[m]), {x, kHeadY, kMedal, kMedal});
      const std::string count = q3_medal_count(shown.medals[m]);
      pen.small(art.small, count, x + (kMedal - kSmallW * static_cast<float>(count.size())) / 2,
                kHeadY + kMedal, kYellow);
    }
  }

  // The round buttons.
  for (const ui::Item& it : page.items) {
    if (it.kind != ui::ItemKind::back) continue;
    pen.picture(art.find("back_0"), {0, kButtonsY, kButtonW, kButtonH});
    if (focused(it))
      pen.picture(art.find("back_1"), {0, kButtonsY, kButtonW, kButtonH}, pulsed(pulse));
  }
  for (const Button& b : kButtons) {
    const ui::Item* it = page.find(b.id);
    if (it == nullptr) continue;
    const ui::Rect to{b.x, kButtonsY, kButtonW, kButtonH};
    pen.picture(art.find(std::string(b.picture) + "_0"), to, it->disabled ? kGrey : kWhite);
    if (focused(*it) && !it->disabled)
      pen.picture(art.find(std::string(b.picture) + "_1"), to, pulsed(pulse));
  }

  if (shown.shut) {
    proportional("ACCESS DENIED", 216, 1, kRed);
    return;
  }

  // The tier's pictures, each over its name on black; a won arena's mark; the picked one framed
  // (pulsing while focused), a focused other one ringed.
  const int count = shots_in(page);
  for (int k = 0; k < 4; ++k) {
    const ui::Item* it = page.find("arena" + std::to_string(k + 1));
    if (it == nullptr || it->text.empty()) continue;
    const float x = shot_x(k, count);
    const ui::Image* shot = art.shot(it->text);
    pen.picture(shot != nullptr ? shot : art.find("unknownmap"), {x, kShotsTop, kShotW, kShotH});
    pen.dl.rect(pen.at(x, kShotsTop + kShotH, kShotW, kNameH), kBlack);
    std::string name = it->text;
    for (char& c : name) c = (c >= 'a' && c <= 'z') ? static_cast<char>(c - 'a' + 'A') : c;
    pen.small(art.small, name, x + (kShotW - kSmallW * static_cast<float>(name.size())) / 2,
              kShotsTop + kShotH + 1, kOrange);
    if (static_cast<size_t>(k) < shown.won_at.size() && shown.won_at[size_t(k)] >= 1 &&
        shown.won_at[size_t(k)] <= kSkills)
      pen.picture(art.find("level_complete" + std::to_string(shown.won_at[size_t(k)])),
                  {x, kShotsTop, kShotW, kShotH});
    const ui::Item* map = page.find("map");
    const bool picked = map != nullptr && map->choice == k;
    if (picked) {
      pen.picture(art.find("maps_selected"),
                  {x - 1, kShotsTop - 1, kShotW + 2, kShotH + kNameH + 2},
                  focused(*it) ? pulsed(0.5f + 0.5f * pulse) : kWhite);
    } else if (focused(*it)) {
      pen.picture(art.find("maps_select"), {x - 31, kShotsTop - 30, 256, 229},
                  pulsed(0.5f + 0.5f * pulse));
    }
  }

  // The picked arena's map and long name, then its bots by head, each name under its head.
  proportional(shown.title, kTitleY, kWordsSmall, kOrange);
  const int foes = static_cast<int>(shown.opponents.size());
  float x = kArrowSide + static_cast<float>(kFoesRoom - foes) * kFoeStep / 2;
  for (const auto& [head, name] : shown.opponents) {
    if (const ui::Image* pic = art.loose(head)) {
      pen.picture(pic, {x, kFoesY, kFoeSize, kFoeSize});
    } else {
      pen.dl.rect(pen.at(x, kFoesY, kFoeSize, kFoeSize), kBlack);
      pen.words(art.words, "?", x + 22, kFoesY + 18, 1, kOrange);
    }
    std::string shown_name = name;
    for (size_t c = 1; c < shown_name.size(); ++c)  // the bot's name as the game writes it
      shown_name[c] = static_cast<char>(std::tolower(static_cast<unsigned char>(shown_name[c])));
    pen.small(art.small, shown_name, x, kFoesY + kFoeSize, kOrange);
    x += kFoeStep;
  }
}

}  // namespace shooters_edge::menu
