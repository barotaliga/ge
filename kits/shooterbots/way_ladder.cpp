// The way search's ladders (way_look.hpp): a face a sweep says has rungs, climbed to every floor it
// leads to, and gone down over an edge to its foot.
//
// A face is taken at whatever angle it stands: he is swept up along it a stair's height at a time.
// As long as there are rungs before him he may leave it to either side onto a floor; where they end
// he may go on over the top. The first floor over the top is the end of it.
//
// Down: he must hang free beyond the edge, close before rungs that reach from there to the foot.
//
// ge:summary The way search's ladders: up to each floor beside or over them, down over an edge
// ge:keywords way ladder rungs climb descend hatch shaft side-exit foot edge
// ge:skill shooterbots
// ge:test tests/shooterbots_way_test.cpp
#include <algorithm>
#include <cmath>

#include "shooterbots/way_look.hpp"

namespace ge::shooterbots {

namespace {

constexpr float kHold = 4;     // rungs no further than this before him are held
constexpr float kNear = 12;    // and no further than this are caught as he lets himself down
constexpr float kReachUp = 2;  // how far under a roof he is still level with a floor's top

}  // namespace

// Rungs before his middle within `reach`, and where he stands against them.
bool WayLook::rungs_ahead(Vec3f at, Vec3f dir, float reach, Ladder& out) {
  const WayTouch line = sweep(at, mad(at, reach, dir), WayPose::point);
  if (line.free() || line.inside || !line.rungs) return false;
  Vec3f into{-line.normal.x, -line.normal.y, 0};
  if (normalize(into) < 0.5f) return false;
  const WayTouch body = sweep(at, mad(at, reach, dir), WayPose::stand);
  if (body.free() || body.inside || !body.rungs) return false;
  out.at = body.at;
  out.into = into;
  return true;
}

void WayLook::climb(const Ladder& l) {
  if (p_.is(kWayLow)) return;
  const Vec3f roof = sweep(l.at, l.at + Vec3f{0, 0, body_.deepest}, WayPose::stand).at;
  const Vec3f side{-l.into.y, l.into.x, 0};
  const float over = body_.half() + kWayCell * 0.5f;
  float left_z = l.at.z, right_z = l.at.z, held = l.at.z;
  // He leaves it at `from` going `dir`, onto a floor at most a step and his give below.
  const auto off = [&](Vec3f from, Vec3f dir, float far, float least) {
    const Vec3f to = mad(from, far, dir);
    if (!sweep(from, to, WayPose::stand).free()) return -kWayNever;
    const WayTouch floor = sweep(to, to - Vec3f{0, 0, body_.step * 2}, WayPose::stand);
    if (floor.free() || floor.inside || floor.slick || floor.normal.z < body_.floor ||
        floor.at.z < least)
      return -kWayNever;
    if (WayLeg* leg =
            add(floor.at, marks_at(floor.at, WayPose::stand), WayGait::climb,
                (from.z - p_.at.z) / body_.climb + far / body_.run + kSpareClimb, 0, l.at)) {
      leg->into_x = l.into.x;
      leg->into_y = l.into.y;
    }
    return floor.at.z;
  };
  for (int rung = 1;; rung++) {
    const float z = l.at.z + static_cast<float>(rung) * body_.step;
    if (z >= held + body_.maxs.z - body_.mins.z) break;
    const bool last = z >= roof.z - kReachUp;
    const Vec3f at{l.at.x, l.at.y, last ? roof.z : z};
    const WayTouch face = sweep(at, mad(at, kHold, l.into), WayPose::stand);
    if (!face.free() && face.rungs) held = at.z;
    // Its face may stand before the edge of the floor: further on too, then.
    for (const float on : {0.f, kWayCell * 0.5f, kWayCell})
      if (off(at, l.into, over + on, p_.at.z + body_.step) > -kWayNever) return;
    const float a = off(at, side, over + body_.half(), left_z + body_.step);
    if (a > left_z) left_z = a;
    const float b = off(at, -side, over + body_.half(), right_z + body_.step);
    if (b > right_z) right_z = b;
    if (last) return;
  }
}

void WayLook::descend(Vec3f dir) {
  if (p_.is(kWayLow | kWaySteep | kWayWet)) return;
  // The nearest spot over the edge he can let himself down from.
  const float deep = body_.step * 2 + 4;
  Vec3f hang;
  bool hangs = false;
  for (float out = 2; out <= body_.half() + kWayCell + 12 && !hangs; out += 2) {
    hang = mad(p_.at, out, dir);
    if (!sweep(p_.at, hang, WayPose::stand).free()) break;
    hangs = sweep(hang, hang - Vec3f{0, 0, deep}, WayPose::stand).free();
  }
  if (!hangs) {
    gap(dir, -body_.mins.z + 8);
    return;
  }
  const Vec3f below = hang - Vec3f{0, 0, deep};
  const Vec3f side{-dir.y, dir.x, 0};
  Ladder l;
  bool found = false;
  for (const Vec3f& face : {-dir, dir, side, -side}) {
    found = rungs_ahead(below, face, body_.half() + kNear, l);
    if (found) break;
  }
  if (!found) return;
  const WayTouch foot = sweep(below, below - Vec3f{0, 0, body_.deepest}, WayPose::stand);
  if (foot.free() || foot.inside) return;
  Vec3f to = foot.at;
  if (p_.at.z - to.z < body_.jump_onto) return;
  // Rungs all the way: half way down, and near the foot.
  const float low = to.z + std::min(body_.maxs.z - body_.mins.z, (below.z - to.z) * 0.5f);
  for (const float z : {(below.z + to.z) * 0.5f, low}) {
    Ladder more;
    if (!rungs_ahead({below.x, below.y, z}, l.into, body_.half() + kNear, more)) return;
  }
  if (swims(to))
    to.z = std::max(to.z, top_of_water(to + Vec3f{0, 0, body_.waist}, p_.at.z));
  else if (foot.normal.z < body_.floor)
    return;
  if (WayLeg* leg = add(to, marks_at(to, WayPose::stand), WayGait::descend,
                        (p_.at.z - to.z) / body_.climb + 2 * kSpareClimb, 0, hang)) {
    leg->into_x = l.into.x;
    leg->into_y = l.into.y;
  }
}

}  // namespace ge::shooterbots
