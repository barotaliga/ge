// THE MENU IN THE CLASSIC LOOK: the main menu's model (main_menu.hpp) drawn the way
// Quake drew its menu, in the pack's own pictures (classic_art.hpp), on a 320 x 200 screen scaled
// by a whole number and centred (an enhanced set, `ClassicArt::density` above 1, drawn at the same
// classic sizes from its finer pixels, filtered):
//
// - the plaque down the left at (16, 4) and the page's title picture centred at the top;
// - the rows of the glyph sheet 8 px apart from y 32: the label in the sheet's darker set ending
//   at x 192, the blinking cursor at x 200, the value at x 220 (a toggle's on or off, a choice's
//   words, a slider's track and handle), a dimmed row faded;
// - QUIT as its question in the text box made of the box pieces.
//
// A game's pages that stood in places of their own are its look's (`ClassicPages` below): Quake's
// strips and help pictures (games/q1/menu/q1_menu_look.hpp), Quake II's plates and placed pages
// (games/q2/menu/q2_menu_look.hpp).
//
// QUAKE II'S PLATES (`ClassicArt::screen` 240): its pictures are drawn on a 320 x 240 screen, the
// 320 x 200 one above sitting in its middle (classic y 0 is the taller screen's y 20), so a page
// its own look leaves keeps the layout above under the page's banner (275 x 32, centred at classic
// y -16) in place of the plaque and the title. Its root and its quit picture are its own look's
// (games/q2/menu/q2_menu_look.hpp).
//
// Pages with no picture of their own use the glyphs for their title; the classic-enhance pages
// keep the engine's modern view (game_menu.hpp), since their progress panel is drawn for it.
//
// ge:summary The main menu drawn in the classic look: the pack's plaque, titles, strips, cursor
// ge:keywords menu classic look draw layout 320x200 scale plaque title strip cursor glyphs slider
// ge:keywords help pages text-box dimmed pointer hit shooters-edge
// ge:skill ui
// ge:test tests/shooters_edge_menu_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/menu/classic_art.hpp"
#include "ui/draw.hpp"
#include "ui/menu.hpp"

namespace shooters_edge::menu {

struct ClassicPages;

struct ClassicLayout {
  float scale = 1;     // screen px a classic pixel
  float x = 0, y = 0;  // the 320 x 200 screen's top left, px (classic 0, 0)
  // Classic px a smaller menu gives its rows over the screen's own, down and across
  // (`menu_fill`): the top of the page stands that much nearer the window's.
  float more_down = 0, more_across = 0;
  bool strip = false;  // the page is drawn as the pack's strip of rows
  // Where a row's label may start at the furthest left (classic px): right of what the game's look
  // draws down the left (Quake's plaque: `ClassicPages::label_left`), so a label never runs onto
  // it; 0 with nothing there.
  float label_left = 0;
  std::vector<ge::ui::Rect> items;  // index for index with the page's items; empty: not drawn
  // A strip page's rows, index for index with the items: the strip's band the row shows (its
  // place in the pack's picture), or -1 for a row the picture has no words for (DEMOS on the
  // root), drawn in its own 20 px band in letters cut from the strips' other words (the pack's
  // carved capitals; classic_view.cpp), or, on strips it was not measured on, the glyph sheet's
  // menu letters at twice their size.
  std::vector<int> bands;
  bool modern = false;  // the modern menu's tree (`ClassicArt::modern`)
  // The game's own pages the layout was made for (`art.pages`), for its rows' columns; may be null.
  const ClassicPages* pages = nullptr;
};

// Draws on the classic screen of a layout: pictures and the glyph sheet's text at its scale.
struct ClassicPen {
  ge::ui::DrawList& dl;
  const ClassicArt& art;
  const ClassicLayout& l;

  ge::ui::Rect at(float x, float y, float w, float h) const {
    return {l.x + x * l.scale, l.y + y * l.scale, w * l.scale, h * l.scale};
  }
  void picture(const ge::ui::Image* img, float x, float y, float opacity = 1) const {
    if (img != nullptr) picture(*img, x, y, art.width_of(*img), art.height_of(*img), opacity);
  }
  // One drawn finer than the set's density, in the `w` x `h` of the pack's; another shape (a mod's
  // own) at its own size. Its height on the page.
  float fine_picture(const ge::ui::Image* img, float x, float y, int w, int h) const {
    if (img == nullptr) return 0;
    const bool ours = img->width % w == 0 && img->height == img->width / w * h;
    const float tall = ours ? static_cast<float>(h) : art.height_of(*img);
    picture(*img, x, y, ours ? static_cast<float>(w) : art.width_of(*img), tall, 1);
    return tall;
  }
  void picture(const ge::ui::Image& of, float x, float y, float w, float h, float opacity) const {
    const ge::ui::Image* img = &of;
    ge::ui::Box b;
    b.rect = at(x, y, w, h);
    b.image = img;
    b.uv = {0, 0, static_cast<float>(img->width), static_cast<float>(img->height)};
    b.nearest = art.density <= 1;  // the pack's own pixels stay crisp; enhanced ones filter
    b.feather = 0;
    b.opacity = opacity;
    dl.box(b);
  }
  void glyph(uint8_t code, float x, float y, float opacity = 1) const {
    glyph_of(art.glyphs, code, x, y, opacity);
  }
  void glyph_of(const ge::ui::Image& sheet, uint8_t code, float x, float y, float opacity) const {
    if (code == ' ' || code == 0) return;
    ge::ui::Box b;
    b.rect = at(x, y, art.glyph_width, 8);
    b.image = &sheet;
    const float cell = ClassicArt::cell_of(sheet);
    b.uv = {static_cast<float>(code & 15) * cell, static_cast<float>(code >> 4) * cell, cell, cell};
    b.nearest = cell <= 8;
    b.feather = 0;
    b.opacity = opacity;
    dl.box(b);
  }
  // `alt`: the sheet's second set (codes + 128), the classic menu's labels.
  void text(std::string_view s, float x, float y, bool alt, float opacity = 1) const {
    for (size_t i = 0; i < s.size(); i++) {
      const auto c = static_cast<uint8_t>(s[i]);
      glyph_of(art.text_sheet(), static_cast<uint8_t>(alt ? (c | 0x80) : c),
               x + art.glyph_width * static_cast<float>(i), y, opacity);
    }
  }
  // `s` in the second set at twice the glyphs' size (16 px a letter): a strip row the pictures have
  // no words for and no letters for (strips other than the pack's own).
  void big_text(std::string_view s, float x, float y) const {
    for (size_t i = 0; i < s.size(); i++) {
      const auto code = static_cast<uint8_t>(static_cast<uint8_t>(s[i]) | 0x80);
      if (s[i] == ' ') continue;
      ge::ui::Box b;
      b.rect = at(x + 16 * static_cast<float>(i), y, 16, 16);
      b.image = &art.glyphs;
      const float cell = ClassicArt::cell_of(art.glyphs);
      b.uv = {static_cast<float>(code & 15) * cell, static_cast<float>(code >> 4) * cell, cell,
              cell};
      b.nearest = cell <= 8;
      b.feather = 0;
      dl.box(b);
    }
  }
  // The text box: `cols` x `rows` cells of 8 px inside its pieces' frame, its top left at (x, y).
  void box(float x, float y, int cols, int rows) const {
    const auto piece = [&](const char* name) { return art.find(name); };
    const ge::ui::Image* tl = piece("box_tl");
    if (tl == nullptr) {
      ge::ui::Box b;
      b.rect = at(x, y, 8 * static_cast<float>(cols + 2), 8 * static_cast<float>(rows + 2));
      b.fill = ge::ui::solid(ge::ui::hex(0x000000, 0.8f));
      dl.box(b);
      return;
    }
    const char* top[3] = {"box_tl", "box_tm", "box_tr"};
    const char* mid[3] = {"box_ml", "box_mm", "box_mr"};
    const char* bot[3] = {"box_bl", "box_bm", "box_br"};
    for (int r = -1; r <= rows; r++) {
      const char** row = r < 0 ? top : r == rows ? bot : mid;
      const float py = y + 8 * static_cast<float>(r + 1);
      picture(piece(row[0]), x, py);
      for (int c = 0; c < cols; c += 2)
        picture(piece(row[1]), x + 8 + 8 * static_cast<float>(c), py);
      picture(piece(row[2]), x + 8 + 8 * static_cast<float>(cols + (cols & 1)), py);
    }
  }
};

// A row's word the pack's pictures have no words for (`demos`) in the game's own
// letters (`ClassicPages::word`: Quake's cut from its strips, Quake II's on a tag built from its
// plates), its top left at (x, y) classic px; false when the game has none for it (the caller
// writes it in big glyphs). `lit`: its focused look. `carved_width` is its width in
// classic px, 0 when there is none.
bool carve_word(const ClassicPen& pen, std::string_view id, float x, float y, bool lit = false);
float carved_width(const ClassicArt& art, std::string_view id);

// The modern menu's heading (`head_...`): a word over the rows of one kind.
bool heading_row(const ge::ui::Item& it);
// A row's value as the modern menu writes it: a toggle's On or Off, a slider's number with its
// unit, a pick's words; on a greyed row why it is, in a word.
std::string modern_value(const ge::ui::Item& it);
// The line about the focused row, broken at spaces into at most two of `chars` glyphs.
std::vector<std::string> hint_lines(const ge::ui::Page& page, size_t chars);

// The bare classic screen (no page) on a `width` x `height` screen: scaled and centred.
ClassicLayout classic_screen(int width, int height);
// The same for the art's own screen: Quake II's plates' 320 x 240 (above), else 320 x 200.
ClassicLayout classic_screen(const ClassicArt& art, int width, int height);
// ... and where the page's rows take the room a smaller menu frees (`menu_fill`, page_room.hpp),
// being `needs` classic px taller than the screen's own room for them.
ClassicLayout classic_page_screen(const ClassicArt& art, int width, int height, float needs);
// The glyphs a line across a page's screen holds.
inline size_t line_chars(const ClassicLayout& l) {
  return 38 + static_cast<size_t>(l.more_across / 8);
}
// A screen `tall` classic px high (its 320 x 200 middle drawn on) at `want` screen px a classic
// px, or with `want` 0 at `share` of the largest whole number that fits (rounded, at least 1).
ClassicLayout classic_screen(int width, int height, float tall, float want, float share);
// The 320 x 200 screen at `want` screen px a classic px (0: the largest whole number that fits)
// centred across and standing on the screen's bottom edge, where the HUD draws its status bar:
// the score strip's row 176 covers that bar's row on any window's shape.
ClassicLayout classic_screen_on_foot(int width, int height, float want);
// `s` as a sentence: its first letter a capital, the rest small (a page's title in glyphs).
std::string sentence(std::string_view s);

// The page up laid out on a `width` x `height` screen.
ClassicLayout layout_classic(const ge::ui::Menu& menu, const ClassicArt& art, int width,
                             int height);

// What a reader of the picture would flag: a row off the screen, a label or a value wider than its
// column. Empty when it reads.
std::vector<std::string> classic_problems(const ge::ui::Menu& menu, const ClassicLayout& layout,
                                          int width, int height);

// The page drawn over a darkened game: `t` the seconds the cursor turns by. `live_figure`: the
// setup page's figure is drawn live over it (player_view.hpp), so the pack's still figure is left
// out.
void draw_classic(ge::ui::DrawList& list, const ge::ui::Menu& menu, const ClassicArt& art,
                  const ClassicLayout& layout, double t, bool live_figure = false);

// THE SETUP PAGE'S FIGURE on the classic screen (screen px): its box under the rows, and the
// colour swatches under the box (empty when the page has no colour rows: Quake II's).
struct SetupFigureBox {
  ge::ui::Rect figure, swatches;
};
SetupFigureBox setup_figure_box(const ge::ui::Page& page, const ClassicLayout& layout,
                                const ClassicArt& art);

// How many help pictures the game's look turns through on HELP (`ClassicPages::help_pages`;
// 0: HELP is drawn as words).
int help_pages(const ClassicArt& art);

// A GAME'S OWN PAGE LAYOUTS IN THE CLASSIC LOOK (`OwnLook::classic`, own_look.hpp): a game whose
// pages stood each in a place of their own (Quake II's, games/q2/menu/q2_menu_look.hpp) draws them
// itself in the classic set's pictures, over the game, and hands back the rows' boxes; a page it
// leaves (false) is laid out and drawn above.
struct ClassicPageFrame {
  int width = 0, height = 0;  // the window, px
  double t = 0;               // seconds on the clock, for what blinks and turns
  double shown = 0;           // seconds the page up has been up
  bool soft = false;          // the software renderer's look (`vid_ref soft`): dithered fades
  int help_page = 0;          // the help picture shown, as the arrows turned it
};
// A PAGE'S TITLE (`classic_title`): a settings page's (`list` false: its rows laid out above) or a
// list page's (DEMOS, SERVERS, SELECT GAME: classic_pages.hpp).
struct ClassicBoard;

struct ClassicTitle {
  std::string_view page = {};    // the page's id (`options`, `servers`)
  std::string_view words = {};   // its title in words
  std::string_view carved = {};  // a list page: the row whose cut word stands for it, or empty
  bool list = false;
};
// The page's plaque and title: the game's own (`art.pages->title`), else the shell's: a list
// page's own picture (`list_<page>`) or its words in big glyphs at the top, a settings page's
// words as a sentence in glyphs over the rows; the quit question has none.
void classic_title(const ClassicPen& pen, const ClassicTitle& title);
// The shell's own title alone (what `classic_title` draws with no game's hook).
void classic_shell_title(const ClassicPen& pen, const ClassicTitle& title);

// A SETTINGS ROW'S COLUMNS (`ClassicPages::columns`), classic px: where its label ends, where its
// cursor and its value stand, and the glyphs its value holds. The defaults are the menu's own.
// A row with `line_x` above 0 is a whole line instead (a save slot's comment): its text as it
// stands, from `line_x`, at most `line_chars` glyphs, its cursor at `cursor_x`, no value.
struct ClassicColumns {
  float label_end = 192, cursor_x = 200, value_x = 220;
  size_t value_chars = 12;
  float line_x = 0;
  size_t line_chars = 0;
};

// A QUESTION OF SEVERAL LINES on the quit page (`ClassicPages::question`: a game's own quit text,
// one label whose lines are split by '\n'): the box's top left in classic px and its size in
// glyphs; the text starts a glyph in from the box's left and a glyph down, the answers `gap` px
// under its last line.
struct ClassicQuestion {
  float x = 0, y = 0;
  int columns = 0, lines = 0;
  float gap = 0;
};

struct ClassicPages {
  // The page up drawn, `hits` filled index for index with its items (an empty box: not drawn).
  bool (*draw)(ge::ui::DrawList& list, const ge::ui::Menu& menu, const ClassicArt& art,
               const ClassicPageFrame& frame, std::vector<ge::ui::Rect>* hits);
  // Where the player page's live figure stands in the window (player_view.hpp), px; may be null.
  ge::ui::Rect (*figure)(const ClassicArt& art, const ClassicPageFrame& frame) = nullptr;
  // The page's plaque and title drawn in the game's own places (`classic_title`); may be null.
  void (*title)(const ClassicPen& pen, const ClassicTitle& title) = nullptr;
  // Where a settings page's labels may start at the furthest left (`ClassicLayout::label_left`):
  // right of what the title hook draws down the left; may be null (0: no such edge).
  float (*label_left)(const ClassicArt& art, std::string_view page) = nullptr;
  // A row's word (`carve_word`) in the game's own letters at classic (x, y), `lit` its focused
  // look; false when it has none for the row. May be null (the shell has no letters).
  bool (*word)(const ClassicPen& pen, std::string_view id, float x, float y, bool lit) = nullptr;
  // That word's width, classic px; 0 when it has none. Null with `word`.
  float (*word_width)(const ClassicArt& art, std::string_view id) = nullptr;
  // The game's own scoreboard (scoreboard.hpp); null: the shell's modern board.
  const ClassicBoard* board = nullptr;
  // A settings row's columns on `page` where the game sets them apart (a long value); may be null
  // (every row in the menu's own columns).
  ClassicColumns (*columns)(std::string_view page, const ge::ui::Item& item) = nullptr;
  // The box a quit question of several lines stands in; null: the game has none (a label of
  // several lines on the quit page is laid out as one row).
  const ClassicQuestion* question = nullptr;
  // The setup page's still figure (with no live one) dressed in the rows' shirt `top` and pants
  // `bottom` (`ClassicArt::player_in`), drawn in the game's own frame under the rows, whose last
  // ends at classic y `below`; may be null (the page shows none).
  void (*setup_still)(const ClassicPen& pen, int top, int bottom, float below) = nullptr;
  // How many help pictures `art` holds for HELP, which LEFT and RIGHT turn through; may be null
  // (HELP drawn as words).
  int (*help_pages)(const ClassicArt& art) = nullptr;
  // The set of the glyph sheet the game's menus write their rows, values and lists in: true its
  // second (codes + 128), white then kept for notices and the row that stands out; false its first.
  bool rows_alt = false;
  // The page of the game's that is a picture, not rows (its credits rolling): drawn as the game
  // draws it under Shooter's Edge's own menus too (`cr_menu se`), which would show it empty.
  std::string_view roll_page = {};
};
// `ClassicPages::rows_alt` of the game whose art this is (false with no game's pages).
inline bool rows_alt(const ClassicArt& art) { return art.pages != nullptr && art.pages->rows_alt; }

}  // namespace shooters_edge::menu
