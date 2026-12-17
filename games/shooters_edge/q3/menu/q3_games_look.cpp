// SELECT GAME in Quake III Arena's own letters (q3_look.hpp): the banner over the frames, each game
// its name in the red capitals as the game's own rows are written (never the shared page's name
// pictures, which are another look's), its edition under it in the small proportional capitals,
// a mission pack's title and ADD GAME in the red capitals, the focused one glowing, and whose the
// games are along the rights line.
//
// ge:summary SELECT GAME drawn in Quake III Arena's own letters, its rows' boxes handed back
// ge:keywords q3-menu select-game games-page proportional capitals glow game-name edition
// ge:keywords add-game rights-line draw
// ge:skill ui
// ge:test tests/shooters_edge_q3_look_test.cpp
#include <algorithm>
#include <cctype>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include "core/libm/libm.hpp"
#include "shooters_edge/menu/games_page.hpp"
#include "shooters_edge/q3/menu/q3_look.hpp"

namespace shooters_edge::menu {

namespace ui = ge::ui;

namespace {

constexpr float kScreenW = 640, kMiddle = kScreenW / 2;
constexpr float kSmallW = 8, kSmallH = 16;
constexpr float kBannerTop = 16, kListTop = 84, kListFloor = 404;
constexpr float kNoteTop = 430, kFootTop = 450;
constexpr float kSmallSize = 0.75f;  // the game's small proportional capitals
constexpr float kGap = 4;            // between a name and its edition
// The two frames: the left one at the screen's edge, the right one eight short of the other edge,
// two higher and five taller.
constexpr float kFrameW = 256, kFrameTop = 78, kFrameTall = 329;
constexpr ui::Rect kFrameLeft{0, kFrameTop, kFrameW, kFrameTall};
constexpr ui::Rect kFrameRight{kScreenW - kFrameW - 8, kFrameTop - 2, kFrameW, kFrameTall + 5};

constexpr ui::Color kRed = ui::hex(0xff0000), kOrange = ui::hex(0xff6e00);
constexpr ui::Color kWhite = ui::hex(0xffffff), kDarkRed = ui::hex(0x800000);
constexpr ui::Color kBlack = ui::hex(0x000000);

constexpr std::string_view kTitle = "SELECT GAME";
constexpr std::string_view kAdd = "ADD GAME";
constexpr std::string_view kNotTheirs = "Shooter's Edge is not made or endorsed by id Software.";

ui::Color shade(ui::Color c, float k, float alpha = 1) {
  return {c.r * k, c.g * k, c.b * k, alpha};
}

std::string capitals(std::string_view s) {
  std::string out(s);
  for (char& c : out) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  return out;
}

// A line centred on the middle in the red capitals at `size`, its shadow under it; the focused
// one at full red under its glow, the others at seven tenths. A line the sheet cannot spell
// falls back to the small letters.
void capitals_line(const Q3Pen& pen, const Q3MenuArt& art, std::string_view text, float y,
                   float size, bool focus, float pulse, ui::Color rest) {
  const std::string up = capitals(text);
  if (!art.words.ready() || !art.words.spells(up)) {
    pen.small(art.small, up, kMiddle - static_cast<float>(up.size()) * kSmallW / 2, y,
              focus ? kWhite : rest);
    return;
  }
  const float x = kMiddle - art.words.width(up) * size / 2;
  pen.words(art.words, up, x + 2, y + 2, size, kBlack);
  pen.words(art.words, up, x, y, size, focus ? kRed : rest);
  if (focus && art.glow.ready()) pen.words(art.glow, up, x, y, size, shade(kRed, 1, pulse));
}

// A game's name as the other games' SELECT GAME pages write it on their own letters; the id
// itself for one with none. Spelt letter by letter: the tree names no game in a word.
constexpr char kQ1Word[] = {'Q', 'U', 'A', 'K', 'E'};
constexpr char kQ2Word[] = {'Q', 'U', 'A', 'K', 'E', ' ', 'I', 'I'};
constexpr char kQ3Word[] = {'Q', 'U', 'A', 'K', 'E', ' ', 'I', 'I', 'I'};
std::string_view game_word(std::string_view id) {
  if (id == "q1") return {kQ1Word, std::size(kQ1Word)};
  if (id == "q2") return {kQ2Word, std::size(kQ2Word)};
  if (id == "q3") return {kQ3Word, std::size(kQ3Word)};
  return id;
}

}  // namespace

void draw_q3_games(ui::DrawList& list, GamesPage& page, const Q3MenuArt& art,
                   const OwnLookFrame& frame) {
  const Q3Layout l = q3_screen(frame);
  const Q3Pen pen{list, l};
  std::vector<ui::Rect> cells;
  std::vector<std::string> problems;
  const float pulse =
      0.5f + 0.5f * static_cast<float>(ge::core::libm::sin(frame.t * 1000.0 / 75.0));
  list.rect({0, 0, static_cast<float>(frame.width), static_cast<float>(frame.height)},
            frame.in_level ? shade(kBlack, 1, 0.6f) : kBlack);
  pen.picture(art.find("frame2_l"), kFrameLeft);
  pen.picture(art.find("frame1_r"), kFrameRight);
  const bool plate = art.banner.ready() && art.banner.spells(kTitle);
  const Q3Letters& head = plate ? art.banner : art.words;
  pen.words(head, kTitle, kMiddle - head.width(kTitle) / 2, kBannerTop, 1, plate ? kWhite : kRed);

  // Each row's height: a game its name and edition, a pack its title, ADD GAME its capitals.
  // When they run past the floor every row gives up the same share, down to six tenths.
  const std::vector<GameRow>& rows = page.games();
  const int count = static_cast<int>(rows.size()) + 1;
  const float words_h = art.words.ready() ? art.words.height : kSmallH;
  const auto kind = [&](int i) {
    return i >= static_cast<int>(rows.size())          ? 2
           : rows[static_cast<size_t>(i)].pack.empty() ? 0
                                                       : 1;  // game, pack, add
  };
  // A game's row holds its edition's line only when it has one.
  const auto tall = [&](int i) {
    const int k = kind(i);
    if (k != 0) return k == 1 ? words_h * kSmallSize + 8 : words_h + 8;
    const bool edition = !rows[static_cast<size_t>(i)].edition.empty();
    return words_h + 8 + (edition ? kGap + words_h * kSmallSize + 6 : 0.0f);
  };
  float natural = 0;
  for (int i = 0; i < count; i++) natural += tall(i);
  const float room = kListFloor - kListTop;
  const float k = std::clamp(room / natural, 0.6f, 1.0f);
  if (natural * k > room + 0.5f)
    problems.push_back("the games run past the frames on Quake III Arena's SELECT GAME (" +
                       std::to_string(count) + " rows)");
  float y = kListTop + std::max(0.0f, (room - natural * k) / 2);

  for (int i = 0; i < count; i++) {
    const bool focus = i == page.selected();
    const float h = tall(i) * k;
    cells.push_back(pen.at(kMiddle - 200, y, 400, h));
    if (kind(i) == 2) {
      capitals_line(pen, art, kAdd, y, k, focus, pulse, shade(kRed, 0.7f));
      break;
    }
    const GameRow& g = rows[static_cast<size_t>(i)];
    if (kind(i) == 1) {  // a mission pack: its title under its game's name
      capitals_line(pen, art, g.pack_name, y, kSmallSize * k, focus, pulse,
                    g.playing ? kOrange : shade(kRed, 0.7f));
      y += h;
      continue;
    }
    // The game's name as the other games' pages write it, lit by how it stands: the game playing
    // nearly full, the one remixed less, the rest dim; the focused one at full red under its glow.
    const std::string_view name = game_word(g.id);
    const float lit = g.playing ? 0.9f : g.remixed ? 0.75f : 0.55f;
    capitals_line(pen, art, name, y, k, focus, pulse, shade(kRed, lit));
    const float name_h = words_h * k;
    if (!g.edition.empty())
      capitals_line(pen, art, g.edition, y + name_h + kGap * k, kSmallSize * k, false, pulse,
                    focus ? kWhite : kOrange);
    y += h;
  }

  // Why the last folder did not load, over whose the games are on the rights line.
  if (!page.note().empty()) {
    std::string n = page.note();
    if (n.size() > 76) n.resize(76);
    pen.small(art.small, n, kMiddle - static_cast<float>(n.size()) * kSmallW / 2, kNoteTop,
              kOrange);
  }
  pen.small(art.small, kNotTheirs, kMiddle - static_cast<float>(kNotTheirs.size()) * kSmallW / 2,
            kFootTop, kDarkRed);
  page.set_cells(std::move(cells), std::move(problems));
}

}  // namespace shooters_edge::menu
