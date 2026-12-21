// THE SCREEN PIECES every game on this technology draws alike, as the shell's shared console and
// crosshair take them: the crosshair marks a game's packs hold, a picture sampled between its
// texels in repeats, and the console's colours. A game hands in what differs (the drawn size of a
// mark, the colour of the console's foot) and the way it opens a picture from its packs.
//
// - **Crosshair marks**: `gfx/2d/crosshaira.tga`, `crosshairb.tga` and on, read in order until the
//   first that is missing or empty, at most ten (a to j). Their density is the first mark's width
//   over the size the game draws a mark at on its 640 x 480 screen; none read is a false answer.
// - **A picture sampled** at (s, t) counted in whole pictures (1 is one picture across), between
//   the four texels whose centres are nearest, per channel, the picture repeating past its edges.
// - **The console's colours**: lines white; chat green, a team's chat cyan, a whisper magenta,
//   the kind after them green again and the last yellow (console::LineKind's order); the typed
//   line and its cursor white; the completion list black at 0.9 with its lit row dark grey; no
//   band behind notices (the game writes them on its view); the picture held by its top; the
//   cursor the glyph sheet's box cell (11); the foot a 2 px line in the colour the game names.
//   A glyph is half as wide as it is tall (`kConsoleGlyphWidth`).
//
// ge:summary The screen pieces every game on the third technology shares: crosshair marks,
// ge:summary a picture sampled, the console colours
// ge:keywords gen3 crosshair crosshair-marks crosshair-density sample-picture bilinear wrap
// ge:keywords console console-style console-colours glyph-width
// ge:skill gen3
// ge:test tests/gen3_screen_parts_test.cpp
#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "ui/console.hpp"
#include "ui/image.hpp"

namespace ge::gen3 {

// A console glyph's width as a share of its height.
inline constexpr float kConsoleGlyphWidth = 0.5f;

// The console's colours, the foot (the line under the panel) in `edge`.
ui::ConsoleStyle console_style(ui::Color edge);

// Opens the picture at a pack path; nothing when there is none.
using OpenPicture = std::function<std::optional<ui::Image>(const std::string& path)>;

struct CrosshairSet {
  std::vector<ui::Image> marks;
  float density = 0;  // texels of a mark per pixel of the game's 640 x 480 screen
};

// The crosshair marks `open` finds, each drawn over `drawn_px` of the game's screen; false when
// the first is missing.
bool crosshair_marks(const OpenPicture& open, float drawn_px, CrosshairSet& out);

// `img` (any picture of `width`, `height` and RGBA bytes `rgba`) at (s, t) in its own repeats,
// channel `c`, between its four nearest texels.
template <class Picture>
float sample_picture(const Picture& img, double s, double t, int c) {
  const double x = s * img.width - 0.5, y = t * img.height - 0.5;
  const double fx = std::floor(x), fy = std::floor(y);
  const auto wrap = [](int64_t v, int n) { return int(((v % n) + n) % n); };
  const int x0 = wrap(int64_t(fx), img.width), x1 = wrap(int64_t(fx) + 1, img.width);
  const int y0 = wrap(int64_t(fy), img.height), y1 = wrap(int64_t(fy) + 1, img.height);
  const auto at = [&](int tx, int ty) {
    return float(img.rgba[(size_t(ty) * size_t(img.width) + size_t(tx)) * 4 + size_t(c)]);
  };
  const auto ax = float(x - fx), ay = float(y - fy);
  const float top = at(x0, y0) + (at(x1, y0) - at(x0, y0)) * ax;
  const float low = at(x0, y1) + (at(x1, y1) - at(x0, y1)) * ax;
  return top + (low - top) * ay;
}

}  // namespace ge::gen3
