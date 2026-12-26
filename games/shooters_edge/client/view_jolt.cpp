// See view_jolt.hpp.
//
// ge:summary v_jolt: a game's blasts, blows and hard landings handed to the jolt on its view
// ge:keywords v_jolt view-jolt jolt_view knock_blow knock_landing blast_on blow_has_place
// ge:skill camera shooter
// ge:test tests/shooters_edge_view_jolt_test.cpp
#include "shooters_edge/client/view_jolt.hpp"

#include <algorithm>
#include <cmath>

#include "brush/map.hpp"
#include "camera/shake.hpp"
#include "shooters_edge/client/view.hpp"

namespace shooters_edge::client {

namespace sh = ge::shooter;

namespace {

constexpr ge::camera::JoltBlast kCommonBlast{.reach_m = 12, .length_s = 0.8, .size = 1};
constexpr ge::camera::JoltBlast kGreatBlast{.reach_m = 25, .length_s = 1.4, .size = 1.5};
constexpr float kMiddleUnits = 4;  // how near the map's middle counts as it

double strength_now = 0;

}  // namespace

void blast_on(ViewJolt& j, ge::core::Vec3 at, BlastFeel feel) {
  if (feel == BlastFeel::none) return;
  ge::camera::JoltBlast b = feel == BlastFeel::great ? kGreatBlast : kCommonBlast;
  b.at = at;
  ge::camera::jolt_blast(j.state, b);
}

void blow_on(ViewJolt& j, sh::Vec3f way, double points, double yaw) {
  if (!j.blows) return;
  const ge::camera::Vec3 o = engine_point({0, 0, 0}), d = engine_point(way);
  ge::camera::jolt_blow(j.row, j.state, {d.x - o.x, d.y - o.y, d.z - o.z}, points, yaw);
}

void knocks_on(ViewJolt& j, const HeadKnocks& k, double yaw) {
  if (k.taken < j.knocks) j.knocks = 0;  // told anew (a new map)
  const int64_t unseen = std::min<int64_t>(k.taken - j.knocks, static_cast<int64_t>(k.last.size()));
  j.knocks = k.taken;
  for (size_t i = k.last.size() - static_cast<size_t>(unseen); i < k.last.size(); i++) {
    const HeadKnock& one = k.last[i];
    if (one.kind == HeadKnock::Kind::blow) {
      blow_on(j, one.way, one.amount, yaw);
    } else {
      ge::camera::jolt_landing(j.row, j.state, one.amount * ge::brush::kUnitM);
    }
  }
}

void skip_knocks(ViewJolt& j, const HeadKnocks& k) { j.knocks = k.taken; }

void jolt_view(ViewJolt& j, bool alive, bool cut, double dt, ge::camera::Pose& pose) {
  // What happened while dead, or before the eye was put where it is, is not felt.
  if (!alive || cut || j.still) ge::camera::settle_jolt(j.state);
  j.still = !alive;
  if (!alive) return;
  const ge::camera::ShakeOut move =
      ge::camera::step_jolt(j.row, j.state, pose.eye, pose.yaw, dt, j.scale);
  if (j.scale > 0) ge::camera::place_shake(move, pose);
}

bool blow_has_place(sh::Vec3f from, const sh::BrushModel* world) {
  if (from.x == 0 && from.y == 0 && from.z == 0) return false;
  if (world == nullptr) return true;
  const sh::Vec3f off = from - (world->mins + world->maxs) * 0.5f;
  return std::abs(off.x) > kMiddleUnits || std::abs(off.y) > kMiddleUnits ||
         std::abs(off.z) > kMiddleUnits;
}

double view_jolt_strength() { return strength_now; }
void set_view_jolt_strength(double strength) { strength_now = std::max(strength, 0.0); }

}  // namespace shooters_edge::client
