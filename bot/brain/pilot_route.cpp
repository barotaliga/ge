// THE ROUTE FOLLOWED (pilot_step_parts.hpp): a node reached, a link passed or a walk on the next
// already, the lane off the route's line, the pursuit's point along it, a chain's pickup run
// through, the aim pulled back to what the box reaches, and the walk foreseen.
//
// ge:summary The pilot's route followed: reached, passed, the lane, the pursuit, a chain's pickup
// ge:keywords pilot reached passed nearer_on lane lane_target pursue pursuit via_aim via_check
// ge:keywords aim_clear foresee walk-foreseen chain pickup
// ge:skill shooterbots bots
// ge:test tests/shooterbots_pilot_test.cpp
#include <algorithm>

#include "bot/brain/pilot_rim.hpp"
#include "bot/brain/pilot_step_parts.hpp"
#include "core/prng.hpp"

#include "shooterbots/kit.hpp"

namespace ge::shooterbots::pilot_parts {

namespace {

constexpr double kScriptDone_s = 0.25;  // a scripted way's end counts as reached this long
constexpr float kRideArrive = 2;       // a ride is over within this of the top node's height, units
constexpr float kLaneSettle_s = 0.4f;  // a lane's offset follows the room ahead this fast, s
constexpr float kLanded = 32;          // a jump has landed on its target within this, units
constexpr float kPlatformAt = 24;      // a moving platform this near a ride's stop has come to it
// A chain's pickup (`pilot_chain`): run through with the player's box over the item's (each 32
// across: centres within 32 across, the feet from 24 under the item's floor to 72 over it), or
// left behind once past its node and this far from it.
constexpr float kViaTouch = 32, kViaUnder = 24, kViaOver = 72, kViaPast = 64;
// The last node of a route, on a mover he stands on: arrived within this of it, units.
constexpr float kAboardGoal = 64;

}  // namespace

Vec3f draft_middle(const NavGraph& g, Vec3f from) {
  for (const NavBox& d : g.drafts) {
    if (!boxes_meet(from + kPlayerMins, from + kPlayerMaxs, d.mins, d.maxs)) continue;
    return {(d.mins.x + d.maxs.x) * 0.5f, (d.mins.y + d.maxs.y) * 0.5f, from.z};
  }
  return from;
}

Vec3f slit_middle(const NavGraph& g, int32_t a, int32_t b, Vec3f at) {
  constexpr float kIn = 40;  // this far under the rim he is in the hole, units
  const Vec3f to = node(g, b).origin;
  if (at.z < node(g, a).origin.z - kIn) return to;
  for (const NavGraph::Slit& h : g.slits)
    if (h.from == a && h.to == b) return {h.middle.x, h.middle.y, to.z};
  return to;
}

namespace {

// On a slab of a belt that runs over the floor (ware2's ramp of small trains, their tops 14 units
// over the ramp the nodes lie on): how much higher over a node's height he may stand and have
// reached it still, units. By the nodes' own measure he had passed none of them, and turned back
// for the first each time the belt bore him on, until he was off the ramp's side.
float slab_up(const Pilot& p, const PilotSense& s) {
  constexpr float kSlab = 10;
  if (!p.set.board_free || !s.onground) return 0;
  for (const NavMover& m : p.g->movers)
    if (moving_platform(m) && aboard(p, s, m.ent)) return kSlab;
  return 0;
}

}  // namespace

bool reached(const Pilot& p, const PilotSense& s, int32_t n) {
  const NavNode& b = node(*p.g, n);
  if (pool_floor(b) && over_floor(p, s, b.origin.z))  // a pool's floor node, swum over
    return across(s.origin, b.origin) <= p.set.swim_arrive;
  // The top of a platform that comes down into the water, to a swimmer: on it, never by its place
  // with it gone (q2dm2's lift out of the quad's pool: he was "there", had been left without, and
  // planned the same again at every command under it until he drowned).
  if (b.stop >= 0 && !b.swim && s.waterlevel >= 2) return aboard(p, s, b.mover) && s.onground;
  if (b.swim || s.waterlevel >= 2) {  // a wet cell's centre, or any node to a swimmer: near it
    const Vec3f d = s.origin - b.origin;
    return dot(d, d) <= p.set.swim_arrive * p.set.swim_arrive;
  }
  if (!s.onground) return false;
  // A moving platform's top: anywhere on it (it carries him off the node's fixed place).
  if (b.stop >= 0) return aboard(p, s, b.mover);
  // A ride's top is wherever on the mover the player boarded: arrived by height alone.
  if (b.ride >= 0) return s.origin.z >= b.origin.z - kRideArrive;
  // A node on a plat: anywhere on its top (stepped onto, the player is on it; late hands
  // circling its node let it leave without him); a door's, near it.
  // The place he was sent to on a wide one is near its node still: e1m3's lift is 270 across, and
  // he stood at its near end, done, with the button he was sent to press at the far one.
  if (b.mover >= 0 && aboard(p, s, b.mover))
    return n != p.route.back() || across(s.origin, b.origin) <= kAboardGoal;
  if (across(s.origin, b.origin) > p.set.arrive) return false;
  const float dz = s.origin.z - b.origin.z;
  if (b.mover >= 0) return on_mover_top(p, s, b.mover);
  if (dz < -kStandUp) return false;
  return dz <= kStandUp || dz <= kStandUp + slab_up(p, s);
}

// Whether the link route[k] -> route[k + 1] is done. A walk on through its end (the next link a
// level walk too, no mover) is done once the player is past the end's line or within `arrive`; a
// node a jump starts from is left by the jump itself (approach_jump); anything else is reached
// standing on it.
bool passed(const Pilot& p, const PilotSense& s, size_t k) {
  const NavGraph& g = *p.g;
  const int32_t a = p.route[k], b = p.route[k + 1];
  const NavLink* l = link_of(g, a, b);
  const NavLink* l2 = k + 2 < p.route.size() ? link_of(g, b, p.route[k + 2]) : nullptr;
  // A ride on a moving platform is done aboard it once it stands at the ride's stop.
  if (l && l->kind == NavKind::ride && l->stop >= 0 && l->mover >= 0) {
    const NavMover* rest = mover_of(g.movers, l->mover);
    const NavMover* now = mover_of(s.movers, l->mover);
    if (rest == nullptr || now == nullptr || !moving_platform(*rest)) return false;
    // (Left at that stop, and it won't stand there: done as soon as he can run off it.)
    if (p.set.board_free && l2 && l2->kind == NavKind::walk &&
        node(g, p.route[k + 2]).mover != l->mover && never_waits(*rest) &&
        steps_off_now(p, s, *rest, node(g, p.route[k + 2])))
      return true;
    const Vec3f d = platform_at(*rest, *now) - rest->stops[static_cast<size_t>(l->stop)];
    return aboard(p, s, l->mover) && d.x * d.x + d.y * d.y + d.z * d.z <= kPlatformAt * kPlatformAt;
  }
  // The step to a moving platform's rim is passed aboard it already, at the stop the next link
  // boards it at: walked on over the rim onto boss1's lift, he turned back for the rim node and
  // stood on the lift's edge as it rose, lifted into the lintel and held there.
  if (l2 && l2->mover >= 0 && l2->stop >= 0 && l2->kind != NavKind::ride &&
      node(g, p.route[k + 2]).mover == l2->mover && node(g, b).mover != l2->mover &&
      aboard(p, s, l2->mover)) {
    const NavMover* rest = mover_of(g.movers, l2->mover);
    const NavMover* now = mover_of(s.movers, l2->mover);
    if (rest != nullptr && now != nullptr && moving_platform(*rest)) {
      const Vec3f d = platform_at(*rest, *now) - rest->stops[static_cast<size_t>(l2->stop)];
      if (d.x * d.x + d.y * d.y + d.z * d.z <= kPlatformAt * kPlatformAt) return true;
    }
  }
  // A scripted way is passed when its keys say its last step is reached: just now, not the time he
  // came this way before (city2's low gate, crawled through once: back at it later he took it for
  // passed, and pushed at the roof standing for the rest of the map).
  if (l && l->kind == NavKind::script)
    return p.script_from == a && p.script_to == b && p.script_done &&
           p.clock_s - p.script_at < kScriptDone_s;
  if (l && flies(l->kind)) {
    // A jump lands where its flight ends, near the target but rarely on its point.
    const float dz = s.origin.z - node(g, b).origin.z;
    return p.airborne && s.onground && across(s.origin, node(g, b).origin) <= kLanded &&
           dz <= kStandUp && dz >= -kStandUp;
  }
  // Out of the water onto dry land: climbed out at a run he is seldom on the node's point, and
  // turned back for it he ran on past it into the water again (jail1's corridor, 32 wide: ten
  // minutes).
  if (l && node(g, a).swim && !node(g, b).swim && node(g, b).mover < 0 && s.onground &&
      s.waterlevel < 1) {
    const float dz = s.origin.z - node(g, b).origin.z;
    if (across(s.origin, node(g, b).origin) <= kLanded && dz <= kStandUp && dz >= -kStandUp)
      return true;
  }
  if (l && l2 && leaps(l2->kind) && l2->escape < 0 && l->kind != NavKind::drop &&
      runs_past(p, s, l->mover))
    return false;
  if (l && l2 && through(*l) && through(*l2) && level(g, a, b, p.set.slopes) &&
      level(g, b, p.route[k + 2], p.set.slopes)) {
    float f = 0;
    const float off = off_segment(s.origin, node(g, a).origin, node(g, b).origin, &f);
    const bool swum =
        pool_floor(node(g, a)) && pool_floor(node(g, b)) &&
        over_floor(p, s, node(g, a).origin.z + (node(g, b).origin.z - node(g, a).origin.z) * f);
    if (!swum && !on_height(s, node(g, a).origin, node(g, b).origin, f, slab_up(p, s)))
      return false;
    // (a walker keeping a lane off the line passes a node as far off it as the lane is)
    const float lane = p.offset < 0 ? -p.offset : p.offset;
    return across(s.origin, node(g, b).origin) <= p.set.arrive + lane ||
           (f >= 1 && off <= p.set.corner + lane);
  }
  // A moving platform's top node the way leaves it from (a jump or a step off at its stop) is
  // reached at its place, not anywhere aboard: boarded at its near end, he jumped for boss1's
  // ledge from there, 200 units short, into the lava.
  // (One that passes the stop without waiting is left from wherever he stands on it, as soon as the
  // way off is open: he had walked to the node's place on it first, and was carried by.)
  const NavNode& nb = node(g, b);
  if (p.set.board_free && l2 && nb.stop >= 0 && l2->kind == NavKind::walk &&
      node(g, p.route[k + 2]).mover != nb.mover) {
    const NavMover* rest = mover_of(g.movers, nb.mover);
    if (rest != nullptr && moving_platform(*rest) && never_waits(*rest) &&
        steps_off_now(p, s, *rest, node(g, p.route[k + 2])))
      return true;
  }
  if (l2 && nb.stop >= 0 && l2->kind != NavKind::ride &&
      node(g, p.route[k + 2]).mover != nb.mover && across(s.origin, nb.origin) > p.set.arrive)
    return false;
  return reached(p, s, b);
}

// A walk that no mover carries: a door may stand in it, nothing is ridden.
bool doorway(const NavGraph& g, int32_t a, int32_t b, const NavLink& l) {
  return l.kind == NavKind::walk && !l.teleport && l.stop < 0 && node(g, a).ride < 0 &&
         node(g, b).ride < 0 && node(g, a).stop < 0 && node(g, b).stop < 0;
}

// On a level walk on through its end (an overshoot off a drop, a corner cut), the next link's
// line is nearer the player than this one's: it is on the next link already.
bool nearer_on(const Pilot& p, const PilotSense& s) {
  if (p.k + 2 >= p.route.size()) return false;
  const NavGraph& g = *p.g;
  const int32_t a = p.route[p.k], b = p.route[p.k + 1], c = p.route[p.k + 2];
  const bool swum =
      pool_floor(node(g, b)) && pool_floor(node(g, c)) && over_floor(p, s, node(g, b).origin.z);
  if (!s.onground && !swum) return false;
  const NavLink* l = link_of(g, a, b);
  const NavLink* l2 = link_of(g, b, c);
  // Through a doorway (its links carry the door): past the node, the door was open. Turned back for
  // it when a new goal was planned from the node behind him, he stood in a timed door as it shut.
  const bool doored =
      l && l2 && (l->mover >= 0 || l2->mover >= 0) && doorway(g, a, b, *l) && doorway(g, b, c, *l2);
  if (!l || !l2 || (!doored && (l->mover >= 0 || !through(*l2))) || !level(g, b, c, p.set.slopes) ||
      leaps(l->kind) || l->kind == NavKind::script)
    return false;
  const float here = off_segment(s.origin, node(g, a).origin, node(g, b).origin);
  float f = 0;
  const float there = off_segment(s.origin, node(g, b).origin, node(g, c).origin, &f);
  if (doored && f <= 0) return false;
  return there + 1 < here &&
         (swum || on_height(s, node(g, b).origin, node(g, c).origin, f, slab_up(p, s)));
}

// The point `target` moved off the route's line by the walker's lane (PilotSettings::lane): the
// lane drifts to a side and an amount drawn now and then, within the room of the next few nodes,
// and back to the line before anything but a level walk.
Vec3f lane_target(Pilot& p, float dt, float t, Vec3f target) {
  const NavGraph& g = *p.g;
  if (p.set.lane <= 0 || g.room.size() != g.nodes.size() || p.k + 1 >= p.route.size()) {
    p.offset = 0;
    return target;
  }
  if (t >= p.lane_until) {
    p.lane_want = static_cast<float>(core::range(p.lane_rng, -1, 1));
    p.lane_until =
        t + static_cast<float>(core::range(p.lane_rng, p.set.lane_min_s, p.set.lane_max_s));
  }
  float room = 1e9f;
  for (size_t k = p.k; k + 1 < p.route.size() && k < p.k + 3; k++) {
    const NavLink* l = link_of(g, p.route[k], p.route[k + 1]);
    if (l == nullptr || !through(*l) || !level(g, p.route[k], p.route[k + 1], p.set.slopes) ||
        p.via_k == static_cast<int32_t>(k + 1)) {  // (a chain's pickup ahead: on the line)
      room = 0;
      break;
    }
    room = std::min({room, static_cast<float>(g.room[static_cast<size_t>(p.route[k])]),
                     static_cast<float>(g.room[static_cast<size_t>(p.route[k + 1])])});
  }
  if (room > 1e8f) room = 0;
  p.lane += (p.lane_want - p.lane) * std::min(1.f, dt / p.set.lane_ease_s);
  const float want = p.lane * room * g.set.spacing * p.set.lane;
  p.offset += (want - p.offset) * std::min(1.f, dt / kLaneSettle_s);
  const Vec3f a = node(g, p.route[p.k]).origin, b = node(g, p.route[p.k + 1]).origin;
  Vec3f side{-(b.y - a.y), b.x - a.x, 0};
  if (normalize(side) <= 0) return target;
  return target + side * p.offset;
}

// The point `look` units along the route from where `at` stands on the current link, carried
// through the nodes a walk passes through (passed() above) and stopped at any other. A teleporter
// is walked into where its link starts: never on toward where it lets him go (e3m3's, a step short
// of its trigger: he pressed the wall between it and the hall it leads to for five minutes).
Vec3f pursue(const Pilot& p, Vec3f at, float look) {
  const NavGraph& g = *p.g;
  if (const NavLink* now = link_of(g, p.route[p.k], p.route[p.k + 1]); now && now->teleport)
    return draft_middle(g, node(g, p.route[p.k]).origin);
  const Vec3f mouth = slit_middle(g, p.route[p.k], p.route[p.k + 1], at);
  if (across(mouth, node(g, p.route[p.k + 1]).origin) > 0) return mouth;
  float f = 0;
  Vec3f a = node(g, p.route[p.k]).origin, b = node(g, p.route[p.k + 1]).origin;
  off_segment(at, a, b, &f);
  Vec3f from{a.x + (b.x - a.x) * f, a.y + (b.y - a.y) * f, b.z};
  float left = look;
  for (size_t k = p.k;; k++) {
    b = node(g, p.route[k + 1]).origin;
    const float d = across(from, b);
    if (d >= left) {
      const float u = left / d;
      return {from.x + (b.x - from.x) * u, from.y + (b.y - from.y) * u, b.z};
    }
    left -= d;
    from = b;
    if (k + 2 >= p.route.size()) return b;
    const NavLink* l = link_of(g, p.route[k], p.route[k + 1]);
    const NavLink* l2 = link_of(g, p.route[k + 1], p.route[k + 2]);
    if (!l || !l2 || l2->teleport || !through(*l) || !through(*l2) ||
        !level(g, p.route[k], p.route[k + 1], p.set.slopes) ||
        !level(g, p.route[k + 1], p.route[k + 2], p.set.slopes))
      return b;
    if (p.set.brink_line && (lip(p, *l) || lip(p, *l2))) return b;  // a lip's corner: turned at
  }
}

// A chain's pickup within `look` of `at`, or its node passed, and the box's way to it clear (the
// map's solids, when the sense has them): the aim is the item itself (a walk or a hop runs through
// it, not by its node); otherwise `aim`.
Vec3f via_aim(const Pilot& p, const PilotSense& s, Vec3f at, float look, Vec3f aim) {
  if (p.via_k < 0) return aim;
  if (across(at, p.via_at) > look && p.k < static_cast<size_t>(p.via_k)) return aim;
  const Vec3f to{p.via_at.x, p.via_at.y, s.origin.z};
  if (s.world != nullptr && !walk_clear(*s.world, s.origin, to)) return aim;
  return {p.via_at.x, p.via_at.y, aim.z};
}

// A chain's pickup run through (the boxes meet) or left behind: the via dropped, counted.
void via_check(Pilot& p, const PilotSense& s, float speed) {
  if (p.via_k < 0) return;
  const float dx = s.origin.x - p.via_at.x, dy = s.origin.y - p.via_at.y;
  const float dz = s.origin.z - p.via_at.z;
  const bool touched = dx < kViaTouch && dx > -kViaTouch && dy < kViaTouch && dy > -kViaTouch &&
                       dz > -kViaUnder && dz < kViaOver;
  const float d = across(s.origin, p.via_at);
  if (d < p.via_near) p.via_near = d;
  // Past it: on a link beyond its node, and moving off it, or never as near as the move's step.
  const bool past = p.k > static_cast<size_t>(p.via_k) && d > kViaPast && d > p.via_near + 32;
  if (!touched && !past) return;
  p.via_left = p.route[static_cast<size_t>(p.via_k)];
  p.via_left_at = p.clock_s;
  // Run through the item beside its node: the node is passed with it (the walk runs on from it).
  const bool on_to_it = touched && p.k + 1 == static_cast<size_t>(p.via_k) &&
                        p.k + 2 < p.route.size() && p.mode == PilotMode::walk;
  p.via_k = -1;
  if (on_to_it) advance(p, s);
  if (touched) {
    p.stats.via_touched++;
    p.stats.via_speed += speed;
  } else {
    p.stats.via_missed++;
  }
}

// The walk's aim `target` (the pursuit point `aim` with the lane's offset) pulled back along the
// route until the box reaches it straight from `o`: the look halved, the lane's offset kept while
// it clears and then dropped; unchanged when nothing nearer clears either (a door shut ahead is
// the mover's wait to handle).
Vec3f aim_clear(const Pilot& p, const MoveWorld& world, Vec3f o, Vec3f at, Vec3f aim,
                Vec3f target) {
  if (walk_clear(world, o, target)) return target;
  const Vec3f lane = target - aim;
  for (int div = 2; p.set.look / static_cast<float>(div) >= 8; div *= 2) {
    const Vec3f a = pursue(p, at, p.set.look / static_cast<float>(div));
    if (walk_clear(world, o, a + lane)) return a + lane;
    if (walk_clear(world, o, a)) return a;
  }
  // Round a corner into a passage hardly wider than he is, turned for a step early: onto its line
  // first (e3m1's slime tunnel: he pressed on the corner beside its mouth till the slime had him).
  const Vec3f line = pursue(p, at, 0);
  if (across(o, line) > 1 && walk_clear(world, o, line)) return line;
  return target;
}

// Whether `target` (aim_clear's) is the route's line beside him, no way on along it being clear.
bool onto_line(const Pilot& p, Vec3f o, Vec3f at, Vec3f target) {
  const Vec3f line = pursue(p, at, 0);
  return across(target, line) < 0.01f && across(o, line) > 1;
}

// THE WALK FORESEEN (look_ahead.hpp `foresee_walk`): the way the walk presses now; `w` keeps the
// pursuit's keys or takes another way's.
WalkWay foresee(const Pilot& p, const PilotSense& s, Vec3f aim, Vec3f near, Want& w, ai::Why* why,
                bool& fall) {
  fall = false;
  WalkStart st{s.origin,
               s.velocity,
               s.onground,
               s.waterlevel,
               s.maxspeed,
               {static_cast<float>(p.pressed[0]), static_cast<float>(p.pressed[1]),
                static_cast<float>(p.pressed[2])},
               p.set.lead_s,
               p.set.lead_s + p.set.ahead_s,
               p.set.ahead_bodies ? s.others : std::span<const OtherBox>{},
               &p.g->move};
  st.harm = p.set.walk_falls;
  if (p.set.walk_edges) st.pit_z = way_floor(p, s.origin, across({}, s.velocity) * st.horizon);
  st.steps = p.set.stair_free;
  WalkKeys keys;
  WalkSeen seen[kWalkWays];
  bool flown = false;
  const WalkWay way = foresee_walk(*s.world, st, aim, near, keys, seen, flown);
  fall = flown && seen[0].falls;
  if (flown) record_walk(why, across({}, s.velocity), way, seen);
  if (way == WalkWay::pursue) return way;
  w.yaw = unwrap(keys.yaw, p.yaw);
  w.forward = keys.forward * facing(w.yaw, p.yaw);
  w.side = keys.side;
  return way;
}

}  // namespace ge::shooterbots::pilot_parts

namespace ge::shooterbots {

using namespace pilot_parts;

std::vector<Vec3f> pilot_path(const Pilot& p, Vec3f at, std::vector<uint8_t>* breaks) {
  std::vector<Vec3f> out{at};
  if (breaks) breaks->assign(1, 0);
  if (p.g == nullptr || p.k + 1 >= p.route.size()) return out;
  const NavGraph& g = *p.g;
  bool lane = p.offset != 0;
  for (size_t k = p.k; k + 1 < p.route.size(); k++) {
    const Vec3f a = node(g, p.route[k]).origin, b = node(g, p.route[k + 1]).origin;
    const NavLink* l = link_of(g, p.route[k], p.route[k + 1]);
    lane =
        lane && l != nullptr && through(*l) && level(g, p.route[k], p.route[k + 1], p.set.slopes);
    // A teleporter's link: far across and next to no time.
    if (breaks)
      breaks->push_back(l != nullptr &&
                                (l->teleport || (l->kind == NavKind::walk && l->time_s < 0.2f &&
                                                 across(a, b) > 4 * g.set.spacing))
                            ? 1
                            : 0);
    Vec3f side{-(b.y - a.y), b.x - a.x, 0};
    if (!lane || normalize(side) <= 0) {
      out.push_back(b);
      continue;
    }
    out.push_back(b + side * p.offset);
  }
  return out;
}

}  // namespace ge::shooterbots
