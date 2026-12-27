// A MOUSE POINTER MADE OF A SMALL PICTURE: an item's icon out of a game's status bar, a letter of
// its font or a shape written in code, cut out of its background, leant like an arrow, sized and
// rimmed, drawn anew for each scale a screen may have, so it is as sharp on a high-density one. The
// window shows it as the system's own pointer (platform/window.hpp's `set_pointer_picture`), so it
// never lags the mouse and is there on every page.
//
// THE CELLS STAY SHARP: each pixel of the small picture is a square of whole colour, however far it
// is turned; only the squares' edges are smoothed, as if the picture were enlarged a hundredfold,
// turned, and brought down again. A dark rim round what was cut keeps it readable on any page.
//
// THE CUT is the picture's own alpha and `keep`: the columns kept in each row, as many spans to a
// row as it needs. With no spans, what the alpha shows is kept.
//
// THE HOT SPOT, the point the mouse clicks with, is the corner of the made picture nearest the top
// left (an arrow's tip) unless `tip` names a place in the picture (a cross's middle).
//
// A GAME OFFERS SEVERAL: a list of `PointerArt` and a setting's value; `choose_pointer` says which
// is asked for (0 and any value past the list: the system's arrow).
//
// Pure CPU, and the same bytes on every machine.
//
// ge:summary Makes a mouse pointer of a small picture: cut out, leant, sized, rimmed, hot spot
// ge:keywords pointer cursor mouse-pointer make_pointer pointer_art pointer_picture hot-spot
// ge:keywords cut-out spans tilt rim outline hidpi high-density alternate-images pixel-art icon
// ge:keywords hotspot m_pointer choose_pointer
// ge:skill ui platform
// ge:test tests/ui_pointer_test.cpp
#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <vector>

#include "ui/image.hpp"
#include "ui/paint.hpp"

namespace ge::ui {

// Columns `from` up to but not including `to` of `row` are part of the pointer.
struct CellSpan {
  int row = 0, from = 0, to = 0;
};

// A place in the small picture, in its pixels from its top left (a pixel's middle is at +0.5).
struct CellPoint {
  double x = 0, y = 0;
};

inline constexpr int kMinPointerSize = 12;
inline constexpr int kMaxPointerSize = 128;  // what every system takes as a pointer

struct PointerArt {
  Image picture;
  std::vector<CellSpan> keep;  // empty: all its alpha shows
  double tilt = 0;             // degrees clockwise; below 0 leans an upright picture to the left
  double brightness = 1;       // times each colour
  int size = 56;               // the longest side in logical px, the rim in it
  double rim = 2;              // its width in logical px; 0 none
  Color rim_color = hex(0x0c0a08);
  std::optional<CellPoint> tip;  // the hot spot; not set: the corner nearest the top left
};

// The screens' scales a pointer is drawn for: Windows' own steps, and a Mac's two.
inline constexpr std::array<double, 7> kPointerScales{1, 1.25, 1.5, 1.75, 2, 2.5, 3};

// The pointer for a screen of `scale`: the picture, and its hot spot in it, always inside.
struct PointerSize {
  double scale = 1;
  Image image;
  int hot_x = 0, hot_y = 0;
};

// The pointer at every one of `kPointerScales`, in their order, each `scale` times the first
// (rounded to whole pixels).
struct PointerPicture {
  std::vector<PointerSize> sizes;
  bool empty() const { return sizes.empty(); }
  // The size nearest `scale`, the first when none is made.
  size_t nearest(double scale) const;
};

// The pointer `art` describes; an empty one when nothing of the picture is kept. A few
// milliseconds: make it when it is chosen, not every frame.
PointerPicture make_pointer(const PointerArt& art);

// Which of `offered` a setting's `value` asks for: 1 the first, 2 the second; null for 0, a
// negative value or one past the last, which all mean the system's own arrow.
const PointerArt* choose_pointer(std::span<const PointerArt> offered, int value);

}  // namespace ge::ui
