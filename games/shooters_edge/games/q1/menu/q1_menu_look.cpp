// Quake's menu look: the strips' pages and the help pictures (q1_menu_look.hpp).
//
// ge:summary Draws Quake's strip pages and help pictures in the pack's own pictures
// ge:keywords q1-menu quake menu strip band cursor menudot help plaque title classic-look
// ge:keywords host-columns quit-box quit-joke
// ge:skill ui
// ge:test tests/shooters_edge_menu_pages_test.cpp
#include "shooters_edge/games/q1/menu/q1_menu_look.hpp"

#include "shooters_edge/games/q1/menu/q1_carved_letters.hpp"
#include "shooters_edge/games/q1/menu/q1_plaque.hpp"
#include "shooters_edge/games/q1/menu/q1_scoreboard.hpp"

#include <algorithm>
#include <cmath>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace shooters_edge::menu {

namespace ui = ge::ui;

namespace {

constexpr float kScreenW = 320, kRowTop = 32, kBand = 20;  // classic px

// The rows each strip's picture has words for, top to bottom.
constexpr std::string_view kMainRows[] = {"single", "multi", "options", "help", "quit"};
constexpr std::string_view kSingleRows[] = {"new", "load", "save"};
constexpr std::string_view kMultiRows[] = {"join", "host", "setup"};

struct Strip {
  std::string_view page, title, strip;
  std::span<const std::string_view> rows;
};
constexpr Strip kStrips[] = {
    {"main", "ttl_main", "mainmenu", kMainRows},
    {"single", "ttl_sgl", "sp_menu", kSingleRows},
    {"multi", "p_multi", "mp_menu", kMultiRows},
};
// ESCAPE in a match on the modern menu: every row in the strips' letters.
constexpr Strip kLevelStrip{"game", "ttl_main", "mainmenu", {}};

const Strip* strip_of(std::string_view page) {
  if (page == kLevelStrip.page) return &kLevelStrip;
  for (const Strip& s : kStrips)
    if (s.page == page) return &s;
  return nullptr;
}

// The band of `s`'s picture that has the words of row `id`, or -1.
int band_of(const Strip& s, std::string_view id) {
  for (size_t k = 0; k < s.rows.size(); k++)
    if (s.rows[k] == id) return static_cast<int>(k);
  return -1;
}

bool drawn(const ui::Item& it) { return !(it.kind == ui::ItemKind::back && it.disabled); }

// "MOUSE SPEED" as the classic menu wrote it: "Mouse speed".
std::string sentence(std::string_view s) {
  std::string out(s);
  bool first = true;
  for (char& c : out) {
    if (c >= 'A' && c <= 'Z' && !first) c = static_cast<char>(c - 'A' + 'a');
    if (c != ' ') first = false;
  }
  return out;
}

void darken(ui::DrawList& dl) {
  dl.rect({0, 0, static_cast<float>(dl.width()), static_cast<float>(dl.height())},
          ui::hex(0x000000, 0.6f));
}

// `text` in the art's cut letters, its line's top left at (x, y), classic px.
void set_letters(const ClassicPen& pen, std::string_view text, float x, float y) {
  const ClassicArt& art = pen.art;
  const std::map<char, ui::Image>& set = art.letters;
  std::vector<float> xs;
  carved_layout(art, text, &xs);
  for (size_t i = 0; i < text.size(); i++) {
    if (text[i] == ' ') continue;
    const ui::Image& img = set.at(text[i]);
    ui::Box b;
    b.rect = pen.at(x + xs[i], y, art.letter_width(img), kCarvedLine);
    b.image = &img;
    b.uv = {0, 0, static_cast<float>(img.width), static_cast<float>(img.height)};
    b.nearest = art.density <= 1;
    b.feather = 0;
    pen.dl.box(b);
  }
}

void draw_plaque(const ClassicPen& pen) {
  pen.fine_picture(pen.art.find("qplaque"), 16, 4, kPlaqueW, kPlaqueH);
}

void draw_strip(const ClassicPen& pen, const ui::Page& page, const Strip& s, double t) {
  const ClassicArt& art = pen.art;
  const ClassicLayout& l = pen.l;
  draw_plaque(pen);
  if (const ui::Image* title = art.find(s.title); title != nullptr) {
    pen.picture(title, std::floor((kScreenW - art.width_of(*title)) / 2), 4);
  } else if (!page.title.empty()) {
    const std::string w = sentence(page.title);
    pen.text(w, std::floor((kScreenW - 8 * static_cast<float>(w.size())) / 2), 12, true);
  }
  const auto local_y = [&](const ui::Rect& r) { return (r.y - l.y) / l.scale; };
  // Each row its own band of the picture, so a row the picture has no words for (cut from its
  // letters, or in big glyphs) sits between them in the game's order.
  const ui::Image* strip = art.find(s.strip);
  const float d = static_cast<float>(strip->height) / art.height_of(*strip);  // px a classic px
  for (size_t i = 0; i < page.items.size(); i++) {
    const ui::Rect& r = l.items[i];
    if (r.w <= 0) continue;
    const int band = l.bands[i];
    if (band >= 0) {
      // The last band runs to the picture's foot (its shadow).
      const bool last = band + 1 == static_cast<int>(s.rows.size());
      const float from = kBand * static_cast<float>(band);
      const float tall = last ? std::max(kBand, art.height_of(*strip) - from) : kBand;
      // The strips' first band holds its words a pixel higher than every other band (measured:
      // its small capitals on rows 2 to 14, the others' on 3 to 15), so it is set a pixel lower
      // and every row's letters stand on the same line.
      const float drop = band == 0 ? l.scale : 0;
      ui::Box b;
      b.rect = {r.x, r.y + drop, r.w, tall * l.scale};
      b.image = strip;
      b.uv = {0, from * d, static_cast<float>(strip->width), tall * d};
      b.nearest = art.density <= 1;
      b.feather = 0;
      pen.dl.box(b);
    } else if (art.modern && carved_text_width(art, page.items[i].text) > 0) {
      set_letters(pen, page.items[i].text, 74, local_y(r));
    } else if (!carve_word(pen, page.items[i].id, 74, local_y(r))) {
      pen.big_text(page.items[i].text, 74, local_y(r) + 2);
    }
    if (page.items[i].disabled) {
      ui::Box b;
      b.rect = r;
      b.fill = ui::solid(ui::hex(0x000000, 0.68f));
      b.feather = 0;
      pen.dl.box(b);
    }
    if (static_cast<int>(i) == page.focus) {
      const int frame = static_cast<int>(std::floor(t * 10)) % 6;
      pen.picture(art.find("menudot" + std::to_string(frame + 1)), 54, local_y(r));
    }
  }
}

// The help pictures the pack holds, `help0` up.
int q1_help_pages(const ClassicArt& art) {
  int n = 0;
  while (art.find("help" + std::to_string(n)) != nullptr) n++;
  return n;
}

bool draw(ui::DrawList& dl, const ui::Menu& menu, const ClassicArt& art, const ClassicPageFrame& f,
          std::vector<ui::Rect>* hits) {
  const ui::Page& page = menu.top();
  if (page.id == "help") {
    const int helps = q1_help_pages(art);
    if (helps <= 0) return false;
    const ClassicLayout l = classic_screen(art, f.width, f.height);
    darken(dl);
    const int n = ((f.help_page % helps) + helps) % helps;
    ClassicPen{dl, art, l}.picture(art.find("help" + std::to_string(n)), 0, 0);
    if (hits != nullptr) hits->assign(page.items.size(), {});
    return true;
  }
  const Strip* s = strip_of(page.id);
  if (s == &kLevelStrip && !art.modern) return false;
  if (s == nullptr || art.find(s->strip) == nullptr) return false;
  const ClassicLayout l = q1_strip_layout(menu, art, f.width, f.height);
  darken(dl);
  draw_strip(ClassicPen{dl, art, l}, page, *s, f.t);
  if (hits != nullptr) *hits = l.items;
  return true;
}

// The rows and names the strips have no words for, set in their carved letters by code
// (q1_carved_letters.hpp).
struct LetterWord {
  std::string_view row, text;
};
constexpr LetterWord kLetterWords[] = {
    {"demos", "Demos"}, {"films", "Films"}, {"games", "Select Game"}, {"ranked", "Ranked Game"}};
// Row `id`'s word in the strips' cut letters, or empty.
std::string_view letter_word(const ClassicArt& art, std::string_view id) {
  if (art.letters.empty() || !art.of("q1")) return {};
  for (const LetterWord& w : kLetterWords)
    if (w.row == id && carved_text_width(art, w.text) > 0) return w.text;
  return {};
}

// The hook's row word: in the strips' cut letters, else none.
bool word(const ClassicPen& pen, std::string_view id, float x, float y, bool lit) {
  (void)lit;  // the strips' letters have no lit look
  const std::string_view text = letter_word(pen.art, id);
  if (text.empty()) return false;
  set_letters(pen, text, x, y);
  return true;
}

float word_width(const ClassicArt& art, std::string_view id) {
  const std::string_view text = letter_word(art, id);
  return text.empty() ? 0 : carved_text_width(art, text);
}

// The title picture over each settings page that has one (the strip pages draw their own above).
struct PageArt {
  std::string_view page, title;
};
constexpr PageArt kPageArt[] = {
    {"host", "p_multi"},   {"setup", "p_multi"}, {"ranked", "p_multi"}, {"options", "p_option"},
    {"video", "p_option"}, {"load", "p_load"},   {"save", "p_save"},    {"controls", "ttl_cstm"},
};

// The plaque at (16, 4) and the page's title picture centred at y 4; a page with none its words: a
// settings page's as a sentence in glyphs at y 12, a list page's cut from the strips' letters or in
// big glyphs. The save slots fill the width from the left, so no plaque beside them; the quit
// question has no title.
void title(const ClassicPen& pen, const ClassicTitle& t) {
  const ClassicArt& art = pen.art;
  const bool slots = t.page == "load" || t.page == "save";
  if (!slots || t.list) draw_plaque(pen);
  if (t.list) {
    if (const ui::Image* own = art.find("list_" + std::string(t.page))) {
      pen.picture(own, std::floor((kScreenW - art.width_of(*own)) / 2), 4);
      return;
    }
    // JOIN A GAME under the multiplayer title picture.
    if (const ui::Image* pic = t.page == "servers" ? art.find("p_multi") : nullptr) {
      pen.picture(pic, std::floor((kScreenW - art.width_of(*pic)) / 2), 4);
      return;
    }
    if (const float cw = t.carved.empty() ? 0 : carved_width(art, t.carved); cw > 0) {
      carve_word(pen, t.carved, std::floor((kScreenW - cw) / 2), 4);
      return;
    }
    pen.big_text(t.words, std::floor((kScreenW - 16 * static_cast<float>(t.words.size())) / 2), 6);
    return;
  }
  if (t.page == "quit" || t.page == "newgame") return;
  if (art.modern) {  // the page's own name in the strips' letters
    if (const float w = carved_text_width(art, t.words); w > 0) {
      set_letters(pen, t.words, std::floor((kScreenW - w) / 2), 4);
      return;
    }
  }
  for (const PageArt& a : kPageArt)
    if (a.page == t.page) {
      if (const ui::Image* pic = art.find(a.title)) {
        pen.picture(pic, std::floor((kScreenW - art.width_of(*pic)) / 2), 4);
        return;
      }
    }
  if (t.words.empty()) return;
  const std::string s = sentence(t.words);
  pen.text(s, std::floor((kScreenW - 8 * static_cast<float>(s.size())) / 2), 12, true);
}

// The labels start right of the plaque (at x 16), except beside the save slots, which have none.
float label_left(const ClassicArt& art, std::string_view page) {
  if (page == "load" || page == "save") return 0;
  const ui::Image* plaque = art.find("qplaque");
  return plaque != nullptr ? 16.0f + static_cast<float>(kPlaqueW) : 0.0f;
}

// The host page's choices stand in columns of their own, so an episode's or a level's long name
// fits (20 glyphs from x 160); a save slot is its comment's whole line from x 16 (39 glyphs), the
// cursor at x 8; every other row in the menu's.
ClassicColumns columns(std::string_view page, const ui::Item& it) {
  if (page == "host" && it.kind == ui::ItemKind::choice) return {136, 144, 160, 20};
  if ((page == "load" || page == "save") && it.kind != ui::ItemKind::back)
    return {.cursor_x = 8, .line_x = 16, .line_chars = 39};
  return {};
}

// The setup page's still figure in the shirt and pants its rows hold, in its big box under them.
void setup_still(const ClassicPen& pen, int top, int bottom, float below) {
  const ui::Image* fig = pen.art.player_in(top, bottom);
  if (fig == nullptr) return;
  const float bx = std::floor((kScreenW - 72) / 2.0f), by = below + 8;
  pen.picture(pen.art.find("bigbox"), bx, by);
  pen.picture(fig, bx + 12, by + 8);
}

// The quit box a joke stands in: 24 glyphs by four lines, the answers a line under it.
constexpr ClassicQuestion kQuitBox{.x = 56, .y = 76, .columns = 24, .lines = 4, .gap = 16};

}  // namespace

ClassicLayout q1_strip_layout(const ui::Menu& menu, const ClassicArt& art, int width, int height) {
  ClassicLayout l = classic_screen(art, width, height);
  const ui::Page& page = menu.top();
  const Strip* s = strip_of(page.id);
  const ui::Image* strip = s != nullptr ? art.find(s->strip) : nullptr;
  if (strip == nullptr) return l;
  l.strip = true;
  l.items.assign(page.items.size(), {});
  l.bands.assign(page.items.size(), -1);
  int row = 0;
  for (size_t i = 0; i < page.items.size(); i++) {
    const ui::Item& it = page.items[i];
    if (!drawn(it) || !menu.shown(page, i)) continue;
    if (it.kind == ui::ItemKind::back && page.id != "game") continue;
    // The modern menu's words, where the letters have them, not the pictures' own.
    const bool words = art.modern && carved_text_width(art, it.text) > 0;
    l.bands[i] = words ? -1 : band_of(*s, it.id);
    l.items[i] = {l.x + 72 * l.scale, l.y + (kRowTop + kBand * static_cast<float>(row++)) * l.scale,
                  art.width_of(*strip) * l.scale, kBand * l.scale};
  }
  return l;
}

const ClassicPages& q1_classic_pages() {
  static const ClassicPages pages{.draw = draw,
                                  .title = title,
                                  .label_left = label_left,
                                  .word = word,
                                  .word_width = word_width,
                                  .board = &q1_board(),
                                  .columns = columns,
                                  .question = &kQuitBox,
                                  .setup_still = setup_still,
                                  .help_pages = q1_help_pages,
                                  .rows_alt = true};
  return pages;
}

const OwnLook& q1_look() {
  static const OwnLook look{.load = nullptr,
                            .draw = nullptr,
                            .figure = nullptr,
                            .classic = &q1_classic_pages(),
                            .pointers = q1_pointers()};
  return look;
}

}  // namespace shooters_edge::menu
