// WHAT ONLY THE SKY STANDS BEFORE: whether a thing of a map is seen by nothing but a line through
// a sky face.
//
// A 38 map's sky hides none of the map (towers rise through it, and the original drew it last), so
// the modern look sets its faces behind all else. The rooms beyond it are not drawn, for the map's
// visibility leaves them out or their walls turn their backs, but a door, a lift, a sign or an item
// in one has no such wall of its own: it stood in the open sky. `hides` says so of a thing's box:
// from the eye, the first solid met on the way to its middle is a sky's, and no corner is in sight.
//
//   SkyScreen screen(map);
//   if (screen.any() && screen.hides(eye, lo, hi)) ...  // map units
//
// A VOLUME (`hides_air`: a fog's box) has no surface to be met, and the sky's picture is drawn with
// all the air between: a fog in a room beyond the sky tints the sky in front of it. It is hidden
// when no line of a lattice through it is clear and half of them at least met a sky first.
//
// Most boxes cost one line: a thing in sight, or behind a wall, is settled by its middle.
//
// ge:summary Whether a thing's box lies wholly behind a map's sky faces as the eye sees it
// ge:keywords sky-screen hides hides_air fog-behind-the-sky
// ge:keywords behind-the-sky seen-through-the-sky door item brush-trace
// ge:skill brush
// ge:test tests/brush_sky_screen_test.cpp
#pragma once

#include <cstdint>

#include "brush/map.hpp"
#include "brush/trace.hpp"

namespace ge::brush {

class SkyScreen {
 public:
  explicit SkyScreen(const Map& map);
  bool any() const { return any_; }  // the map has a sky face, and brushes to meet
  // `lo` and `hi` the thing's box; all in map units.
  bool hides(const float eye[3], const float lo[3], const float hi[3]);
  bool hides_air(const float eye[3], const float lo[3], const float hi[3]);
  const Map& map() const { return tracer_.map(); }

 private:
  enum class Met : uint8_t { nothing, sky, wall };
  Met met(const float eye[3], const float at[3]);
  BrushTracer tracer_;
  bool any_ = false;
};

}  // namespace ge::brush
