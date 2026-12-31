// A MENU LAID OUT AND DRAWN: the model (menu.hpp) as a column of slabs over a backdrop
// (background.hpp), the way most games' front doors look: the game's name large at the top of
// the column, the items under it, the focused one lit in the accent colour with a highlight that
// glides to it, its hint under the column, the controls' help and the build's stamp in the
// bottom corners.
//
// LAYOUT is responsive, decided from the screen's shape, never from a device list:
//   - landscape: the column stands to one side (`MenuStyle::side`), centred down the screen,
//     at most `column_width` (and 46% of the screen) wide, leaving the rest to the backdrop's
//     subject;
//   - portrait: the column runs the screen's width inside its margins, anchored low, so the top
//     of the screen shows the backdrop (a phone held upright).
// Sizes are given at a 720 px tall reference and scaled to the screen; a page that would not fit
// closes its slabs up, then is scaled down, as far as its words stay readable (`kFitShare`).
// Everything stays inside `safe` (a notch, rounded corners).
//
// A PAGE STILL TOO LONG scrolls at a size that reads well (`kScrollShare`): the title and the hint
// stay where they are, the rows from the page's `shown_from` that fit stand between them, moved
// only as far as the focus needs (with the heading over it), and an arrow stands at each end that
// has more. One column that scrolls, never two: the other half of the screen is the backdrop's and
// the focused item's picture's, and left and right change a value. `items` stays index for index
// with the page's items: a row out of sight has an empty box (no width, no height) at the end it is
// past, which nothing hits or draws.
//
// THE PLAYER'S SIZE (`MenuStyle::size`, menu_size.hpp) scales everything drawn, the small print
// too. With `fill` the page still has the whole screen: more rows stand before it scrolls and the
// column keeps the width it had at size 1, so values get the room the smaller words leave. Without
// it the page is the size-1 page made smaller, in the middle of the screen. The size is the one the
// player asked for down to where a long page's words stop being readable; there it scrolls instead.
//
// An advanced row the menu does not show (`Menu::shown`) takes no room; its box is empty.
//
// `layout_problems` names what a reader of a screenshot would flag: an item's words wider than
// its slab, a slab off the screen or out of the safe area, two slabs overlapping. The `menu` lab
// fails on any of them at every reference viewport.
//
// ge:summary A menu laid out (landscape column, portrait sheet) and drawn: slabs, focus, hints
// ge:keywords ui menu view layout responsive landscape portrait column slab focus highlight
// ge:keywords long-page scroll scrolling rows-in-sight more-mark readable smallest-size
// ge:keywords menu_scale menu_fill menu_padding menu_align
// ge:keywords hint footer help logo safe-area scale style theme accent animation glide
// ge:skill ui
// ge:test tests/ui_menu_test.cpp
#pragma once

#include <string>
#include <vector>

#include "ui/background.hpp"
#include "ui/draw.hpp"
#include "ui/font.hpp"
#include "ui/menu.hpp"
#include "ui/menu_size.hpp"

namespace ge::ui {

struct MenuStyle {
  const Font* title_font = nullptr;  // none: ui_font(semibold)
  const Font* item_font = nullptr;   // none: ui_font(semibold)
  const Font* small_font = nullptr;  // none: ui_font(medium)

  std::string logo;    // the root page's title (the game's name), drawn large
  std::string help;    // bottom left: the controls ("ENTER SELECT   ESC BACK")
  std::string footer;  // bottom right: the build's stamp
  std::string on = "ON", off = "OFF";

  Side side = Side::left;  // landscape: where the column stands (left or right)

  // At the 720 px reference.
  float logo_size = 72, title_size = 40, item_size = 30, prominent_size = 38, small_size = 19;
  float item_height = 52, prominent_height = 72, gap = 8, radius = 6;
  float column_width = 440, margin = 64, pad = 20;
  float tracking = 1.5f;  // letter spacing of the slabs' words, px at the reference

  MenuSize size;  // the player's menu_scale, menu_fill, menu_padding and menu_align

  Color text = hex(0xffffff);
  Color text_dim = hex(0xffffff, 0.68f);
  Color text_disabled = hex(0xffffff, 0.32f);
  Color text_focus = hex(0xffffff);
  Color slab = hex(0x0b1622, 0.55f);
  Color slab_border = hex(0xffffff, 0.10f);
  Color accent = hex(0xd8312b);  // the focused slab
  Color accent_hi = hex(0xf0533f);
  Color track = hex(0xffffff, 0.22f);  // a slider's track
  Color shadow = hex(0x000000, 0.45f);
};

// The size a page too long for the screen scrolls at: this share of the screen's scale, never under
// `kLeastScale` (an item's words 18 px). A page shrinks to fit down to `kFitShare` of that size (20
// plain rows on a landscape screen) before it scrolls: a row or two hidden for letters a little
// larger is no gain.
inline constexpr float kScrollShare = 2.0f / 3.0f, kLeastScale = 0.6f, kFitShare = 0.885f;

struct MenuLayout {
  int width = 0, height = 0;
  bool portrait = false;
  float scale = 1;        // the column's: the screen's, shrunk when a long page needs it
  float squeeze = 1;      // the share of the slabs' slack kept (1: the style's heights)
  float print_scale = 1;  // the hint's, the help's and the footer's: the screen's, never shrunk
  Rect safe;
  Rect column;                  // the title and the items
  Rect title;                   // the logo or the page's title
  std::vector<Rect> items;      // index for index with the page's items; empty: out of sight
  Rect more_above, more_below;  // the arrows' places, each empty unless rows hide past that end
  Rect hint;
  Rect help, footer;
  Rect preview;  // where the focused item's picture stands: beside the column, or above it
};

// `safe` empty: the whole screen.
MenuLayout layout_menu(const Menu& menu, int width, int height, const MenuStyle& style,
                       Rect safe = {});

// What is wrong with a layout, each a sentence naming the item and what to change; empty when
// it reads.
std::vector<std::string> layout_problems(const Menu& menu, const MenuLayout& layout,
                                         const MenuStyle& style);

// The view's animation between frames: the highlight gliding to the focus, a page fading and
// sliding in when it opens. Stepped by the caller's frame time, so a recorded run draws the same.
class MenuView {
 public:
  void frame(const Menu& menu, const MenuLayout& layout, double dt_s);
  // Settles every animation where it is going (a still with nothing in motion).
  void settle(const Menu& menu, const MenuLayout& layout);
  void draw(DrawList& list, const Menu& menu, const MenuLayout& layout,
            const MenuStyle& style) const;

  float page_in() const { return page_in_; }
  // The highlight's box now (it glides to the focused item's).
  Rect highlight() const { return glow_; }

 private:
  std::string page_;
  float page_in_ = 1;  // 0 when a page has just opened, 1 when it is in
  Rect glow_;          // the highlight's box now
  bool placed_ = false;
};

}  // namespace ge::ui
