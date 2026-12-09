// The SELECT GAME page: the names' pictures, the keys, the rows in both looks (games_page.hpp).
//
// ge:summary The SELECT GAME page: name pictures decoded once, keys, modern and classic rows
// ge:keywords menu select-game games-page name-picture embedded png cards classic
// ge:skill ui
// ge:test tests/shooters_edge_menu_test.cpp
#include "shooters_edge/menu/games_page.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <map>
#include <optional>
#include <span>

#include "assets/image.hpp"
#include "shooters_edge/menu/classic_pages.hpp"
#include "ui/font.hpp"

// The names' pictures, compiled in (CMakeLists.txt: ge_embed_binary).
extern const unsigned char se_game_name_classic[];
extern const std::size_t se_game_name_classic_size;
extern const unsigned char se_game_name_q2[];
extern const std::size_t se_game_name_q2_size;
extern const unsigned char se_game_name_q3[];
extern const std::size_t se_game_name_q3_size;

namespace shooters_edge::menu {

namespace {

namespace ui = ge::ui;

constexpr std::string_view kTitle = "SELECT GAME";
constexpr std::string_view kAdd = "ADD GAME";
// The games are named on this page, so it says once whose they are (docs/shooters-edge.md § The
// games' names).
constexpr std::string_view kNotTheirs = "Shooter's Edge is not made or endorsed by id Software.";
constexpr std::string_view kNotTheirsShort = "Not made or endorsed by id Software.";

ui::Image decoded(const unsigned char* bytes, std::size_t size) {
  ui::Image img;
  const std::optional<ge::assets::Image> png =
      ge::assets::decode_png(std::span<const uint8_t>(bytes, size));
  if (!png) return img;
  img.width = png->width;
  img.height = png->height;
  img.rgba = png->rgba;
  return img;
}

std::string fit(const ui::Font& font, std::string_view text, float size, float width) {
  if (font.advance(text, size) <= width) return std::string(text);
  const size_t m = font.fit(text, size, std::max(0.0f, width - font.advance("...", size)));
  return std::string(text.substr(0, m)) + "...";
}

// A row's tone: the game playing in colour, the one remixed in half, the rest grey.
Tone tone_of(const GameRow& g) {
  return g.playing ? Tone::full : g.remixed ? Tone::half : Tone::grey;
}

// `img` drawn `h` px tall at (x, y), its width kept in proportion, times `tint`; returns that
// width.
float picture(ui::DrawList& list, const ui::Image& img, float x, float y, float h,
              float opacity = 1, ui::Color tint = {1, 1, 1, 1}) {
  if (img.empty()) return 0;
  const float w = h * static_cast<float>(img.width) / static_cast<float>(img.height);
  ui::Box b;
  b.fill = ui::solid(tint);
  b.rect = {x, y, w, h};
  b.image = &img;
  b.uv = {0, 0, static_cast<float>(img.width), static_cast<float>(img.height)};
  b.feather = 0;
  b.opacity = opacity;
  list.box(b);
  return w;
}

}  // namespace

const ui::Image& game_name_picture(std::string_view id) {
  static const std::map<std::string_view, ui::Image> kNames = {
      {"q1", decoded(se_game_name_classic, se_game_name_classic_size)},
      {"q2", decoded(se_game_name_q2, se_game_name_q2_size)},
      {"q3", decoded(se_game_name_q3, se_game_name_q3_size)}};
  static const ui::Image kNone;
  const auto it = kNames.find(id);
  return it == kNames.end() ? kNone : it->second;
}

void GamesPage::open() {
  if (lister_) rows_ = lister_();
  selected_ = 0;
  for (size_t i = 0; i < rows_.size(); i++)
    if (rows_[i].playing) selected_ = static_cast<int>(i);
}

int GamesPage::hit(float x, float y) const {
  for (size_t i = 0; i < cells_.size(); i++)
    if (cells_[i].contains(x, y)) return static_cast<int>(i);
  return -1;
}

GamesAction GamesPage::input(const ui::MenuInput& in) {
  if (in.back) return GamesAction::leave;
  if (in.up) selected_ = (selected_ + count() - 1) % count();
  if (in.down) selected_ = (selected_ + 1) % count();
  bool pick = in.accept;
  if (in.pointer_moved || in.click) {
    const int at = hit(in.pointer_x, in.pointer_y);
    if (at >= 0) {
      selected_ = at;
      pick = pick || in.click;
    } else if (in.click) {
      pick = false;
    }
  }
  if (!pick) return GamesAction::none;
  note_.clear();
  if (selected_ >= static_cast<int>(rows_.size())) {
    chosen_ = {};
    return GamesAction::browse;
  }
  chosen_ = rows_[static_cast<size_t>(selected_)];
  if (chosen_.playing) return GamesAction::leave;
  return chosen_.install.empty() ? GamesAction::browse : GamesAction::open;
}

void GamesPage::draw(ui::DrawList& list, int width, int height, const ui::MenuStyle& style) {
  problems_.clear();
  cells_.clear();
  const float w = static_cast<float>(width), h = static_cast<float>(height);
  const float s = std::min(w, h) / 720.0f;
  const bool portrait = h > w;
  const ui::Font& bold = style.title_font ? *style.title_font : ui::ui_font(ui::Weight::semibold);
  const ui::Font& small = style.small_font ? *style.small_font : ui::ui_font(ui::Weight::medium);
  const float margin = (portrait ? 24.0f : 64.0f) * s;
  const float ts = std::max(s, 0.75f);
  const float title = style.title_size * ts, word = style.small_size * ts;
  const float line = word * 1.6f;
  const float inner = std::min(w - 2 * margin, 900 * s);
  list.rect({0, 0, w, h}, ui::hex(0x000000, 0.6f));
  const float title_base = margin + title;
  list.text(bold, title, margin, title_base, kTitle, style.text, ui::Align::left, style.tracking);

  // A card a game: its name's picture (the game playing in the accent's colour, the one remixed
  // half way to it, the rest grey), its edition under it. Each row's height at its ease and at
  // its tightest: when the games and their packs at ease run into the foot, every row gives up
  // the same share of its slack, so two games with all their packs end above it on a 720-line
  // screen.
  const float foot_base = h - margin * 0.6f;
  const float top = title_base + line * 1.4f, bottom = foot_base - line * 2.3f;
  const auto kind = [&](int i) {
    const bool game = i < static_cast<int>(rows_.size());
    return !game ? 2 : rows_[static_cast<size_t>(i)].pack.empty() ? 0 : 1;  // game, pack, add
  };
  const auto tall = [&](int k, float share) {
    const float ease = k == 0 ? std::max(108 * s, word * 4.8f) : std::max(word * 2.6f, 52 * s);
    const float tight = k == 0 ? word * 3.4f : word * 2.0f;
    return tight + (ease - tight) * share;
  };
  const auto gap = [&](float share) { return (4 + 6 * share) * s; };
  float at_ease = 0, at_tightest = 0;
  for (int i = 0; i < count(); i++) {
    at_ease += tall(kind(i), 1) + gap(1);
    at_tightest += tall(kind(i), 0) + gap(0);
  }
  const float room = bottom - top;
  const float share = at_ease <= room       ? 1.0f
                      : at_tightest >= room ? 0.0f
                                            : (room - at_tightest) / (at_ease - at_tightest);
  float y = top;
  for (int i = 0; i < count(); i++) {
    const bool game = i < static_cast<int>(rows_.size());
    const bool pack = game && !rows_[static_cast<size_t>(i)].pack.empty();
    const float ch = tall(kind(i), share);
    const ui::Rect cell{margin, y, inner, ch};
    cells_.push_back(cell);
    const bool on = i == selected_;
    list.rect(cell, on ? style.accent : style.slab, style.radius * s);
    const float pad = 22 * s;
    y += ch + gap(share);
    if (!game) {
      list.text(bold, word * 1.1f, cell.x + pad, cell.y + ch * 0.5f + word * 0.4f, kAdd,
                on ? style.text_focus : style.text, ui::Align::left, style.tracking);
      continue;
    }
    const GameRow& g = rows_[static_cast<size_t>(i)];
    if (pack) {  // a mission pack: its title, set in under its game's card
      list.text(bold, word * 1.1f, cell.x + pad * 2, cell.y + ch * 0.5f + word * 0.4f, g.pack_name,
                on          ? style.text_focus
                : g.playing ? style.accent_hi
                            : style.text,
                ui::Align::left, style.tracking);
      continue;
    }
    // The name in the card's upper part, the edition's line in its lower: both inside the card
    // at any height between its tightest and its ease.
    const ui::Image& name = game_name_picture(g.id);
    const ui::Color grey{0.62f, 0.62f, 0.62f, 1};
    const ui::Color c = style.accent_hi;
    const ui::Color tint =
        g.playing   ? c
        : g.remixed ? ui::Color{(c.r + grey.r) / 2, (c.g + grey.g) / 2, (c.b + grey.b) / 2, 1}
                    : grey;
    const float ny = cell.y + ch * 0.16f, name_h = ch * 0.44f;
    const float nw = picture(list, name, cell.x + pad, ny, name_h, 1, tint);
    if (nw <= 0) list.text(bold, title, cell.x + pad, ny + title, g.id, tint);
    if (!g.edition.empty())
      list.text(small, word, cell.x + pad, cell.y + ch * 0.86f, g.edition,
                on ? style.text_focus : style.text_dim);
  }

  // The foot: why the last folder did not load, over whose the games are.
  list.text(small, word, margin, foot_base, fit(small, kNotTheirs, word, w - 2 * margin),
            style.text_dim);
  if (!note_.empty())
    list.text(small, word, margin, foot_base - line * 1.3f, fit(small, note_, word, w - 2 * margin),
              style.accent_hi);
  if (y > bottom + gap(share) + 0.5f)
    problems_.push_back("the games run into the foot at " + std::to_string(width) + "x" +
                        std::to_string(height));
}

void GamesPage::draw_classic(ui::DrawList& list, const ClassicArt& art, int width, int height,
                             double t) {
  problems_.clear();
  cells_.clear();
  const ClassicLayout l = classic_screen(art, width, height);
  const ClassicPen pen{list, art, l};
  classic_list_frame(pen, "games", "", "games", "SELECT GAME");
  const float x = kListLeft + 8;
  // A game: its name's picture 20 px tall (on Quake II's plates, its own plate 32 px tall), in
  // colour for the game playing, half for the one remixed, grey for the rest; its edition in the
  // glyphs under it. Then ADD GAME in the big glyphs.
  const float name_h = art.plates() ? 32.0f : 20.0f;
  const float edition = art.plates() ? 2.0f : 4.0f;  // the edition's line under the name
  // Each row's step at its ease and at its tightest (the glyphs 8 px tall touching): when the
  // games and their packs at ease run into the foot, every step gives up the same share of its
  // slack, so two games with all their packs still end above it.
  const auto kind = [&](int i) {
    const bool game = i < static_cast<int>(rows_.size());
    return !game ? 2 : rows_[static_cast<size_t>(i)].pack.empty() ? 0 : 1;  // game, pack, add
  };
  const auto step = [&](int k, float share) {
    const float ease = k == 0 ? name_h + (art.plates() ? 12 : 14) + 8 : k == 1 ? 16.0f : 12.0f;
    const float tight = k == 0 ? name_h + edition + 8 : 10.0f;
    return tight + (ease - tight) * share;
  };
  const float room = (note_.empty() ? 180.0f : 172.0f) - 2 - kListTop;
  float at_ease = 0, at_tightest = 0;
  for (int i = 0; i < count(); i++) {
    at_ease += step(kind(i), 1);
    at_tightest += step(kind(i), 0);
  }
  const float share = at_ease <= room       ? 1.0f
                      : at_tightest >= room ? 0.0f
                                            : (room - at_tightest) / (at_ease - at_tightest);
  if (at_tightest > room)
    problems_.push_back("the games run into the foot on the classic page (" +
                        std::to_string(count()) + " rows)");
  float y = kListTop;
  for (int i = 0; i < count(); i++) {
    const bool game = i < static_cast<int>(rows_.size());
    const bool pack = game && !rows_[static_cast<size_t>(i)].pack.empty();
    const float tall = step(kind(i), share);
    cells_.push_back(pen.at(kListLeft, y, kListRight - kListLeft, tall));
    if (i == selected_) classic_cursor(pen, game && !pack ? y + name_h / 2 - 4 : y, t);
    if (!game) {
      pen.text("Add game", x, y, true);
      break;
    }
    const GameRow& g = rows_[static_cast<size_t>(i)];
    if (pack) {  // a mission pack: its title in the glyphs, set in under its game
      pen.text(glyph_safe(g.pack_name), x + 16, y, g.playing);
      y += tall;
      continue;
    }
    // The name cut from the menu strips' own carved letters where they were measured, else its
    // picture.
    const ui::Image& name = game_name_picture(g.id);
    const ui::Rect r = pen.at(x, y, 0, 20);
    const Tone tone = tone_of(g);
    const float shade = tone == Tone::full ? 1.0f : tone == Tone::half ? 0.8f : 0.62f;
    if (!carve_word(pen, "game-" + g.id, x + 4, y, i == selected_, tone) &&
        picture(list, name, r.x, r.y, r.h, 1, {shade, shade, shade, 1}) <= 0)
      pen.text(g.id, x, y + 6, false);
    // The edition under the name, clear of the Q's tail (row 23 of the carved line).
    if (!g.edition.empty()) pen.text(glyph_safe(g.edition), x, y + name_h + edition, false);
    y += tall;
  }
  // Why the last folder did not load (two lines at most), else whose the games are.
  const std::string n = glyph_safe(note_);
  const auto foot_chars = static_cast<size_t>((kListRight - kFootLeft) / art.glyph_width);
  if (!n.empty()) pen.text(fit_chars(n, foot_chars), kFootLeft, 172, false);
  if (n.size() > foot_chars)
    pen.text(fit_chars(n.substr(foot_chars - 2), foot_chars), kFootLeft, 180, false);
  else
    pen.text(kNotTheirsShort, kFootLeft, 180, true);
}

}  // namespace shooters_edge::menu
