// A FIGURE AS THE LIQUIDS MEET IT: the box round a drawn model (world m), what it is made of and,
// for a body lying down, the pieces of its length. The water rings round the box
// (world_extras.hpp's swim_extras); a slime eats at the pieces (acid_things.hpp), so a limp body
// lying half in it is eaten along the half that is.
//
// ge:summary A drawn figure's box, matter and lying pieces, for the liquids round it
// ge:keywords figure-memo
// ge:keywords figure-box figure_part measure_figure matter lying-body limp-body pieces liquid
// ge:skill shooter render
// ge:test tests/shooters_edge_acid_things_test.cpp
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "shooter/footfalls.hpp"
#include "water/contacts.hpp"

namespace shooters_edge::client {

inline constexpr int kFigureParts = 4;  // the pieces a lying body is cut into, at most

// A piece: its middle on the plan, how wide it is about it, and its lowest and highest points (m).
struct FigurePart {
  float x = 0, z = 0, radius = 0;
  float lo = 0, hi = 0;
};

struct FigureBox {
  int entity = 0;
  bool player = false;  // the players' own figure (a person, his weight and his strokes)
  bool crate = false;   // a box item (ammunition, health) or a small thing: it rings no water
  float lo[3] = {0, 0, 0}, hi[3] = {0, 0, 0};
  // Its own place, world m: where the game says it is, which its pose's swinging arms do not move
  // as they move the box. None (`placed` false): the box's middle.
  bool placed = false;
  double place[3] = {0, 0, 0};
  // What it is made of; none: a picture of something (smoke, a flash), which touches nothing.
  std::optional<ge::water::Matter> matter = ge::water::Matter::flesh;
  int parts = 0;  // of `part`: 1 for what stands or is small, more along a lying body
  std::array<FigurePart, kFigureParts> part{};
  // Where its feet are in the pose drawn, when its model has any (morph/feet.hpp), and the height
  // it stands at (world y, m) however far it lifts them; none: its lowest point.
  int foot_count = 0;
  std::array<ge::shooter::BodyFoot, ge::shooter::kMostBodyFeet> foot{};
  float stands_at = 0;
  bool own_eyes = false;  // the player whose eyes the picture is seen from: his body is not drawn
};

// `box`'s bounds and pieces off the figure's points as drawn (world m, three floats a point), each
// weighing in the figure's length as often as `corners` (its triangles') names it, one named by
// none left out; no corners: each once. False, `box` untouched, when there are none.
bool measure_figure(std::span<const float> points, FigureBox& box,
                    std::span<const uint32_t> corners = {});

// The height `f` stands at, world y (m).
inline float stands_at(const FigureBox& f) { return f.foot_count > 0 ? f.stands_at : f.lo[1]; }

// THE BOXES KEPT: this frame's figures and how each stood (`now`), and the frame before's (`was`).
// A figure standing exactly as it did has the box it had.
struct FigureMemo {
  struct Stand {
    int entity = 0;
    const void* kind = nullptr;              // the model it is drawn as
    const float *a = nullptr, *b = nullptr;  // the frames it is between, `f` of the way
    float f = 0;
    std::array<float, 3> at{}, angles{};
    bool operator==(const Stand&) const = default;
  };
  struct Kept {
    Stand stand;
    FigureBox box;
  };
  std::vector<Kept> was, now;
  size_t next = 0;  // where in `was` the next is likeliest: figures come in the same order
  const FigureBox* find(const Stand& s);
};

// A small thing at `at` (world m), `radius` m about it: a body's piece, a bolt.
FigureBox small_figure(int entity, const double at[3], double radius, ge::water::Matter matter);

}  // namespace shooters_edge::client
