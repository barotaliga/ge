// THE CLASSIC LOOK'S SPECKS: how big Quake's and Quake II's renderers drew a particle, as a share
// of the speck the effects throw (2 units across, drawn by the engine as a soft round dot).
//
// - The software renderers drew a speck as a square of whole pixels, opaque: 0x8000 / depth (units
//   in front of the eye), shifted right by 8 less the view's width in 320s (rounded), and held
//   between the width / 320 and the width / 80 pixels (rounded). So it is a few pixels near the eye
//   and never smaller than one 320th of the screen far off.
// - The 3D-card renderers drew a small round dot, about one unit across within 20 units of the eye
//   and growing past them by 0.004 of the depth (5 units across at 1000), so far specks still show.
//
// A view wider than 640 draws the software square as the 640-wide view drew it, scaled up with the
// picture (the pixel match's size): the law in pixels grows by powers of two with the width, so at
// a modern width every speck would be the largest square.
//
// Quake's classic look draws its specks in the pool's square (the middle 5/8 of the quad) and
// Quake II's in the engine's soft dot (full at its middle, gone at its rim): both are drawn 1.6
// times a square's side, the square then exactly the original's and the soft dot covering the same
// area; 1.03 units for the 3D card's dot.
//
// ge:summary The classic renderers' particle size (software squares by depth, the 3D card's dot)
// as a share of the thrown speck
// ge:keywords particles specks classic-look vid_ref software gl speck-size d_pix
// ge:skill classic
// ge:test tests/classic_look_test.cpp
#pragma once

#include <algorithm>
#include <cmath>

namespace ge::classic {

inline constexpr double kThrownSpeckUnits = 2;  // the effects' speck across, units (0.05 m)

// The software renderer's square, in pixels, at `depth_units` in a view `width_px` wide.
inline int soft_speck_pixels(double depth_units, double width_px) {
  const int w = static_cast<int>(width_px);
  const int lo = std::max(1, w / 320);
  const int hi = std::max(1, static_cast<int>(std::floor(width_px / 80.0 + 0.5)));
  const int shift = 8 - static_cast<int>(std::floor(width_px / 320.0 + 0.5));
  const double z = std::max(depth_units, 1.0);
  const long long izi = static_cast<long long>(32768.0 / z);
  const long long pix = shift >= 0 ? izi >> shift : izi << std::min(-shift, 20);
  return static_cast<int>(std::clamp<long long>(pix, lo, hi));
}

// The share of the thrown speck the classic look draws at `depth_units` in front of the eye:
// `software` the software renderer's square in a view `width_px` wide whose focal length is
// `focal_px` (pixels a unit covers one unit away), else the 3D card's dot.
inline double classic_speck_scale(bool software, double depth_units, double width_px,
                                  double focal_px) {
  if (software) {
    const double z = std::max(depth_units, 1.0);
    const double ref = std::min(width_px, 640.0);
    const double focal = std::max(focal_px * ref / std::max(width_px, 1.0), 1e-6);
    const double side = soft_speck_pixels(z, ref) * z / focal;
    return 1.6 * side / kThrownSpeckUnits;
  }
  const double grown = depth_units < 20 ? 1 : 1 + 0.004 * depth_units;
  return 1.03 * grown / kThrownSpeckUnits;
}

// Quake's 3D-card dot as the pool's sharp round dot draws it (world_draw.cpp, Quake's classic look
// under vid_ref gl): the renderer laid each speck on a triangle 1.5 units a side (grown past 20
// units by 0.004 of the depth) whose texture's dot is half of it across, so 0.75 units; the sharp
// dot covers about 0.87 of its quad, so the quad is 0.865 units across, a share of the thrown
// speck.
inline double quake_gl_dot_scale(double depth_units) {
  const double grown = depth_units < 20 ? 1 : 1 + 0.004 * depth_units;
  return 0.865 * grown / kThrownSpeckUnits;
}

}  // namespace ge::classic
