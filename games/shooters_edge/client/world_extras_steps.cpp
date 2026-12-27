// THE STEPS IN THE WATER (world_extras.hpp's step_extras): a ring where each foot comes down.
//
// ge:summary Each step in shallow water sets off its ring: whose feet, how large, how long
// ge:keywords step_extras footfall footstep wade wading ripple ripples ring shallow-water splash
// ge:skill render shooter water
// ge:test tests/shooter_footfalls_test.cpp
#include "shooters_edge/client/world_extras.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

#include "brush/survey.hpp"
#include "shooters_edge/client/world_extras_internal.hpp"
#include "shooters_edge/client/world_fx.hpp"
#include "water/wake.hpp"

namespace shooters_edge::client {

namespace {

namespace br = ge::brush;
namespace sh = ge::shooter;

// A person's weight as the box round him has it (m^3): any other figure's step is this much larger
// or smaller. Never less than a rat's, never more than a giant's.
constexpr double kPersonBoxM3 = 0.9, kLeast = 0.1, kMost = 6;

// Whether the map has floor under the soles of `f`, at its middle or a step to a side of it (it
// may stand on a ledge's edge). A lift or a bridge is not the world's: footfalls.hpp sees those by
// the height that stays.
bool floor_under(const br::Map& map, const FigureBox& f) {
  constexpr float kUnderUnits = 3, kAsideUnits = 12;
  const float x = float(0.5 * (f.lo[0] + f.hi[0]) / br::kUnitM);
  const float y = float(0.5 * (f.lo[2] + f.hi[2]) / br::kUnitM);
  const float z = float(stands_at(f) / br::kUnitM) - kUnderUnits;
  constexpr float kRound[5][2] = {{0, 0}, {1, 0}, {-1, 0}, {0, 1}, {0, -1}};
  return std::ranges::any_of(kRound, [&](const float(&r)[2]) {
    const float p[3] = {x + r[0] * kAsideUnits, y + r[1] * kAsideUnits, z};
    return br::cell_at(map, p) == br::Cell::solid;
  });
}

// The ring a foot sets off: what it pushes aside grows with its speed and its owner's weight, and
// less of it reaches the surface from further under.
ge::water::Ring ring_of(const sh::Footfall& f, double weight, double deep, int body, double t_s) {
  // A person's: at a walk, and more for each m/s; a landing's for each m/s of the fall. Set by eye:
  // a ring that reads as one in a dark hall from a running player's own height, five metres off.
  constexpr double kStepM3 = 0.045, kPaceM3 = 0.022, kFallM3 = 0.06, kMostM3 = 0.3;
  constexpr double kFootM = 0.24, kLandM = 0.38;  // how far across the source is
  constexpr double kDeepM = 0.45;                 // this deep, e^-1 of it is left
  constexpr double kLifeS = 2.6, kLandLifeS = 4;
  constexpr double kLean = 0.15;  // a step kicks the water ahead of it
  const bool lands = f.fall > 0;
  const double push =
      std::min(kMostM3, lands ? kFallM3 * f.fall : kStepM3 + kPaceM3 * std::min(f.speed, 12.0));
  return {.x = f.at[0],
          .z = f.at[2],
          .t0 = t_s,
          .volume = push * weight * std::exp(-deep / kDeepM),
          .size = (lands ? kLandM : kFootM) * std::cbrt(weight),
          .body = body,
          .lean_x = lands ? 0 : kLean * f.way[0],
          .lean_z = lands ? 0 : kLean * f.way[1],
          .life = lands ? kLandLifeS : kLifeS,
          .edge = 1};
}

}  // namespace

void step_extras(WorldExtras& x, std::span<const FigureBox> figures, const FxFrame& fx,
                 double t_s) {
  // A leap that has just made its own ring going through the surface makes no other on the floor.
  constexpr double kSameLeapS = 0.35;
  if (!x.on->water) {
    x.steps = {};
    return;
  }
  thread_local std::vector<sh::WalkingBody> bodies;
  bodies.clear();
  for (const FigureBox& f : figures) {
    if (f.crate) continue;
    bodies.push_back({.id = f.entity,
                      .at = {0.5 * (f.lo[0] + f.hi[0]), stands_at(f), 0.5 * (f.lo[2] + f.hi[2])},
                      .height = std::max(0.3, double(f.hi[1]) - stands_at(f)),
                      .floor = x.scene != nullptr && floor_under(x.scene->map, f),
                      .feet = std::span(f.foot).first(size_t(f.foot_count)),
                      .person = f.player,
                      .told = f.own_eyes && !fx.body.on ? fx.own_steps : -1});
  }
  sh::step_footfalls(x.steps, bodies, t_s, x.landed);
  for (const sh::Footfall& step : x.landed) {
    const auto f = std::ranges::find(figures, step.id, &FigureBox::entity);
    const int body = water_round(x, step.at[0], step.at[2], stands_at(*f), f->hi[1]);
    if (body < 0) continue;
    const double deep = x.world.world.bodies[size_t(body)].level - stands_at(*f);
    if (deep <= 0) continue;
    const auto swim = std::ranges::find(x.swims, step.id, &WorldExtras::Swim::entity);
    if (step.fall > 0 && swim != x.swims.end() && t_s - swim->through < kSameLeapS) continue;
    const double box =
        double(f->hi[0] - f->lo[0]) * double(f->hi[1] - f->lo[1]) * double(f->hi[2] - f->lo[2]);
    const double weight = f->player ? 1 : std::clamp(box / kPersonBoxM3, kLeast, kMost);
    ring_across(x, ring_of(step, weight, deep, body, t_s));
  }
}

}  // namespace shooters_edge::client
