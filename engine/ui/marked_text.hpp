// TEXT WITH COLOUR CODES DRAWN: a line that carries the console's colour codes (console/
// markup.hpp: &cRGB, &r, ^0 .. ^9) measured, cut and drawn as runs, the codes taking no room. The
// console's lines, its notify lines and centre prints, and the HUD's strings all draw through
// here, so a code reads the same wherever its text lands. A code's colour takes the place of the
// text's own ink (its alpha kept); &r gives the ink back.
//
// ge:summary Text with colour codes measured, fitted and drawn as runs, the codes taking no room
// ge:keywords ui marked-text colour-codes color-codes colour-runs tint draw_marked measure fit
// ge:keywords con_colorcodes markup
// ge:skill ui console
// ge:test tests/ui_marked_text_test.cpp
#pragma once

#include <string_view>

#include "console/markup.hpp"
#include "ui/draw.hpp"
#include "ui/font.hpp"

namespace ge::ui {

// The ink a run is drawn in: `own` (the text's own) for the own colour, else the tint's colour
// at the ink's alpha.
Color tint_ink(const console::Tint& tint, Color own);

// The width of `text` as shown: its letters, never its codes.
float marked_advance(const Font& f, float size, std::string_view text,
                     const console::CodeRules& rules);

// The bytes of `text` whose shown letters fit `width` px (a code costs nothing, and one the width
// ends on is taken whole).
size_t marked_fit(const Font& f, float size, std::string_view text, float width,
                  const console::CodeRules& rules);

// `text` drawn from `x` in its colour runs, starting in `start` (the colour a line's earlier rows
// ended in: console::tint_after). Returns the width drawn.
float draw_marked(DrawList& list, const Font& font, float size, float x, float baseline,
                  std::string_view text, Color own, const console::CodeRules& rules,
                  console::Tint start = {});

}  // namespace ge::ui
