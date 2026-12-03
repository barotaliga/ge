// A THIRD-FAMILY MODEL BETWEEN TWO FRAMES, worked out on the CPU as the family's own renderer
// did, for a picture that must match it to the pixel: every vertex's place and the direction
// its light is worked out from.
//
//   morph::Blended mesh;
//   morph::blend_frames(model, before, frame, back, &mesh);   // back: how much of `before` shows
//
// - **The frames asked for** are the model's own or neither: when either is outside the model,
//   both are its first.
// - **On one frame** (the two are the same, or nothing of the older one shows) a vertex stands
//   where the frame puts it and its direction is the packed normal opened (`unpack_normal`), as
//   the table gives it: a little off unit length.
// - **Between two** a place is the older one's times `back` plus the newer one's times the
//   rest; a direction is the two opened ones blended the same way and then brought to unit
//   length by the quick inverse root (`quick_inverse_root`: one step of Newton's from a guess
//   made on the number's bits), so it too is a little off.
//
// Every number is a 32-bit float worked in the order written.
//
// ge:summary A third-family model blended between two frames on the CPU: places and directions
// ge:keywords blend blend_frames backlerp frame-blend md3 third-family packed-normal
// ge:keywords quick_inverse_root cpu-skin classic-picture
// ge:skill morph
// ge:test tests/morph_blend_test.cpp
#pragma once

#include <vector>

#include "morph/model.hpp"

namespace ge::morph {

struct Blended {
  std::vector<float> positions;   // xyz a vertex, the model's units
  std::vector<float> directions;  // xyz a vertex
};

// One over the square root of `v`, roughly (within a fifth of a percent).
float quick_inverse_root(float v);

// `m` between frames `before` and `frame`, `back` of the older one showing (0 .. 1).
void blend_frames(const Model& m, int before, int frame, float back, Blended* out);

}  // namespace ge::morph
