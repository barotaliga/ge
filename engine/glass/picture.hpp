// A WINDOW'S PAINTED PICTURE READ AS GLASS. A level's window is one small painted texture: streaks,
// an emblem, blood, wires, leads, all of it flat colour. `read_picture` takes it apart into what a
// real pane has, each kind of thing where its own light can find it:
//
// - TINT: the glass's own colour, what light keeps of itself on its way through.
// - COAT: opaque colour lying ON the glass (blood, writing), in its own colour.
// - ETCHED: where the surface is ground or carved (an emblem, a crack, a wire's mesh): it scatters
//   what comes through and glows with the light of both rooms, and it does not mirror.
// - SLOPES: the surface's form, for the carved lines' bevels.
// - STREAKS: dirt that ran down the pane.
//
// And for a window painted on a wall (`Read::painted`), which holds its frame and its leads too:
//
// - GLASS: which parts are glass and which are stone, wood or lead. Each PIECE between the leads
//   is found and set in them a little askew, as a glazier leaves it, so each catches the room at
//   its own angle.
//
// The masks are drawn again `kGrow` times larger with smooth outlines, so a carved line stays a
// line close up. Works in the picture's own values (sRGB); deterministic.
//
// ge:summary A window's painted picture read as glass: tint, paint, etching, slopes, leaded pieces
// ge:keywords glass window picture read_picture etched emblem frosted blood tint streaks leads
// ge:keywords stained-glass piece tilt pillow texture-reading
// ge:skill render textures
// ge:test tests/glass_picture_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

namespace ge::glass {

inline constexpr uint32_t kGrow = 4;  // the maps' texels for one of the picture's, each way

enum class Read : uint8_t {
  clear,    // a pane drawn see-through: all of it is glass
  painted,  // a picture of a window on a solid wall, its frame and leads in it
};

struct Picture {
  uint32_t width = 0, height = 0;  // the maps': kGrow times the picture's
  // rgb: the coat's colour (sRGB), a: how much of it covers.
  std::vector<uint8_t> coat;
  // rg: the slopes across and down the picture (0.5: flat; 0 and 1: `kSteepest`), b: how etched
  // (painted: a number of the piece's own, 0 to 1),
  // a: streaks for a clear pane, the share that is glass for a painted one.
  std::vector<uint8_t> form;
  float tint[3] = {1, 1, 1};  // linear, the brightest channel 1
  uint32_t pieces = 0;        // painted: how many pieces of glass were found
};
inline constexpr double kSteepest = 0.6;  // the slope the form map's ends stand for

// `rgba`: `width` x `height` sRGB texels, row by row from the top; the picture repeats.
Picture read_picture(std::span<const uint8_t> rgba, uint32_t width, uint32_t height, Read how);

}  // namespace ge::glass
