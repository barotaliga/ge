// The SELECT GAME page: its two lists, the keys, the rows in both looks (games_page.hpp).
//
// ge:summary The SELECT GAME page: the games' list, a game's own list, keys, both looks' rows
// ge:keywords menu select-game games-page submenu lines scroll cards classic
// ge:skill ui
// ge:test tests/shooters_edge_menu_games_page_test.cpp
#include "shooters_edge/menu/games_page.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/menu/classic_pages.hpp"
#include "ui/font.hpp"

namespace shooters_edge::menu {

namespace {

namespace ui = ge::ui;

constexpr std::string_view kTitle = "SELECT GAME";
// The games are named on this page, so it says once whose they are (docs/shooters-edge.md § The
// games' names).
constexpr std::string_view kNotTheirs = "Shooter's Edge is not made or endorsed by id Software.";
constexpr std::string_view kNotTheirsShort = "Not made or endorsed by id Software.";

// The classic page's rows: their step, and the foot they stop above (two lines of a note at 172).
constexpr float kClassicStep = 12, kClassicFoot = 172;
constexpr int kClassicFits = static_cast<int>((kClassicFoot - 4 - kListTop) / kClassicStep);

std::string cased(std::string_view s, bool capitals) {
  std::string out(s);
  for (char& c : out)
    if (capitals ? c >= 'a' && c <= 'z' : c >= 'A' && c <= 'Z')
      c = static_cast<char>(capitals ? c - 'a' + 'A' : c - 'A' + 'a');
  return out;
}

std::string fit(const ui::Font& font, std::string_view text, float size, float width) {
  if (font.advance(text, size) <= width) return std::string(text);
  const size_t m = font.fit(text, size, std::max(0.0f, width - font.advance("...", size)));
  return std::string(text.substr(0, m)) + "...";
}

std::string game_name(const std::string& id) {
  const ge::classic::content::Profile* p = ge::classic::content::find_profile(id);
  return p != nullptr ? std::string(p->what) : id;
}

}  // namespace

std::vector<GameLine> GamesPage::lines() const {
  std::vector<GameLine> out;
  for (size_t i = 0; i < rows_.size(); i++) {
    const GameRow& g = rows_[i];
    const int row = static_cast<int>(i);
    if (!game_.empty()) {
      if (g.id != game_) continue;
      if (g.pack.empty())
        out.push_back({.text = "Original " + game_name(g.id),
                       .brief = "Original game",
                       .playing = g.playing,
                       .row = row});
      else
        out.push_back({.text = g.pack_name, .playing = g.playing, .row = row});
      continue;
    }
    if (!g.pack.empty()) {  // on its game's own list; the game counts as playing with it
      if (g.playing && !out.empty()) out.back().playing = true;
      continue;
    }
    GameLine l{.text = game_name(g.id), .playing = g.playing, .remixed = g.remixed, .row = row};
    if (!g.edition.empty()) {
      l.brief = l.text;
      l.text += " (" + cased(g.edition, false) + ")";
    }
    out.push_back(std::move(l));
  }
  if (game_.empty()) out.push_back({.text = "Add game"});
  return out;
}

int GamesPage::line_playing() const {
  const std::vector<GameLine> all = lines();
  const auto at = std::ranges::find_if(all, [](const GameLine& l) { return l.playing; });
  return at == all.end() ? 0 : static_cast<int>(at - all.begin());
}

void GamesPage::show_list(std::string game, int focus) {
  game_ = std::move(game);
  selected_ = focus;
  first_ = 0;
  cells_.clear();  // the last list's boxes
}

void GamesPage::open() {
  if (lister_) rows_ = lister_();
  show_list({}, 0);
  selected_ = line_playing();
}

void GamesPage::open_playing() {
  open();
  const auto at = std::ranges::find_if(rows_, [](const GameRow& g) { return g.playing; });
  if (at == rows_.end()) return;
  show_list(at->id, 0);
  selected_ = line_playing();
}

int GamesPage::first_line(int fits) {
  const int n = static_cast<int>(lines().size());
  if (selected_ < first_) first_ = selected_;
  if (selected_ >= first_ + fits) first_ = selected_ - fits + 1;
  first_ = std::clamp(first_, 0, std::max(0, n - fits));
  return first_;
}

std::string GamesPage::range_words(int first, int fits) const {
  const int n = static_cast<int>(lines().size());
  if (n <= fits) return {};
  return std::to_string(first + 1) + "-" + std::to_string(std::min(n, first + fits)) + " of " +
         std::to_string(n);
}

int GamesPage::hit(float x, float y) const {
  for (size_t i = 0; i < cells_.size(); i++)
    if (cells_[i].w > 0 && cells_[i].contains(x, y)) return static_cast<int>(i);
  return -1;
}

GamesAction GamesPage::input(const ui::MenuInput& in) {
  const std::vector<GameLine> all = lines();
  const int n = static_cast<int>(all.size());
  if (in.back) {
    if (game_.empty()) return GamesAction::leave;
    const std::string from = game_;
    show_list({}, 0);
    const std::vector<GameLine> games = lines();
    for (size_t i = 0; i < games.size(); i++)
      if (games[i].row >= 0 && rows_[static_cast<size_t>(games[i].row)].id == from)
        selected_ = static_cast<int>(i);
    return GamesAction::out;
  }
  if (in.up) selected_ = (selected_ + n - 1) % n;
  if (in.down) selected_ = (selected_ + 1) % n;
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
  const GameLine& line = all[static_cast<size_t>(selected_)];
  chosen_ = line.row < 0 ? GameRow{} : rows_[static_cast<size_t>(line.row)];
  if (chosen_.install.empty()) return GamesAction::browse;
  if (game_.empty()) {
    show_list(chosen_.id, 0);
    selected_ = line_playing();
    return GamesAction::into;
  }
  return chosen_.playing ? GamesAction::leave : GamesAction::open;
}

void GamesPage::draw(ui::DrawList& list, int width, int height, const ui::MenuStyle& style) {
  problems_.clear();
  const std::vector<GameLine> all = lines();
  cells_.assign(all.size(), {});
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

  // A card a row, as many as end above the foot's two lines.
  const float foot_base = h - margin * 0.6f;
  const float top = title_base + line * 1.4f, bottom = foot_base - line * 2.3f;
  const float tall = std::max(word * 2.6f, 52 * s), gap = 10 * s;
  const int fits = std::max(1, static_cast<int>((bottom - top + gap) / (tall + gap)));
  const int first = first_line(fits);
  const int last = std::min(static_cast<int>(all.size()), first + fits);
  const float pad = 22 * s, size = word * 1.1f;
  for (int i = first; i < last; i++) {
    const GameLine& l = all[static_cast<size_t>(i)];
    const ui::Rect cell{margin, top + (tall + gap) * static_cast<float>(i - first), inner, tall};
    cells_[static_cast<size_t>(i)] = cell;
    const bool on = i == selected_;
    list.rect(cell, on ? style.accent : style.slab, style.radius * s);
    const ui::Color lit = style.accent_hi, plain = style.text;
    const ui::Color half{(lit.r + plain.r) / 2, (lit.g + plain.g) / 2, (lit.b + plain.b) / 2, 1};
    std::string text = cased(l.text, true);
    const auto wide = [&] {
      return bold.advance(text, size) + style.tracking * static_cast<float>(text.size());
    };
    if (wide() > inner - 2 * pad && !l.brief.empty()) text = cased(l.brief, true);
    list.text(bold, size, cell.x + pad, cell.y + tall * 0.5f + word * 0.4f,
              fit(bold, text, size, inner - 2 * pad),
              on          ? style.text_focus
              : l.playing ? lit
              : l.remixed ? half
                          : plain,
              ui::Align::left, style.tracking);
  }
  if (const std::string range = range_words(first, fits); !range.empty())
    list.text(small, word, margin + inner, title_base, range, style.text_dim, ui::Align::right);

  // The foot: why the last folder did not load, over whose the games are.
  list.text(small, word, margin, foot_base, fit(small, kNotTheirs, word, w - 2 * margin),
            style.text_dim);
  if (!note_.empty())
    list.text(small, word, margin, foot_base - line * 1.3f, fit(small, note_, word, w - 2 * margin),
              style.accent_hi);
  if (top + tall > bottom + 0.5f)
    problems_.push_back("no row of SELECT GAME fits above its foot at " + std::to_string(width) +
                        "x" + std::to_string(height));
}

void GamesPage::draw_classic(ui::DrawList& list, const ClassicArt& art, int width, int height,
                             double t) {
  problems_.clear();
  const std::vector<GameLine> all = lines();
  cells_.assign(all.size(), {});
  const ClassicLayout l = classic_screen(art, width, height);
  const ClassicPen pen{list, art, l};
  classic_list_frame(pen, "games", "games", kTitle);
  // The rows in the set the game's menus write theirs in, the one playing in the other, one
  // remixed fainter in that.
  const float x = kListLeft + 8;
  const auto chars = static_cast<size_t>((kListRight - x) / art.glyph_width);
  const int first = first_line(kClassicFits);
  const int last = std::min(static_cast<int>(all.size()), first + kClassicFits);
  for (int i = first; i < last; i++) {
    const GameLine& g = all[static_cast<size_t>(i)];
    const float y = kListTop + kClassicStep * static_cast<float>(i - first);
    cells_[static_cast<size_t>(i)] =
        pen.at(kListLeft, y - (kClassicStep - 8) / 2, kListRight - kListLeft, kClassicStep);
    if (i == selected_) classic_cursor(pen, y, t);
    const std::string& text = g.text.size() > chars && !g.brief.empty() ? g.brief : g.text;
    pen.text(fit_chars(glyph_safe(text), chars), x, y, rows_alt(art) != (g.playing || g.remixed),
             g.remixed && !g.playing ? 0.7f : 1.0f);
  }
  if (const std::string range = range_words(first, kClassicFits); !range.empty())
    pen.text(range, kListRight - art.glyph_width * static_cast<float>(range.size()),
             kClassicFoot - 10, true);
  // Why the last folder did not load (two lines at most), else whose the games are.
  const auto foot_chars = static_cast<size_t>((kListRight - kFootLeft) / art.glyph_width);
  two_rows(pen, note_, kFootLeft, kClassicFoot, foot_chars, false);
  if (note_.size() <= foot_chars) pen.text(kNotTheirsShort, kFootLeft, kClassicFoot + 8, true);
}

}  // namespace shooters_edge::menu
