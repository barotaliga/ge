// The way search's leaps (way_look.hpp): his jump flown along its own curve from where the floor
// ends.
//
// One flight serves every shape of jump: it is let go at a speed across, rises and falls as his
// gravity has it, and is swept a tenth of a second at a time until it meets something. A roof takes
// the rise out of it, a ledge a little over his feet is stepped onto where his game lets a jump do
// that (`WayWalker::jump_onto` over what the jump alone rises), a wall ends it.
//
// ge:summary The way search's leaps: a jump's own curve flown at four speeds and where it lands
// ge:keywords way leap jump arc ballistic gap far-ledge deep-landing run-up crate-to-crate flight
// ge:skill shooterbots
// ge:test tests/shooterbots_way_test.cpp
#include <algorithm>
#include <cmath>

#include "shooterbots/way_look.hpp"

namespace ge::shooterbots {

namespace {

constexpr float kTick = 0.1f;  // of a flight swept in one straight line, s
// The shares of the most he leaps at a leap is tried at. The last two need no run-up.
constexpr float kShares[4] = {0.92f, 0.65f, 0.4f, 0.2f};
constexpr float kNoRunUp = 0.45f;
constexpr float kOver = 4;  // his middle so far over a ledge he goes up along the face of

}  // namespace

bool WayLook::fly(Vec3f dir, float speed) {
  const float rise = body_.jump * body_.jump / (2 * body_.gravity);
  const float ledge = std::max(0.f, body_.jump_onto - rise);
  Vec3f at = p_.at;
  float up = body_.jump, top = at.z, gone = 0;
  WayTouch end;
  bool pressed = false, corner = false;
  while (at.z > p_.at.z - body_.deepest) {
    const float slower = up - body_.gravity * kTick;
    const Vec3f to = mad(at, speed * kTick, dir) + Vec3f{0, 0, (up + slower) * 0.5f * kTick};
    end = sweep(at, to, WayPose::stand);
    if (end.inside) return false;
    const float part = end.free() ? 1.f : end.share;
    up -= body_.gravity * kTick * part;
    gone += kTick * part;
    at = end.free() ? to : end.at;
    top = std::max(top, at.z);
    if (liquid(at + Vec3f{0, 0, body_.waist}) != WayLiquid::none) {
      // Into the water; whatever burns is no landing.
      if (!swims(at) || burns(at)) return false;
      Vec3f rest = at;
      rest.z = std::max(at.z, top_of_water(at + Vec3f{0, 0, body_.waist}, top + body_.maxs.z));
      if (!fits(rest, WayPose::stand)) rest = at;
      if (WayLeg* leg =
              add(rest, marks_at(rest, WayPose::stand), WayGait::leap, gone + kSpareLeap, 0, p_.at))
        leg->speed = speed;
      return true;
    }
    if (end.free()) continue;
    if (end.normal.z >= body_.floor) break;
    if (end.normal.z < -0.3f && up > 0) {
      up = 0;
      continue;
    }
    // A wall. A ledge hardly over his feet is stepped onto; while he still rises he goes up along
    // its face, as high as his jump takes him, and on over it until his middle has floor.
    pressed = up > 0;
    const float more = pressed ? p_.at.z + body_.jump_onto - at.z : ledge;
    if (more < 1) return false;
    const WayTouch lift = sweep(at, at + Vec3f{0, 0, more}, WayPose::stand);
    Vec3f over = mad(lift.at, std::max(body_.half() + kOver, kWayCell), dir);
    if (!sweep(lift.at, over, WayPose::stand).free()) {
      over = mad(lift.at, kWayCell, dir);
      if (!sweep(lift.at, over, WayPose::stand).free()) return false;
    }
    end = sweep(over, over - Vec3f{0, 0, more}, WayPose::stand);
    if (end.free() || end.inside || end.normal.z < body_.floor) return false;
    if (pressed) gone += up / body_.gravity;
    at = end.at;
    break;
  }
  if (end.free() || end.slick || burns(at)) return false;
  // Not the lip he came from, and floor to stand on: under his middle and a little short of it.
  const float under = body_.mins.z - body_.step;
  if (!has_middle(at)) {
    // Down on the edge, his middle just short of it: a little further on.
    const Vec3f on = mad(at, body_.half(), dir);
    if (!sweep(at, on, WayPose::stand).free()) return false;
    const WayTouch floor = sweep(on, on - Vec3f{0, 0, body_.step}, WayPose::stand);
    if (floor.free() || floor.inside || floor.normal.z < body_.floor || !has_middle(floor.at))
      return false;
    at = floor.at;
    corner = true;
  }
  const Vec3f shorter = mad(at, -kWayCell * 0.5f, dir);
  if (!pressed && !corner && sweep(shorter, shorter + Vec3f{0, 0, under}, WayPose::point).free())
    return false;
  const float far =
      root_of((at.x - p_.at.x) * (at.x - p_.at.x) + (at.y - p_.at.y) * (at.y - p_.at.y));
  if (far < kWayCell * (pressed ? 1 : 1.5f)) return false;
  // Onto the column's middle, where the floor goes on to it.
  const Vec3f middle{way_middle(way_cell(at.x)), way_middle(way_cell(at.y)), at.z + 2};
  if (sweep(at + Vec3f{0, 0, 2}, middle, WayPose::stand).free()) {
    const WayTouch down = sweep(middle, middle - Vec3f{0, 0, body_.step}, WayPose::stand);
    if (!down.free() && !down.inside && down.normal.z >= body_.floor && has_middle(down.at))
      at = down.at;
  }
  if (WayLeg* leg =
          add(at, marks_at(at, WayPose::stand), WayGait::leap,
              gone + kSpareLeap * (0.5f + speed / body_.fastest()) + (corner ? kSpareCorner : 0),
              body_.fall_harm(top - at.z), p_.at))
    leg->speed = speed;
  return true;
}

void WayLook::leaps(Vec3f dir) {
  if (p_.is(kWayLow | kWaySteep | kWayWet)) return;
  // How far back he can go for a run-up: straight, and with floor at the end of it.
  float back = 0;
  if (body_.run_up > 0) {
    const Vec3f over = p_.at + Vec3f{0, 0, std::max(0.f, raised_[0])};
    const Vec3f far = mad(over, -body_.run_up, dir);
    const WayTouch t = sweep(over, far, WayPose::stand);
    back = (t.inside ? 0 : t.share) * body_.run_up;
    const Vec3f there = mad(over, -back, dir);
    const WayTouch floor = sweep(there, there - Vec3f{0, 0, body_.step * 2}, WayPose::stand);
    if (floor.free() || floor.normal.z < body_.floor) back = 0;
  }
  for (const float share : kShares) {
    const float speed = body_.fastest() * share;
    const bool runs = share > kNoRunUp || speed > body_.air_gain;
    if (runs && back + 1 < body_.run_up * share * share) continue;
    fly(dir, speed);
  }
}

}  // namespace ge::shooterbots
