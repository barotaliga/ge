// What a teleporter's water is told (games/shooters_edge/client/effects/world_fx_portals.cpp): who
// came out of one, and the ways of what flew through it, its last way running on past where it
// ended.
//
// ge:summary Tests what stirs a teleporter's water: who came out of one, what flew through it
// ge:keywords test came_through teleporter portal water world-fx step_fx_portals missile
// ge:skill shooter testing
#include "check.hpp"
#include "core/math.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/effects/world_fx_internal.hpp"

namespace cl = shooters_edge::client;

namespace {

// A teleporter's face at x = 0 facing +x, two metres high.
ge::glass::Plan one_face() {
  ge::glass::Plan plan;
  ge::glass::Sheet s;
  s.kind = ge::glass::Kind::portal;
  s.middle = {0, 1, 0};
  s.normal = {1, 0, 0};
  s.across = {0, 0, 1};
  s.up = {0, 1, 0};
  s.half[0] = 0.8, s.half[1] = 1;
  plan.sheets.push_back(s);
  return plan;
}

}  // namespace

// Who arrives before it looking away came out of it; who looks at it from as far off, or arrives
// out of its reach, did not.
TEST(who_arrives_with_a_teleporter_at_his_back_came_out_of_it) {
  const ge::glass::Plan plan = one_face();
  cl::PortalCrossing c;
  const double off[3] = {2.5, 0.8, 0.3}, by[3] = {0.6, 0.8, 0}, far[3] = {5, 0.8, 0};
  CHECK(cl::came_through(plan, off, 0, c));  // yaw 0 looks along +x
  CHECK(c.leaving && c.at[0] == 0 && c.at[2] == 0.3 && c.way[0] > 1);
  CHECK(!cl::came_through(plan, off, ge::core::kPi, c));
  CHECK(cl::came_through(plan, by, ge::core::kPi, c));
  CHECK(!cl::came_through(plan, far, 0, c));
}

TEST(a_missiles_last_way_runs_on_past_where_it_ended) {
  const ge::glass::Plan plan = one_face();
  cl::WorldModels models;
  models.portals = &plan;
  cl::FxState s;
  s.models = &models;
  cl::FxFrame out;
  cl::Missile rocket;
  rocket.entity = 7;
  rocket.rocket = true;
  rocket.origin = {100, 0, 40};
  cl::step_fx_portals(s, 1, {&rocket, 1}, out);
  CHECK(out.portals.shots.empty());
  rocket.origin = {80, 0, 40};
  cl::step_fx_portals(s, 1.02, {&rocket, 1}, out);
  CHECK(out.portals.shots.size() == 1);
  CHECK(out.portals.shots[0].weight > 1);
  CHECK(out.portals.shots[0].from[0] > out.portals.shots[0].to[0]);
  const double last = out.portals.shots[0].to[0];
  out.portals.clear();
  cl::step_fx_portals(s, 1.04, {}, out);
  CHECK(out.portals.shots.size() == 1);
  CHECK(out.portals.shots[0].from[0] == last && out.portals.shots[0].to[0] < last - 0.1);
  // Nothing at all where the teleporters are no water.
  out.portals.clear();
  models.portals = nullptr;
  cl::step_fx_portals(s, 1.06, {&rocket, 1}, out);
  CHECK(out.portals.shots.empty() && s.portals.flown.empty());
}
