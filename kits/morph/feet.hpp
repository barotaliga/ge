// A MODEL'S FEET, found once from its frames: which vertices are each foot, and how low that foot
// comes when it stands. A game then asks where a foot is in the pose it draws, and how far it is
// lifted; genres/shooter/footfalls.hpp makes steps of it. No table by model: a person's two feet
// and a beast's four are read off any mesh whose frames keep its vertices, a borrowed player
// model or a mod's monster too.
//
// How they are found (`find_feet`):
// - **The frames that stand.** A dying body lies its whole length on the floor, so only the frames
//   nearly as tall as the model mostly is are read.
// - **The points that tread.** A vertex that comes within a tenth of the body's height of the floor
//   in a fair share of those frames is part of a foot; the floor is each frame's lowest point.
// - **Whose they are.** Left or right by where the vertex keeps on average, so a foot that swings
//   across the middle stays itself; fore or hind when each side's points lie in two bunches along
//   the body.
//
// A model that stands on nothing (one frame, a missile, a thing with no two sides) has no feet.
//
// ge:summary A vertex-animated model's feet found from its frames, and where each is in a pose
// ge:keywords feet foot find_feet foot_in sole lift step footstep stride gait left-right hind paw
// ge:skill morph
// ge:test tests/morph_feet_test.cpp
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace ge::morph {

inline constexpr size_t kMostFeet = 4;

// Which coordinate of a point is which: a model file's own frame (z up, x ahead), or the engine's
// (y up, x ahead).
struct FeetAxes {
  int ahead = 0, side = 1, up = 2;
};
inline constexpr FeetAxes kFileAxes{0, 1, 2}, kEngineAxes{0, 2, 1};

struct Foot {
  std::vector<uint32_t> points;  // its vertices
  float sole = 0;                // its lowest point's height when it stands, the model's units
};
struct Feet {
  std::vector<Foot> feet;  // none: the model has none. Left and right in turn
  float ground = 0;        // the height the model stands at
  float height = 0;        // how tall it stands
};
// The feet of a model whose frames are `frames` (three floats a vertex, the same vertices in each).
Feet find_feet(std::span<const std::span<const float>> frames, const FeetAxes& axes);

// A foot in one pose: the middle of what it treads with, and how far its lowest point is over
// where it stands (0: down), in the model's units.
struct FootPose {
  std::array<float, 3> at{};
  float lift = 0;
};
// Foot `f` where the pose is `a` going over to `b` by `blend` (0: `a`; `b` unread then).
FootPose foot_in(const Feet& feet, size_t f, const float* a, const float* b, float blend,
                 const FeetAxes& axes);

}  // namespace ge::morph
