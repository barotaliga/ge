// A SPENT CASE AS ONE EVENT (docs/rendering.md § Cases): the brass or the hull a gun throws, its
// whole flight worked out once, the moment it leaves the gun. `fly_casing` follows it through the
// game's own world (a trace the game hands in) until it lies still, and folds what it did into a
// few ARCS the vertex shader reads back at any moment (render/casings.hpp). A case in the air or on
// the floor costs the CPU nothing after that, and its landings, each with its time and its speed,
// are known at once: the game plays their sounds when their time comes.
//
// - AN ARC is a fall with the air's drag, `place` in closed form: the speed runs toward the fall's
//   own steady one within `tau_s` (2.4 s in air, a hand's breadth of travel in water, so a case
//   under water stops and sinks). The case turns about one axis at one rate through an arc.
// - A BOUNCE keeps the look's `restitution` of the speed into the surface, loses `friction` of the
//   speed along it and deals a new tumble from the seed.
// - THE LAST ARC is a slide on a floor: laid along it, slowing evenly to a stop, short of a wall
//   it would run into and of an edge it would hang over, rocking as it settles.
//
// A case is round, so only the way its long axis points is kept: no roll, no quaternion.
//
// ge:summary A spent case's whole flight solved at the throw: arcs, bounces, the slide, landings
// ge:keywords render casing spent-case shell brass shotgun-hull closed-form flight arcs bounce
// ge:keywords slide rest landing sound casing_looks casing_look fly_casing casing_at casing-trace
// ge:skill render
// ge:test tests/render_casing_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

namespace ge::render {

inline constexpr uint32_t kCasingArcs = 6;  // the last is the slide

struct CasingLook {
  std::string_view id;
  float length_m = 0.05f, radius_m = 0.006f;
  float rim = 1.08f;            // the base's edge against the body's radius
  float neck = 1, neck_at = 1;  // the mouth's radius against the body's; where it narrows (0..1)
  float base = 1;               // the share of its length that is metal, from the base
  float metal[3] = {0.86f, 0.62f, 0.26f};
  float hull[3] = {0.27f, 0.022f, 0.016f};
  float restitution = 0.38f;  // the share of the speed into a surface it keeps
  float friction = 0.28f;     // the share of the speed along it a bounce takes
  float slide_mps2 = 3.2f;    // how fast a sliding one slows
};
std::span<const CasingLook> casing_looks();
const CasingLook* casing_look(std::string_view id);  // null: none by that name

struct CasingThrow {
  const CasingLook* look = nullptr;  // null: the first
  double at[3]{}, vel[3]{};          // m, m/s
  double way[3] = {1, 0, 0};         // its long axis, base to mouth
  double spin[3]{};                  // rad/s about each axis of the level
  double born_s = 0;
  double life_s = 8;  // how long it lies there before it goes
  float scale = 1;    // bigger than life, for a game whose guns are
  bool wet = false;   // thrown under water
  uint32_t seed = 0;
  // The light where it lands, as render/strike.hpp's: whites, and the way most of it comes from.
  float light[3] = {1, 1, 1};
  double toward[3]{};
};

struct CasingTouch {
  double at[3]{}, normal[3] = {0, 1, 0};
  uint32_t face = 0;  // the game's own word for what it met
};
// The first thing the straight way `from`..`to` meets in the game's world: false, nothing.
using CasingTrace = bool (*)(void* world, const double from[3], const double to[3],
                             CasingTouch& touch);

// A touch loud enough to hear.
struct CasingLanding {
  double at_s = 0;
  double at[3]{};
  double speed = 0;  // into the surface, m/s
  uint32_t face = 0;
  uint32_t bounce = 0;  // from 1
};

// casings.wgsl's Arc and Casing.
struct GpuCasingArc {
  float p[3], from_s;  // since the throw
  float v[3], rate;    // rad/s; the slide's: how long it lasts, s
  float way[3], floor_x;
  float axis[3], floor_z;  // the floor under it: its normal's x and z
};
struct GpuCasing {
  GpuCasingArc arcs[kCasingArcs];
  float light[3], born;
  float to[3], share;
  float metal[3], length_m;
  float hull[3], radius_m;
  float rim, neck, neck_at, base;
  float pad, tau_s, over;
  uint32_t arc_count;  // the last one is the slide, unless kCasingFalls
};
static_assert(sizeof(GpuCasing) == 64 * kCasingArcs + 96, "match casings.wgsl's Casing");
inline constexpr uint32_t kCasingFalls = 0x100;  // it met no floor: every arc a fall

struct CasingFlight {
  GpuCasing record;
  CasingLanding landings[kCasingArcs];
  uint32_t landing_count = 0;
  double still_s = 0;  // when it lies still (never: when it is let go)
};
CasingFlight fly_casing(const CasingThrow& t, CasingTrace trace, void* world, double epoch = 0);

// Where the case is `age_s` after its throw and the way it points: what the vertex shader draws.
void casing_at(const GpuCasing& c, double age_s, double at[3], double way[3]);

}  // namespace ge::render
