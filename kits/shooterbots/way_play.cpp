// A found way played by the move (way_play.hpp).
//
// ge:summary The loop of finding, following and moving that plays a way to its goal
// ge:keywords way play loop player_move feet retry fall-harm
// ge:skill shooterbots bots
// ge:test tests/shooterbots_way_feet_test.cpp
#include "shooterbots/way_play.hpp"

#include <algorithm>

#include "shooterbots/way_feet.hpp"

namespace ge::shooterbots {

namespace {

bool in_carry(const WayLevel& level, const WayWalker& body, Vec3f at, int32_t thing) {
  const Vec3f lo = at + body.mins, hi = at + body.maxs;
  return std::any_of(level.carries.begin(), level.carries.end(), [&](const WayCarry& c) {
    return c.thing == thing && hi.x >= c.lo.x && lo.x <= c.hi.x && hi.y >= c.lo.y &&
           lo.y <= c.hi.y && hi.z >= c.lo.z && lo.z <= c.hi.z;
  });
}

}  // namespace

WayPlayed way_play(WaySearch& search, const WayLevel& level, const WayWalker& body,
                   const MoveWorld& world, const MoveSettings& set, Vec3f from, const WayGoal& goal,
                   const WayPlaySettings& how) {
  WayPlayed out;
  MoveState st;
  st.origin = from;
  st.maxspeed = set.maxspeed;
  WayFeet feet;
  const float tick = static_cast<float>(how.msec) * 0.001f;
  float top = from.z;
  bool ask = true;
  while (out.played_s < how.limit_s) {
    // A new way only from where he has come to rest: in the air there is nothing to be done.
    if (ask && (st.ground >= 0 || st.waterlevel >= 2 || out.asked == 0)) {
      if (out.asked >= how.asks) return out;
      const Way& way = search.find(level, st.origin, goal, how.health);
      if (out.asked++ == 0) {
        out.first = way;
        out.found = way.found;
        out.way_s = way.seconds;
      }
      if (!way.found) return out;
      out.last = way;
      feet.set(way, body);
      ask = false;
    }
    // What carries him is not in the solids: he is set down where it leads.
    if (feet.next() < search.way().steps.size() && !ask) {
      const WayPace& to = search.way().steps[feet.next()];
      if (to.gait == WayGait::ride && in_carry(level, body, st.origin, to.thing)) {
        st.origin = to.at;
        st.velocity = {};
        out.played_s += to.seconds;
        top = to.at.z;
      }
    }
    const WaySelf self{st.origin, st.velocity, st.ground >= 0, st.waterlevel >= 2};
    const WayKeys keys = feet.step(self, tick);
    if (feet.there()) {
      out.reached = true;
      return out;
    }
    ask = ask || feet.lost();
    const float falling = st.velocity.z;
    const bool flew = st.ground < 0;
    player_move(st, way_command(keys, body, how.msec), set, world);
    out.played_s += tick;
    if (how.trail) out.trail.push_back(st.origin);
    top = flew && falling < 0 ? top : std::max(st.origin.z, flew ? top : st.origin.z);
    if (st.ground >= 0) {
      if (flew && st.waterlevel == 0) out.hurt += body.fall_harm(top - st.origin.z);
      top = st.origin.z;
    }
    if (st.waterlevel >= 2) top = st.origin.z;
  }
  return out;
}

}  // namespace ge::shooterbots
