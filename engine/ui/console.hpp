// THE DROP-DOWN CONSOLE DRAWN: the console's model (console/view.hpp) turned into this frame's
// draw list, so the CPU raster (the `console` lab) and the GPU pass (M22b) draw it alike. Down,
// it is a panel from the top of the screen at the view's cover, on the con_bg* background (a
// gradient, an optional image over it), its lines coloured by kind with the newest just over the
// input line; the input line holds `] `, the typed text, the hint (the rest of the name Tab would
// take, dim) and the cursor; the suggestions hang under the panel's edge with the selected row
// lit. Up, only the notify lines show, each on a dark band at the top left, and under them the
// chat line while a `messagemode` has it open (its prompt in the route's colour, the text, the
// cursor).
//
// WHAT RUNS IN THE BACKGROUND (core/busy.hpp) stands at the panel's top right while it is down, a
// row a job, the oldest first: its few words, a bar and the share done; a job that cannot say how
// far it is has a bar with a piece going to and fro. No game wires it; with no job nothing is
// drawn, and one shorter than half a second never shows. `ConsoleStyle::busy` stands in for the
// process's list (labs and tests).
//
// Sizes are at a 720 px tall reference and scale with the target's height, so a console reads
// the same on every screen. The look is a `ConsoleStyle` a game sets; nothing here is Fall
// Line's. The text is in con_font's charset (ui/charset_font.hpp; mono by default), or the
// style's font when it names one, or the built-in UI font when con_font names no charset.
//
// ge:summary The drop-down console as a draw list: panel, background, lines, input, hint, list
// ge:keywords ui console draw drop-down panel notify suggestion hint cursor scrollback chat-line
// ge:keywords con_bgalpha centre-print centerprint background-jobs busy progress-bar work-list
// ge:skill ui console
// ge:test tests/ui_console_test.cpp
#pragma once

#include <array>
#include <optional>
#include <string_view>
#include <vector>

#include "console/view.hpp"
#include "core/busy.hpp"
#include "ui/draw.hpp"
#include "ui/image.hpp"
#include "ui/paint.hpp"

namespace ge::ui {

class Font;

struct ConsoleStyle {
  const Font* font = nullptr;  // null: con_font's charset (the UI font when it names none)
  // At the 720 px reference.
  float text_px = 18, row_px = 22, margin_px = 12, edge_px = 2;
  // One colour a line kind, in console::LineKind's order.
  std::array<Color, 8> kinds{hex(0xc8c8c8), hex(0xffffff), hex(0x78e678), hex(0x6ed2ff),
                             hex(0xf08cf0), hex(0xc8e6a0), hex(0xfadc5a), hex(0xffa046)};
  Color input = hex(0xffffff);
  Color hint = hex(0x78829a);
  Color cursor = hex(0xffffff);
  Color edge = hex(0xfadc5a);
  Color list_fill = hex(0x10141c, 0.92f);
  Color list_lit = hex(0x3c5078);
  Color list_name = hex(0xdce1eb);
  Color list_detail = hex(0x828ca0);
  Color notify_band = hex(0x10141c, 0.55f);
  Color selection = hex(0x5a78b4, 0.6f);  // the text selected by the mouse, behind its letters
  float cursor_blink_s = 0.5f;            // half a period; 0: always on
  // The cursor as a glyph of the font, a box over the letter it stands at (a game's glyph sheet
  // names its own cell). 0: con_font's charset's block (charset::Sym::block), and a thin bar in
  // the UI font, which has no such glyph.
  int cursor_glyph = 0;
  // Where the image is held as it covers the panel, 0 its top to 1 its bottom: 1 slides a
  // full-screen picture down with the panel, its foot at the panel's edge (a classic console).
  float image_focus_y = 0.5f;
  // The foot's bar from the font's own pieces, a classic glyph sheet's cells 128 to 131 (the left
  // end, the middle, the right end and the knob), in place of the drawn rectangles.
  bool bar_glyphs = false;
  // The background jobs listed at the top right; null: the process's own (core::busy_rows).
  const std::vector<core::BusyRow>* busy = nullptr;
};

// Where the point `x, y` (px, on a target `width` by `height` px drawn by draw_console with
// `style`) falls in the scrollback's text: a line and a letter, for selecting it with the mouse.
// A line too long for the panel wraps onto the rows under it, as drawn. Above the page its first
// row's start, below it its last row's end; none while the console is closed or has no lines.
std::optional<console::TextSpot> console_spot(const console::ConsoleView& view,
                                              const ConsoleStyle& style, int width, int height,
                                              float x, float y);

// SELECTING WITH THE MOUSE, a frame at a time: `down` the button held at (x, y) px on a target
// `width` by `height` px. Pressed on the panel it starts a selection, dragged it moves its end, let
// go it keeps it; pressed below the panel it clears it. `held` is the caller's: whether it was
// down.
void select_with_pointer(console::ConsoleView& view, const ConsoleStyle& style, int width,
                         int height, float x, float y, bool down, bool& held);

// The console as it stands, into `list` (begun at the target's size). `image` is the game's
// console picture, loaded by the caller (null: the gradient alone). `time_s` blinks the cursor.
void draw_console(DrawList& list, const console::ConsoleView& view, const ConsoleStyle& style = {},
                  const Image* image = nullptr, double time_s = 0);

// A CENTRE PRINT in the console's own letters: `text`'s lines ('\n' between) each centred across
// the target, the first `top_share` of the way down, in the font and at the size draw_console
// writes its notify lines in (the style's font, else con_font's charset, else the UI font; at
// con_scale), with no band and no shadow, so a level's words read as crisply as the console's.
// Draw it before draw_console, so the console comes down over it.
void draw_console_centre(DrawList& list, const console::ConsoleView& view,
                         const ConsoleStyle& style, std::string_view text, float top_share = 0.35f);

}  // namespace ge::ui
