// ge:summary The brink: the keys that would carry a player on foot into lava or slime let go of
// ge:keywords brink lava-lip lava slime harm pit edge fall-in brink_guard over_harm keep-out
// ge:keywords fall_into_harm stair-fall air-brake
// ge:skill shooterbots bots
// ge:test tests/shooterbots_brink_test.cpp
#include "bot/brain/brink.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <vector>

#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "shooter/hull.hpp"
#include "shooter/trace.hpp"
#include "shooter/usercmd.hpp"

namespace ge::shooterbots {

namespace {

constexpr float kNear = 96;       // the guard runs only this near a harm node, units across
constexpr float kHoleNear = 160;  // a campaign's, its shafts' walls and all
constexpr int kThinWays = 5;  // a thin floor: the pit this many of the eight ways round, a step off
constexpr float kLook = 40;   // a step each way round, units (a player's width and a little)
constexpr float kRun_s = 0.25f;  // the run looked along this far ahead, s
constexpr float kSpare = 6;  // a stop reckoned to end this near a pit is begun now, units (mine4's
                             // walkway over its lava: his heel three units past the lip)
constexpr float kRunMost = 80;    // and no further, units (a run's stop from full speed)
constexpr float kRunMin = 60;     // a run under this speed is not looked along, units/s
constexpr float kDeep = 1024;     // how far down a pit is looked for (mintro's lava lies 400 under
                                  // its walkways, its bed further: run off a corner at full speed)
constexpr float kKey = 320;       // a key pressed full, units/s
constexpr float kGravity = 800;   // the usual, units/s^2 (a graph's map has its own)
constexpr float kLight = 400;     // under this a gravity is light, units/s^2
constexpr float kUpDown = 540;    // a jump's speed up and as much down again, units/s
constexpr float kFly_dt = 0.05f;  // the flown box's step, s
constexpr int kFlySteps = 20;     // and a second of them at most
constexpr float kLandRun = 32;    // the run on after a landing looked along at least, units
constexpr float kFlyReach_s = 0.6f;   // a flight's reach across: the run this long, units
constexpr float kFlyReachMost = 256;  // and no more
constexpr float kFloorZ = 0.7f;       // a plane this steep or flatter is a floor
constexpr float kStepUp = 18;         // a stair's step the move climbs, units
constexpr float kTaken = 0.15f;       // a wish with less of it left than this was taken whole
constexpr float kSlide = 24;          // a step looked down a slope too steep to stand on, units
constexpr int kSlides = 8;            // and this many of them at most
constexpr float kToward = 0.7f;       // a wish within 45 degrees of the way (the cos)
constexpr float kCareful = 120;       // the pace of a step to a corner on the rim, units/s
constexpr float kInch = 16;           // the dry floor such a step round a corner needs, units
constexpr float kClimb = 40;          // a run that rises faster than this is up a ramp, units/s
constexpr float kCrack = 16;          // a way's pit narrower than this along it is walked across

bool harm_at(const Server& sv, const NavGraph* g, Vec3f origin) {
  const int c = world_contents(sv, {origin.x, origin.y, origin.z + kPlayerMins.z + 2});
  return c == kContentsLava || c == kContentsSlime ||
         (g != nullptr && (nav_hurt_at(*g, origin) || nav_harm_floor(*g, origin)));
}

// Whether a fall from `at` ends in a killing trigger far under it, with no floor on the way (the
// void round q3dm17's platforms, its trigger 1,750 units down).
bool falls_to_hurt(const Server& sv, const NavGraph* g, Vec3f at, int me) {
  if (g == nullptr || g->hurt_boxes.empty()) return false;
  constexpr float kVoid = 8192;
  const HullTrace down = trace_move(sv, at, kPlayerMins, kPlayerMaxs, {at.x, at.y, at.z - kVoid},
                                    kTraceNoMonsters, me);
  return !down.startsolid && nav_hurt_under(*g, at, down.endpos.z);
}

// Whether a fall from `from` to rest at `rest` is one into a hole (`NavGraph::hole`), a known
// pit's near: any other gap in what the walk knows is no pit (mine4's button beside one).
bool hole_at(const Server& sv, const NavGraph& g, Vec3f from, Vec3f rest) {
  return g.hole > 0 && from.z - rest.z > g.hole &&
         world_contents(sv, {rest.x, rest.y, rest.z + kPlayerMins.z + 2}) != kContentsWater &&
         nav_floor_node(g, rest) < 0 && nav_harm_near(g, from, kHoleNear);
}

// Where the player's box let fall at `at` comes to rest: straight down, and on down a slope too
// steep to stand on (ware1's subway tracks: their bank beside the platform is no harm itself, and
// ends in it). False: in a wall, or no floor within kDeep.
bool comes_down(const Server& sv, Vec3f at, int me, Vec3f& rest) {
  HullTrace down = trace_move(sv, at, kPlayerMins, kPlayerMaxs, {at.x, at.y, at.z - kDeep},
                              kTraceNoMonsters, me);
  if (down.startsolid || down.fraction >= 1) return false;
  rest = down.endpos;
  for (int i = 0; i < kSlides && down.plane.normal.z < kFloorZ; i++) {
    const Vec3f n = down.plane.normal;
    const float flat = std::sqrt(n.x * n.x + n.y * n.y);
    if (flat <= 0) break;
    const Vec3f out{rest.x + n.x / flat * kSlide, rest.y + n.y / flat * kSlide, rest.z};
    const HullTrace go = trace_move(sv, rest, kPlayerMins, kPlayerMaxs, out, kTraceNoMonsters, me);
    if (go.startsolid) break;
    down = trace_move(sv, go.endpos, kPlayerMins, kPlayerMaxs,
                      {go.endpos.x, go.endpos.y, go.endpos.z - kDeep}, kTraceNoMonsters, me);
    if (down.startsolid || down.fraction >= 1 || down.endpos.z > rest.z - 1) break;
    rest = down.endpos;
  }
  return true;
}

// Whether the player's box at `at`, raised by a stair's step, stands on a floor that is not lava
// or slime, nor a hole's (a wall or a step there that the box cannot stand in: no).
bool stands_dry(const Server& sv, const NavGraph* g, Vec3f at, int me) {
  const Vec3f up{at.x, at.y, at.z + kStepUp};
  Vec3f rest;
  return comes_down(sv, up, me, rest) && !harm_at(sv, g, rest) &&
         (g == nullptr || !hole_at(sv, *g, at, rest));
}

// Whether the player's box swept from `from` toward `to` (stopped by a wall) stands over a floor
// more than `drop` under it: a ledge gone over.
bool over_drop(const Server& sv, Vec3f from, Vec3f to, float drop, int me) {
  const HullTrace go = trace_move(sv, from, kPlayerMins, kPlayerMaxs, to, kTraceNoMonsters, me);
  if (go.startsolid) return false;
  const Vec3f end = go.endpos;
  const HullTrace down = trace_move(sv, end, kPlayerMins, kPlayerMaxs, {end.x, end.y, end.z - drop},
                                    kTraceNoMonsters, me);
  return !down.startsolid && down.fraction >= 1;
}

// Whether a flight of `dx`, `dy` across from `from` passes over the harm in its second half: the
// keys turned back in the air bring a hop down short of its end. A wall slides it along its face,
// as the move does (lab's button in its bay over the slime: the sweep stopped at the bay's side,
// over the ledge, where he slid on out of it).
bool flies_over_harm(const Server& sv, const NavGraph& g, Vec3f from, float dx, float dy, int me) {
  constexpr int kParts = 8;  // the flight looked at in this many steps
  Vec3f p = from, v{dx / kParts, dy / kParts, 0};
  for (int i = 0; i < kParts; i++) {
    const HullTrace h = trace_move(sv, p, kPlayerMins, kPlayerMaxs, p + v, kTraceNoMonsters, me);
    if (h.startsolid) return false;
    p = h.endpos;
    if (h.fraction < 1) {
      const float into = v.x * h.plane.normal.x + v.y * h.plane.normal.y;
      v = {v.x - h.plane.normal.x * into, v.y - h.plane.normal.y * into, 0};
    }
    if (i >= kParts / 2 - 1 && over_harm(sv, p, p, me, &g)) return true;
  }
  return false;
}

// Whether a jump pressed on a ledge comes down past it: as he runs now, or as his keys carry him
// from the spot (`wx`, `wy`: the wish), with no floor within `drop` where it lands (mine's high
// ledge: a hop at the turn, the keys on the old line, and he went over).
// With no `drop`: past it into the harm (lab's button over the slime: a hop in a fight, the keys
// back from the button, and he lay in a pool no way leads out of).
bool hop_off_ledge(const Server& sv, const NavGraph& g, Vec3f origin, Vec3f velocity, float wx,
                   float wy, float drop, int me) {
  constexpr float kKeyed = 220;   // the pace the keys bring a hop from the spot to, units/s
  constexpr float kGains = 1.2f;  // and what they add to a run in the air
  if (g.move.gravity <= 0) return false;
  const float up = kUpDown / 2;
  const float air_s = kUpDown / g.move.gravity;
  const float rise = up * up / (2 * g.move.gravity);
  const Vec3f top{origin.x, origin.y, origin.z + rise};
  const auto lands_out = [&](float vx, float vy) {
    if (drop <= 0) return flies_over_harm(sv, g, top, vx * air_s, vy * air_s, me);
    return over_drop(sv, top, {top.x + vx * air_s, top.y + vy * air_s, top.z}, drop + rise, me);
  };
  const float wish = std::sqrt(wx * wx + wy * wy);
  return lands_out(velocity.x * kGains, velocity.y * kGains) ||
         (wish > 0 && lands_out(wx / wish * kKeyed, wy / wish * kKeyed));
}

// Whether the player's box at `at` has the top of `m` within `down` under its feet, or up to a step
// over them.
bool over_top(const NavMover& m, Vec3f at, float down) {
  const float feet = at.z + kPlayerMins.z;
  return m.absmax.z <= feet + kStepUp && m.absmax.z >= feet - down &&
         at.x + kPlayerMaxs.x > m.absmin.x && at.x + kPlayerMins.x < m.absmax.x &&
         at.y + kPlayerMaxs.y > m.absmin.y && at.y + kPlayerMins.y < m.absmax.y;
}

// Whether what is within `drop` under the player's box at `at` is a platform on its round that only
// passes: not the one he stands on at `from`, nor the one his way goes onto (`board`), nor one that
// has a last stop it stays at (bunk1's bridge: he hung back at its end for seven minutes).
bool passes_under(const NavGraph& g, std::span<const NavMover> movers, Vec3f from, Vec3f at,
                  float drop, int32_t board) {
  constexpr float kStands = 4;  // his feet this near its top stand on it, units
  for (const NavMover& m : movers) {
    if (m.ent == board || !over_top(m, at, drop) || over_top(m, from, kStands)) continue;
    for (const NavMover& rest : g.movers)
      if (rest.ent == m.ent && moving_platform(rest) && !elevator(rest) && rest.end_stop < 0)
        return true;
  }
  return false;
}

// THE CRACK HIS WAY CROSSES (e3m6's basin: two floors that meet at a corner, 14 units of lava
// between them on the way's line and twice that a step beside it). The wish that takes him over it:
// back onto the line with room for a run, then along it at the full run.
struct Crack {
  float lip = 0;   // how far off it begins, units
  float wide = 0;  // and how wide it is (0: none, or no dry floor past it)
};
Crack crack_on(const Server& sv, const NavGraph& g, int me, Vec3f at, float ux, float uy,
               float len) {
  constexpr float kEach = 2;  // a probe of the line, units
  Crack c;
  for (int i = 0; static_cast<float>(i) * kEach <= len; i++) {
    const float s = static_cast<float>(i) * kEach;
    if (!over_harm(sv, at, {at.x + ux * s, at.y + uy * s, at.z}, me, &g)) continue;
    if (c.wide <= 0) c.lip = s;
    c.wide = s + kEach - c.lip;
  }
  return c.lip > 0 && c.lip + c.wide <= len ? c : Crack{};
}
struct Crossing {
  bool found = false;  // the way from `a` to `b` leads over a crack ahead of him
  bool run = false;    // he is on its line with the speed, or the room for it: run
  float x = 0, y = 0;  // the way to go now, a unit long
};
Crossing crack_crossing(const Server& sv, const NavGraph& g, int me, Vec3f at, Vec3f velocity,
                        Vec3f a, Vec3f b) {
  Crossing out;
  constexpr float kEach = 2;     // nearer than this he is there, units
  constexpr float kMost = 64;    // a longer step of the way is no walk over a crack
  constexpr float kCross = 200;  // the least speed over the crack, units/s
  constexpr float kGain = 2000;  // the ground's acceleration, friction off it, units/s^2
  const float dx = b.x - a.x, dy = b.y - a.y, len = std::sqrt(dx * dx + dy * dy);
  if (len < kEach || len > kMost || std::fabs(b.z - a.z) > 1 || std::fabs(at.z - a.z) > kStepUp)
    return out;
  const float ux = dx / len, uy = dy / len;
  const Crack line = crack_on(sv, g, me, a, ux, uy, len);
  const float lip = line.lip;
  if (line.wide <= 0 || line.wide > kCrack) return out;
  const float along = (at.x - a.x) * ux + (at.y - a.y) * uy;
  if (along > lip || along < -kLook) return out;
  // From where he stands to `b`: as narrow there, and room for the speed before it.
  const float hx = b.x - at.x, hy = b.y - at.y, to_b = std::sqrt(hx * hx + hy * hy);
  if (to_b < kEach) return out;
  const Crack his = crack_on(sv, g, me, at, hx / to_b, hy / to_b, to_b);
  const float speed = (velocity.x * hx + velocity.y * hy) / to_b;
  const float toward = speed > 0 ? speed * speed : 0;
  if (his.wide > 0 && his.wide <= kCrack && toward + 2 * kGain * his.lip >= kCross * kCross) {
    out = {true, true, hx / to_b, hy / to_b};
    return out;
  }
  // Onto the line where the way starts; no pit between him and it.
  const float bx = a.x - at.x, by = a.y - at.y, back = std::sqrt(bx * bx + by * by);
  if (back < 1 || back > kLook || over_harm(sv, at, {a.x, a.y, at.z}, me, &g)) return out;
  out = {true, false, bx / back, by / back};
  return out;
}

}  // namespace

bool over_harm(const Server& sv, Vec3f from, Vec3f to, int me, const NavGraph* g) {
  const HullTrace go = trace_move(sv, from, kPlayerMins, kPlayerMaxs, to, kTraceNoMonsters, me);
  if (go.startsolid) return false;
  Vec3f rest;  // no floor near: not a pit this guard knows, but for a map's void with its trigger
  if (!comes_down(sv, go.endpos, me, rest)) return falls_to_hurt(sv, g, go.endpos, me);
  return harm_at(sv, g, rest) || (g != nullptr && hole_at(sv, *g, from, rest));
}

bool fall_into_harm(const Server& sv, Vec3f origin, Vec3f velocity, float ground, int me,
                    const NavGraph* g) {
  // A lighter gravity's fall lasts longer, by the root of it (space's, an eighth: over the edge at
  // a run he was still in the air after the usual second, and nothing had held him).
  const float gravity = g != nullptr && g->move.gravity > 0 ? g->move.gravity : kGravity;
  const int steps =
      gravity < kGravity ? static_cast<int>(kFlySteps * std::sqrt(kGravity / gravity)) : kFlySteps;
  Vec3f p = origin, v = velocity;
  bool flew = false;
  for (int i = 0; i < steps && ground > 0; i++) {
    // Across: a stair's step (a rise of kStepUp) is climbed; a wall slides it along its face as
    // the move does (a run into dm2's YA pillar slides on off the step), and only a dead stop
    // ends the run.
    const Vec3f start = p;
    for (int tries = 0; tries < 2; tries++) {
      const Vec3f to{p.x + v.x * kFly_dt, p.y + v.y * kFly_dt, p.z};
      HullTrace h = trace_move(sv, p, kPlayerMins, kPlayerMaxs, to, kTraceNoMonsters, me);
      if (h.startsolid) return false;
      bool stepped = false;
      if (h.fraction < 1) {
        const Vec3f up{p.x, p.y, p.z + kStepUp};
        const HullTrace u = trace_move(sv, p, kPlayerMins, kPlayerMaxs, up, kTraceNoMonsters, me);
        const HullTrace s = trace_move(sv, u.endpos, kPlayerMins, kPlayerMaxs,
                                       {to.x, to.y, u.endpos.z}, kTraceNoMonsters, me);
        if (!s.startsolid && s.fraction > h.fraction) {
          h = s;
          stepped = true;
        }
      }
      p = h.endpos;
      if (h.fraction >= 1 || stepped || h.plane.normal.z >= kFloorZ) break;
      const float into = v.x * h.plane.normal.x + v.y * h.plane.normal.y;
      v.x -= h.plane.normal.x * into;
      v.y -= h.plane.normal.y * into;
    }
    const float dx = p.x - start.x, dy = p.y - start.y;
    const float moved = std::sqrt(dx * dx + dy * dy);
    if (moved < 1 && v.z >= 0) return false;  // a dead stop on the floor: the run ends here
    // Down: gravity; a floor lands it (and a step down a stair is a short flight).
    v.z -= gravity * kFly_dt;
    const HullTrace d = trace_move(sv, p, kPlayerMins, kPlayerMaxs, {p.x, p.y, p.z + v.z * kFly_dt},
                                   kTraceNoMonsters, me);
    p = d.endpos;
    if (harm_at(sv, g, p)) return true;
    if (d.fraction < 1 && d.plane.normal.z >= kFloorZ) {
      if (flew && ground < kLandRun) ground = kLandRun;
      flew = false;
      v.z = 0;
      ground -= moved;
    } else {
      flew = true;
    }
  }
  return flew && falls_to_hurt(sv, g, p, me);
}

bool hop_into_harm(const Server& sv, const NavGraph& g, int me, Vec3f origin, Vec3f velocity,
                   const MoveCmd& cmd) {
  if (!nav_harm_near(g, origin, g.hole > 0 ? kHoleNear : kNear)) return false;
  const double yaw = cmd.angles.y * (core::kPi / 180.0);
  const float fx = static_cast<float>(core::libm::cos(yaw)),
              fy = static_cast<float>(core::libm::sin(yaw));
  return hop_off_ledge(sv, g, origin, velocity, cmd.forward * fx + cmd.side * fy,
                       cmd.forward * fy - cmd.side * fx, 0, me);
}

BrinkGuard brink_guard(const Server& sv, const NavGraph& g, int me, Vec3f origin, Vec3f velocity,
                       MoveCmd& cmd, bool fall, std::span<const NavMover> movers, BrinkHand hand) {
  BrinkGuard out;
  const float speed = std::sqrt(velocity.x * velocity.x + velocity.y * velocity.y);
  const bool near = nav_harm_near(g, origin, g.hole > 0 ? kHoleNear : kNear);
  // Under a light gravity a jump no proof stands behind (out of a snag, in a fight) is seconds in
  // the air with hardly a way to steer: not with a pit anywhere it could come down (space: a hop on
  // the spot carried him six seconds out over its shaft).
  if ((cmd.buttons & kButtonJump) != 0 && g.move.gravity > 0 && g.move.gravity < kLight &&
      nav_harm_near(g, origin, kKey * kUpDown / g.move.gravity / 2)) {
    cmd.buttons = static_cast<uint8_t>(cmd.buttons & ~kButtonJump);
    out.ran = out.changed = true;
  }
  const float reach = speed * kFlyReach_s < kFlyReachMost ? speed * kFlyReach_s : kFlyReachMost;
  const bool fly = fall && speed > kRunMin && (near || nav_harm_near(g, origin, kNear + reach));
  if (!near && !fly && hand.drop <= 0) return out;
  out.ran = true;
  // The wish on the plan: forward along the view's yaw, the side to its right.
  const double yaw = cmd.angles.y * (core::kPi / 180.0);
  const float fx = static_cast<float>(core::libm::cos(yaw)),
              fy = static_cast<float>(core::libm::sin(yaw));
  const float rx = fy, ry = -fx;
  float wx = cmd.forward * fx + cmd.side * rx, wy = cmd.forward * fy + cmd.side * ry;
  const float want_x = wx, want_y = wy;
  const auto hops_off = [&](float drop) {
    return hop_off_ledge(sv, g, origin, velocity, wx, wy, drop, me);
  };
  if ((cmd.buttons & kButtonJump) != 0 &&
      ((hand.drop > 0 && hops_off(hand.drop)) || (hand.hop && near && hops_off(0)))) {
    cmd.buttons = static_cast<uint8_t>(cmd.buttons & ~kButtonJump);
    out.changed = true;
  }
  // A step each way round: the wish's share along a way into the pit let go of.
  for (int k = 0; k < 8 && near; k++) {
    const double a = k * (core::kPi / 4);
    const float dx = static_cast<float>(core::libm::cos(a)),
                dy = static_cast<float>(core::libm::sin(a));
    const Vec3f step{origin.x + dx * kLook, origin.y + dy * kLook, origin.z};
    // A mover's top there is the floor (boss1's ferries over the lava: no part of what is traced).
    if (!over_harm(sv, origin, step, me, &g) || nav_on_mover_top(movers, step)) continue;
    // A crack between two floors, the box over it no wider than kCrack, is walked across, not a
    // pit: the floor stands dry just past it (rmine1's catwalks over the lava, a crack between
    // two of them, stood him still at its lip for the whole run).
    const float past = kLook + kCrack;
    if (stands_dry(sv, &g, {origin.x + dx * past, origin.y + dy * past, origin.z}, me)) continue;
    out.ways++;
    const float along = wx * dx + wy * dy;
    if (along > 0) {
      wx -= along * dx;
      wy -= along * dy;
    }
  }
  // BETWEEN TWO PITS: the ways beside the wish took all of it, and the wish itself leads over a dry
  // floor (e3m6's basin, two floors that meet at a corner, a
  // crack between them: he stood at it the rest of the map).
  // A person walks through there at an easy pace.
  const float asked = std::sqrt(want_x * want_x + want_y * want_y);
  if (hand.thin_run > 0 && out.ways >= 2 && asked > 1 &&
      std::sqrt(wx * wx + wy * wy) < kTaken * asked) {
    const float ux = want_x / asked, uy = want_y / asked;
    bool dry = true;
    constexpr int kProbes = 14;                          // to kLook + kCrack
    constexpr float kEach = (kLook + kCrack) / kProbes;  // 4 units
    int wet = 0;                                         // on end: a crack's width so far
    for (int q = 1; q <= kProbes && dry; q++) {
      const float d = static_cast<float>(q) * kEach;
      const Vec3f at{origin.x + ux * d, origin.y + uy * d, origin.z};
      wet = over_harm(sv, origin, at, me, &g) ? wet + 1 : 0;
      dry = static_cast<float>(wet) * kEach <= kCrack && (wet == 0 || q < kProbes);
    }
    if (dry) {
      const float pace = std::fmin(asked, hand.thin_run);
      wx = ux * pace;
      wy = uy * pace;
    }
  }
  // THE CORNER his way turns at, nearer than a step: the ways beside and past it took the wish, yet
  // the floor is dry all the way to it.
  if (hand.step_to != nullptr && out.ways > 0 && asked > 1 && speed < kRunMin &&
      std::sqrt(wx * wx + wy * wy) < kTaken * asked) {
    const float tx = hand.step_to->x - origin.x, ty = hand.step_to->y - origin.y;
    const float far = std::sqrt(tx * tx + ty * ty);
    constexpr float kEach = 4;
    bool dry = far > 1 && far <= kLook && want_x * tx + want_y * ty > kToward * asked * far;
    for (float d = kEach; dry && d < far + kEach; d += kEach) {
      const float at = std::fmin(d, far) / far;
      dry = !over_harm(sv, origin, {origin.x + tx * at, origin.y + ty * at, origin.z}, me, &g);
    }
    const float pace = std::fmin(asked, kCareful);
    if (dry) {
      wx = tx / far * pace;
      wy = ty / far * pace;
    }
    // ROUND A WALL'S CORNER to it: the wish is off his way for a few inches, the floor there dry
    // (waste3's rim over its slime: the wall's end stood between him and the passage beside it).
    const float ux = want_x / asked, uy = want_y / asked;
    bool inch = !dry && ux * tx + uy * ty < kToward * far;
    for (float d = kEach; inch && d <= kInch; d += kEach)
      inch = !over_harm(sv, origin, {origin.x + ux * d, origin.y + uy * d, origin.z}, me, &g);
    if (inch) {
      wx = ux * pace;
      wy = uy * pace;
    }
  }
  // A crack on his way, narrow on the way's line alone.
  if (out.ways > 0 && asked > 1 && std::sqrt(wx * wx + wy * wy) < kTaken * asked)
    for (int q = 0; q < 2 && hand.way[q] != nullptr && hand.way[q + 1] != nullptr; q++) {
      const Crossing c =
          crack_crossing(sv, g, me, origin, velocity, *hand.way[q], *hand.way[q + 1]);
      if (!c.found) continue;
      const float pace = c.run ? kKey : kCareful;
      wx = c.x * pace;
      wy = c.y * pace;
      out.crossing = c.run;
      break;
    }
  // A thin floor, the pit on most sides of him: gone along at an easy pace, as a person does on a
  // rim (a key held a moment too long at a run is over its side).
  if (hand.thin_run > 0 && out.ways >= kThinWays && !out.crossing) {
    const float wish = std::sqrt(wx * wx + wy * wy);
    if (wish > hand.thin_run) {
      wx *= hand.thin_run / wish;
      wy *= hand.thin_run / wish;
    }
  }
  // The run itself: where it carries him a quarter second on, braked when that is the pit; with
  // `fall`, flown on down a stair's steps or a hop's arc to where it lands and runs on.
  if (speed > kRunMin && !out.crossing) {
    const float ahead = speed * kRun_s < kRunMost ? speed * kRun_s : kRunMost;
    const float vx = velocity.x / speed, vy = velocity.y / speed;
    const Vec3f to{origin.x + vx * ahead, origin.y + vy * ahead, origin.z};
    out.run_in = near && over_harm(sv, origin, to, me, &g) && !nav_on_mover_top(movers, to);
    // The far side of a moat stands dry: the pit before it is looked for on the way there.
    if (!out.run_in && near && hand.thin_run > 0 && ahead > kLook) {
      const Vec3f half{(origin.x + to.x) / 2, (origin.y + to.y) / 2, origin.z};
      out.run_in = over_harm(sv, origin, half, me, &g) && !nav_on_mover_top(movers, half);
    }
    if (!out.run_in && fly && fall_into_harm(sv, origin, velocity, ahead, me, &g))
      out.run_in = out.fall_in = true;
    if (out.run_in) {
      const float along = wx * vx + wy * vy;
      wx += (-kKey - along) * vx;
      wy += (-kKey - along) * vy;
    }
  }
  // THE HAND'S TIME: keys pressed now come down `late_s` late, the old ones still pushing. Where
  // the wish (what is left of it) has taken him by then, and the way he slides on stopping from
  // there: over the pit, stop now.
  const float hand_s = hand.late_s;
  if (hand_s > 0 && (near || hand.drop > 0) && !out.run_in && !out.crossing) {
    const float wish = std::sqrt(wx * wx + wy * wy);
    float ax = velocity.x, ay = velocity.y;
    if (wish > 1) {
      const float gain = g.move.accelerate * kKey * hand_s;
      const float along = (velocity.x * wx + velocity.y * wy) / wish;
      const float add = std::fmin(gain, std::fmax(0.f, std::fmin(wish, kKey) - along));
      ax += wx / wish * add;
      ay += wy / wish * add;
    }
    const float then = std::sqrt(ax * ax + ay * ay);
    if (then > kRunMin) {
      const float stop =
          then * then / (2 * (g.move.accelerate * kKey + g.move.friction * then / 2));
      const float slide = stop + kSpare;
      const Vec3f to{origin.x + (velocity.x + ax) / 2 * hand_s + ax / then * slide,
                     origin.y + (velocity.y + ay) / 2 * hand_s + ay / then * slide, origin.z};
      // UP A RAMP the way rises with him: swept level, his box stops at the ramp's own face and no
      // ledge past it is ever seen (city1's round climb: run off nearly every time in a fight).
      const float far = (speed + then) / 2 * hand_s + slide;
      const float rise =
          velocity.z > kClimb && speed > kRunMin ? velocity.z / speed * far + kStepUp : 0;
      const bool pit =
          (near && over_harm(sv, origin, to, me, &g)) ||
          (hand.drop > 0 && over_drop(sv, {origin.x, origin.y, origin.z + rise},
                                      {to.x, to.y, to.z + rise}, hand.drop + rise, me));
      if ((pit && !nav_on_mover_top(movers, to)) ||
          (hand.drop > 0 && passes_under(g, movers, origin, to, hand.drop, hand.board))) {
        out.run_in = true;
        wx = -kKey * ax / then;
        wy = -kKey * ay / then;
      }
    }
  }
  if (out.ways == 0 && !out.run_in) return out;
  const int16_t f = quantize_axis(wx * fx + wy * fy), s = quantize_axis(wx * rx + wy * ry);
  const auto jump_off = static_cast<uint8_t>(cmd.buttons & ~kButtonJump);
  out.changed = out.changed || f != cmd.forward || s != cmd.side || jump_off != cmd.buttons;
  cmd.forward = f;
  cmd.side = s;
  cmd.buttons = jump_off;
  return out;
}

std::vector<Vec3f> way_round_lip(const Server& sv, const NavGraph& g, int me, Vec3f from,
                                 Vec3f to) {
  constexpr float kEach = 8;  // an inch of the floor felt, units
  constexpr int kOut = 12;    // and so many of them each way
  constexpr int kAcross = 2 * kOut + 1;
  constexpr float kDown = 24;      // a drop onto the ledge no deeper, units
  constexpr float kPitBeside = 3;  // a spot beside the pit costs this much more for each way in
  constexpr float kUnknown = 1e9f;
  const float dx = to.x - from.x, dy = to.y - from.y;
  if (std::fabs(dx) > kEach * kOut || std::fabs(dy) > kEach * kOut) return {};
  struct Spot {
    Vec3f at;
    float cost = kUnknown;
    int from = -1;
    bool shut = false;
  };
  std::vector<Spot> spots(static_cast<size_t>(kAcross) * kAcross);
  // One inch on from `a`: up a stair's step, across, and down onto a dry floor.
  const auto inch = [&](Vec3f a, int di, int dj, Vec3f& on) {
    const Vec3f up{a.x, a.y, a.z + kStepUp};
    const Vec3f over{up.x + kEach * static_cast<float>(di), up.y + kEach * static_cast<float>(dj),
                     up.z};
    const HullTrace go = trace_move(sv, up, kPlayerMins, kPlayerMaxs, over, kTraceNoMonsters, me);
    if (go.startsolid || go.fraction < 1) return false;
    const HullTrace down = trace_move(sv, over, kPlayerMins, kPlayerMaxs,
                                      {over.x, over.y, a.z - kDown}, kTraceNoMonsters, me);
    if (down.startsolid || down.fraction >= 1 || down.plane.normal.z < kFloorZ) return false;
    on = down.endpos;
    return !harm_at(sv, &g, on);
  };
  const auto index = [](int i, int j) { return (i + kOut) * kAcross + j + kOut; };
  const int start = index(0, 0);
  spots[static_cast<size_t>(start)].at = from;
  spots[static_cast<size_t>(start)].cost = 0;
  int end = -1;
  while (end < 0) {
    int k = -1;
    float least = kUnknown;
    for (size_t n = 0; n < spots.size(); n++)
      if (!spots[n].shut && spots[n].cost < least) {
        least = spots[n].cost;
        k = static_cast<int>(n);
      }
    if (k < 0) return {};
    Spot& s = spots[static_cast<size_t>(k)];
    s.shut = true;
    if (std::fabs(s.at.x - to.x) <= kEach && std::fabs(s.at.y - to.y) <= kEach &&
        std::fabs(s.at.z - to.z) <= kStepUp) {
      end = k;
      break;
    }
    const int i = k / kAcross - kOut, j = k % kAcross - kOut;
    float beside = 0;  // the ways from here into the pit
    Vec3f on[3][3];
    bool dry[3][3] = {};
    for (int di = -1; di <= 1; di++)
      for (int dj = -1; dj <= 1; dj++) {
        if (di == 0 && dj == 0) continue;
        dry[di + 1][dj + 1] = inch(s.at, di, dj, on[di + 1][dj + 1]);
        const Vec3f step{s.at.x + kEach * static_cast<float>(di),
                         s.at.y + kEach * static_cast<float>(dj), s.at.z};
        if (!dry[di + 1][dj + 1] && over_harm(sv, s.at, step, me, &g)) beside += 1;
      }
    for (int di = -1; di <= 1; di++)
      for (int dj = -1; dj <= 1; dj++) {
        if (!dry[di + 1][dj + 1] || std::abs(i + di) > kOut || std::abs(j + dj) > kOut) continue;
        Spot& n = spots[static_cast<size_t>(index(i + di, j + dj))];
        const float cost = s.cost + (di != 0 && dj != 0 ? 1.5f : 1.f) + kPitBeside * beside;
        if (n.shut || cost >= n.cost) continue;
        n.cost = cost;
        n.at = on[di + 1][dj + 1];
        n.from = k;
      }
  }
  std::vector<Vec3f> way;
  for (int k = end; k != start && k >= 0; k = spots[static_cast<size_t>(k)].from)
    way.push_back(spots[static_cast<size_t>(k)].at);
  std::reverse(way.begin(), way.end());
  return way;
}

bool ramp_held(const Server& sv, const NavGraph& g, int me, Vec3f origin, MoveCmd& cmd) {
  constexpr float kSteep = 0.9f;    // a floor's normal, up: less is steep
  constexpr float kRampHarm = 160;  // harm this near under him, units
  constexpr double kUpRamp = 200;
  if (cmd.forward != 0 || cmd.side != 0 || !nav_harm_near(g, origin, kRampHarm)) return false;
  const HullTrace tr = trace_move(sv, origin, kPlayerMins, kPlayerMaxs,
                                  {origin.x, origin.y, origin.z - 4}, kTraceNoMonsters, me);
  if (tr.fraction >= 1 || tr.startsolid || tr.plane.normal.z >= kSteep) return false;
  const double yaw = cmd.angles.y * (core::kPi / 180.0);
  const double c = core::libm::cos(yaw), n = core::libm::sin(yaw);
  const double nx = tr.plane.normal.x, ny = tr.plane.normal.y;
  const double len = std::sqrt(nx * nx + ny * ny);
  if (!(len > 0)) return false;
  const double ux = -nx / len, uy = -ny / len;
  cmd.forward = static_cast<int16_t>(kUpRamp * (ux * c + uy * n));
  cmd.side = static_cast<int16_t>(kUpRamp * (ux * n - uy * c));
  return true;
}

}  // namespace ge::shooterbots
