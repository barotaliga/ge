// A FACE THAT CAN MOVE, on a model that was made without one: a few flat triangles with eyes, brows
// and a mouth painted on them. Whoever has the model says where those are (`Marks`, seven points on
// its surface at rest); this cuts the front of the head into triangles small enough to bend
// (`make_face`), works out where an expression (face/expression.hpp) slides every one of their
// corners (`bend`), and puts the result on any frame of the model's animation (`pose`).
//
// - THE PAINT MOVES WITH THE SKIN. A corner keeps its place in the picture and slides over the
//   model's own surface, so a painted mouth curves and a painted lid comes down over a painted eye,
//   while the head keeps its shape. What leaves the surface (a jaw that drops, a cheek that
//   bunches) is a `push` on top, in the face's own directions, which turn with the head.
// - ANY ANIMATION. Where a corner lands is kept as three of the model's own vertices and their
//   shares, so a frame of a vertex animation, or a skinned pose, carries the face with no marks of
//   its own. `bend` is for when the expression changes, `pose` for every frame.
// - THE MOUTH OPENS along the line between its corners: the skin is cut there, and behind it lies a
//   dark mouth with a row of teeth (`Patch::inside`, coloured, no picture), hung from both lips.
// - WHAT HE WEARS STAYS WHOLE. A piece of the model that is not joined to the skin the marks lie on
//   (a cigar, glasses, a feather) is carried by the skin it touches and never bent.
// - NO CRACKS. Every decision (is an edge cut, where does a corner go) is made from places alone,
//   never from an index, so two corners at one place on a picture's seam stay at one place. With no
//   expression every corner lies on the model's own triangles.
//
// Lengths are in the model's units; inside, one unit is the distance between the eyes' middles.
// Deterministic, no GPU, no platform; `pose` allocates nothing once its outputs have their size.
//
// ge:summary A painted face on a model of few triangles cut fine, bent by an expression, posed
// ge:keywords face expression smile squint blink eyelid brow mouth teeth marks landmarks
// ge:keywords subdivide tessellate warp skin slide vertex-animation make_face bend pose lip
// ge:skill movie
// ge:test tests/face_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "core/quat.hpp"
#include "face/expression.hpp"

namespace ge::face {

using core::Vec3;

// Where a face is on a model at rest, on its surface, the model's units. Pairs are HIS left, then
// his right.
struct Marks {
  Vec3 eye[2];    // an eye's middle
  Vec3 mouth[2];  // the mouth's corners
  Vec3 chin;      // the chin's tip
  // Shares of the distance between the eyes: an eye's half width and half height as painted, and
  // how high over its middle the brow is.
  double eye_wide = 0.26, eye_high = 0.13, brow = 0.32;
  // How far a painted mouth's middle lies over (or under, negative) the line between its corners,
  // the same share: one painted with a droop is cut along the droop.
  double lip = 0;
  bool opens = true;  // false: nothing is cut (a visor, a beak, a mouth painted open)
};

// A model as it stands: xyz a vertex, uv two a vertex, three indices a triangle.
struct Skin {
  std::span<const float> positions;
  std::span<const float> uv;
  std::span<const uint32_t> indices;
};

// One corner of the finer model: three of the model's vertices, their shares, and how far off the
// surface it stands, in the face's own units (to his left, up, out).
struct Landing {
  uint32_t of[3] = {0, 0, 0};
  float share[3] = {1, 0, 0};
  float push[3] = {0, 0, 0};
  float tilt[2] = {0, 0};  // what a push does to the normal: to his left, up
};

struct Patch {
  std::vector<Landing> at;         // a corner each
  std::vector<float> uv;           // two a corner
  std::vector<uint32_t> indices;   // the whole model's triangles, the face's cut fine
  std::vector<uint32_t> triangle;  // which of the model's triangles each came from
  // What the paint has no picture of: the inside of an open mouth, and for each eye its lashes when
  // shut and its ball when opened wide, turned well aside or open while the other winks. Corners
  // kept the same way, three bytes of colour each. For one face always as many corners, in the same
  // order, with the same colours and triangles, `Face::rest` included: what does not show is folded
  // onto one point under the skin. So a game can take all but the places once.
  std::vector<Landing> inside;
  std::vector<uint8_t> inside_rgb;
  std::vector<uint32_t> inside_indices;
};

struct Face {
  Marks marks;
  double unit = 1;            // between the eyes, the model's units
  Vec3 side, up, out;         // the face's own directions, unit: to his left, up, out of the face
  Vec3 middle;                // between the eyes
  uint32_t vertices = 0;      // of the model
  std::vector<float> place;   // xyz a corner at rest in the face's own units (side, up, out)
  std::vector<uint8_t> half;  // a corner on the mouth's line: 1 the upper lip's, 2 the lower's
  std::vector<int> worn;      // a vertex of the model: -1 skin, or which of `pieces` it is in
  std::vector<Vec3> pieces;   // where each touches the skin, the face's units
  Landing hold[4];  // the eyes' middles, the mouth's middle and the chin: what the head turns by
  bool mirrored = false;  // side x up points into the head
  Patch rest;
  // The model's triangles a corner may land on: their vertices and places in the face's units.
  std::vector<uint32_t> ground;
  std::vector<float> ground_at;  // nine a triangle
};

// The face cut out of a model. False with what is wrong with the marks. `fine` is the longest edge
// left near the eyes and mouth, a share of the distance between the eyes.
bool make_face(const Skin& skin, const Marks& marks, Face& face, std::string& error,
               double fine = 0.07);

// The face with an expression on it. `out` may be last time's: its memory is used again.
void bend(const Face& face, const Expression& expression, Patch& out);

// The face's directions and unit on a frame of the model.
struct Turned {
  Vec3 side, up, out;
  double unit = 1;
};
Turned turned(const Face& face, std::span<const float> frame);

// The corners on a frame of the model: xyz each into `positions` and, smooth over the surface, into
// `normals`. `frame` is the whole model's vertices, `frame_normals` theirs.
void pose(const Turned& turned, std::span<const Landing> at, std::span<const float> frame,
          std::span<const float> frame_normals, std::vector<float>& positions,
          std::vector<float>& normals);

}  // namespace ge::face
