// The pilot on the movers (pilot_movers.hpp): a plat stepped onto only at its rest and silent, on
// its top or under it raised, what keeps the pilot at a link's start, the node a plan starts from.
//
// The maintainer's rule: stay clear of a plat until it has come down and is silent, and a player
// walking onto one rises a step (its top is not level with the floor). dm2, 12 ten-minute seeds,
// these rules against the old (a plat boarded within 12 units of its rest, its nodes reached at
// any height, plans from the nearest node): speed 182 -> 203 u/s, frags a minute 8.5 -> 10.4,
// waits 382 -> 197 a match, time stood at a mover 7.4 -> 5.0 %; head to head the side with them
// +16 and +19 u/s, +2.4 frags a match.
//
// ge:summary The pilot on the movers: boarding at rest and silent, on the top or under it raised
// ge:keywords pilot plat mover ride board silent under_raised plan_from mover_in_way on_mover_top
// ge:skill shooterbots bots
// ge:test tests/shooterbots_pilot_test.cpp
#include "bot/brain/pilot_movers.hpp"
#include "bot/brain/pilot_rim.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>
#include <vector>

#include "bot/brain/pilot_step_parts.hpp"
#include "shooter/world.hpp"

namespace ge::shooterbots::pilot_parts {

namespace {

constexpr float kCageFloor = 32;  // feet this near a mover's bottom stand on its floor (a car's is
                                  // 16 thick, the client lags), units
constexpr float kClearIn = 8;     // a player's middle this far inside a mover's box is in it, units
constexpr float kRideRest = 12;   // a ridden mover this far off its rest is away, units
// A rider's run at the middle of what he rides goes on this long after the key is let go (the
// hand's lateness and the ground's friction): pressed until he was there he ran off ware1's plat,
// 56 by 64.
constexpr float kRideCoast_s = 0.2f;
constexpr float kBoardRest = 1;    // a plat this near its rest is down, units
constexpr double kSilent_s = 0.3;  // and still this long is silent: stepped onto, s
constexpr float kOffTop = 80;      // feet this far over a platform's top: past a hop off it, units
constexpr float kRideLag = 24;   // a moving plat's top this near a rider's feet carries him, units
constexpr float kStepOver = 18;  // a mover's top this near a player's feet is a step up, units
constexpr float kOnTop = 15;     // a moving platform's top this far past a spot holds a foot there
constexpr float kLadderLook = 48;    // an edge over a climber looked for this far up, units
constexpr float kLadderCentre = 4;   // off a ladder's middle by this: stepped back across, units
constexpr float kLadderBeside = 24;  // on the floor this far off its line: to its foot first, units
constexpr float kLadderBehind = 40;  // and this far past its foot, the way it is faced, units
constexpr float kUpForAir = 70;      // a swimmer waiting under water looks up this far, degrees
constexpr float kLateDrop = 96;      // dropped onto a floor a platform carried him past, units
constexpr float kLateOut_s = 0.05f;  // under the lintel in this long from a run at it, s
constexpr float kOutLead_s = 0.4f;   // run at its edge this long before the floor is a step up, s
constexpr int kOffLooks = 4;         // the floor looked for on that way, times
constexpr float kWellIn = 4;        // a plat ridden this far in from where his box just fits, units
constexpr float kAtStop = 24;       // a moving platform this near a stop stands at it, units
constexpr float kAfloatNear = 20;   // his place on a raft he waits on, reached within this, units
constexpr float kStops_s = 0.3f;    // a run let go of carries him this long at its speed, s
constexpr float kJumpOn_s = 0.65f;  // from the run-up to down on a platform jumped onto, s
constexpr float kStoodStill_s = 0.05f;  // not moved for longer than this: it stands, s
constexpr float kStepOn_s = 0.5f;  // one that turns there without a wait: stepped onto this near, s

}  // namespace

// Where a moving platform's model stands now (its box's shift from where the nav saw it).
Vec3f platform_at(const NavMover& rest, const NavMover& now) {
  return rest.rest + (now.absmin - rest.absmin);
}

// Whether ridden mover `m` has not moved for a beat (a plat's wait at its rest is silent).
bool silent(const Pilot& p, int32_t m) {
  for (const Pilot::MoverSeen& v : p.movers_seen)
    if (v.ent == m) return p.clock_s - v.moved_at >= kSilent_s;
  return true;  // never seen moving
}

// Each ridden mover's height noted, and when it moved.
void see_movers(Pilot& p, const PilotSense& s) {
  for (const NavMover& now : s.movers) {
    const NavMover* rest = mover_of(p.g->movers, now.ent);
    if (rest == nullptr || !ridden(*rest)) continue;
    Pilot::MoverSeen* slot = nullptr;  // its own, else the first free
    for (Pilot::MoverSeen& v : p.movers_seen) {
      if (v.ent == now.ent) {
        slot = &v;
        break;
      }
      if (slot == nullptr && v.ent < 0) slot = &v;
    }
    if (slot == nullptr) continue;
    if (slot->ent == now.ent && slot->z != now.absmin.z) {
      slot->moved_at = p.clock_s;
      slot->up = now.absmin.z > slot->z;
    }
    const Vec3f went = now.absmin - slot->at;
    if (slot->ent != now.ent || dot(went, went) > 0) {
      const float took = static_cast<float>(p.clock_s - slot->at_s);
      constexpr float kAFrame = 0.5f;  // a step longer ago than this tells no speed
      slot->vel = slot->ent == now.ent && took > 0 && took < kAFrame ? went * (1 / took) : Vec3f{};
      slot->at = now.absmin;
      slot->at_s = p.clock_s;
    }
    slot->ent = now.ent;
    slot->z = now.absmin.z;
  }
}

bool drops_to_platform(const Pilot& p, const NavLink& l) {
  const bool level = p.set.lip_walk > 0 && l.kind == NavKind::walk && l.stop >= 0;
  if (!p.set.ledge_stop || (l.kind != NavKind::drop && !level) || l.mover < 0) return false;
  const NavMover* m = mover_of(p.g->movers, l.mover);
  return m != nullptr && moving_platform(*m);
}

bool on_mover_top(const Pilot& p, const PilotSense& s, int32_t ent) {
  const NavMover* rest = mover_of(p.g->movers, ent);
  const NavMover* now = mover_of(s.movers, ent);
  if (rest == nullptr || now == nullptr || !ridden(*rest)) return true;
  // A player stepping on rises onto its top (not level with the floor); one under it raised has
  // not. A moving one's height as the client has it lags the rider's by up to a frame's travel.
  const float feet = s.origin.z + kPlayerMins.z;
  const float tol = silent(p, ent) ? kStandUp : kRideLag;
  return feet >= now->absmax.z - tol && feet <= now->absmax.z + tol;
}

// (e1m4's ledge over the lava, its door sunk into the floor: the start of the jump down is at the
// lip, where the brink's hand lets no walk end, and he stood on the door for the rest of the map.)
bool runs_past(const Pilot& p, const PilotSense& s, int32_t ent) {
  if (ent < 0) return true;
  const NavMover* rest = mover_of(p.g->movers, ent);
  const NavMover* now = mover_of(s.movers, ent);
  if (rest == nullptr || now == nullptr || ridden(*rest)) return false;
  return silent(p, ent) && (now->absmax.z <= s.origin.z + kPlayerMins.z + kStandUp ||
                            now->absmin.z >= s.origin.z + kPlayerMaxs.z);
}

bool stands_in_fall(Vec3f a, Vec3f b, Vec3f mins, Vec3f maxs) {
  constexpr float kSkin = 2;  // a network box is a unit wider each way, units
  const Vec3f lo{std::min(a.x, b.x), std::min(a.y, b.y), std::min(a.z, b.z)};
  const Vec3f hi{std::max(a.x, b.x), std::max(a.y, b.y), std::max(a.z, b.z)};
  return lo.x + kPlayerMins.x < maxs.x - kSkin && hi.x + kPlayerMaxs.x > mins.x + kSkin &&
         lo.y + kPlayerMins.y < maxs.y - kSkin && hi.y + kPlayerMaxs.y > mins.y + kSkin &&
         lo.z + kPlayerMins.z < maxs.z - kSkin && hi.z + kPlayerMaxs.z > mins.z + kSkin;
}

// Whether the way from `a` to `b` runs over the top of mover `now` and falls clear of its side: it
// is no wall in that fall (e4m4's raised gate: he stood on it for minutes at a time, the drop down
// behind it waiting for it to sink). A campaign's bot only.
bool falls_beside(const Pilot& p, Vec3f a, Vec3f b, const NavMover& now) {
  constexpr float kSkin = 2;
  if (p.set.lip_walk <= 0 || a.z + kPlayerMins.z < now.absmax.z - kSkin) return false;
  return b.x + kPlayerMins.x >= now.absmax.x - kSkin ||
         b.x + kPlayerMaxs.x <= now.absmin.x + kSkin ||
         b.y + kPlayerMins.y >= now.absmax.y - kSkin || b.y + kPlayerMaxs.y <= now.absmin.y + kSkin;
}

bool aboard(const Pilot& p, const PilotSense& s, int32_t ent) {
  const NavMover* rest = mover_of(p.g->movers, ent);
  const NavMover* now = mover_of(s.movers, ent);
  if (rest == nullptr || now == nullptr || !ridden(*rest)) return false;
  // (Not `onground`: a plat starting up lifts its rider off it for a frame.)
  return on_mover_top(p, s, ent) && s.origin.x + kPlayerMaxs.x > now->absmin.x &&
         s.origin.x + kPlayerMins.x < now->absmax.x && s.origin.y + kPlayerMaxs.y > now->absmin.y &&
         s.origin.y + kPlayerMins.y < now->absmax.y;
}

bool leaves_platform(const Pilot& p, const PilotSense& s, int32_t a, int32_t b) {
  const int32_t m = p.set.lip_walk > 0 ? node(*p.g, a).mover : -1;
  return m >= 0 && node(*p.g, b).mover != m && aboard(p, s, m);
}

// Whether the link's mover keeps the pilot at its start now. A ride's plat away from its rest
// with a swimmer under its top (`floor_swim`: on a pool's floor under a raised plat, which a plat
// coming down onto him sends back up, so it would never come for him) is in his way too, and with
// `under_plat` one he stands under on dry ground.
// On the map's own floor (the movers left out): a trace a little way down from him meets it.
static bool on_world_floor(const PilotSense& s) {
  if (s.world == nullptr) return false;
  const HullTrace tr = player_trace(*s.world, s.origin, {s.origin.x, s.origin.y, s.origin.z - 4});
  return tr.fraction < 1 && !tr.startsolid;
}

bool coasts_to(const PilotSense& s, Vec3f spot, float d) {
  if (d < 1) return true;
  const float on =
      ((spot.x - s.origin.x) * s.velocity.x + (spot.y - s.origin.y) * s.velocity.y) / d;
  return on * kRideCoast_s >= d;
}

bool floor_all_along(const PilotSense& s, Vec3f go, float down_to) {
  constexpr float kEvery = 16;  // units
  const float far = across({}, go);
  const int steps = 1 + static_cast<int>(far / kEvery);
  for (int k = 1; k <= steps; k++) {
    const float at = static_cast<float>(k) / static_cast<float>(steps);
    const Vec3f o{s.origin.x + go.x * at, s.origin.y + go.y * at, s.origin.z + kStepHeight};
    const HullTrace down = player_trace(*s.world, o, {o.x, o.y, o.z - kStepHeight - down_to});
    if (!down.startsolid && down.fraction >= 1) return false;
  }
  return true;
}

void clear_on_floor(const Pilot& p, const PilotSense& s, Vec3f away, Want& w) {
  constexpr float kStep = 32;  // the floor looked for this far that way, units
  const float far = across({}, away);
  if (p.set.lip_walk <= 0 || !s.onground || s.world == nullptr || far <= 0) return;
  const double rel = static_cast<double>(heading(away.x, away.y) - p.yaw) * (core::kPi / 180);
  const float pace = floor_all_along(s, away * (kStep / far), kClearDrop) ? w.forward : 0;
  w.yaw = p.yaw;
  w.forward = pace * static_cast<float>(core::libm::cos(rel));
  w.side = -pace * static_cast<float>(core::libm::sin(rel));
}

bool belt_drags(Pilot& p, const PilotSense& s, float dt) {
  constexpr float kFelt_s = 0.25f;  // the pull is known after about this long on it
  constexpr float kJump = 200;      // moved further than this in a command: put there, not carried
  constexpr float kPull = 100;      // a pull this strong is worth a hop, units/s
  constexpr float kRun = 100;       // and only while he runs
  if (dt <= 0) return false;
  const Vec3f moved = s.origin - p.belt_from;
  if (!p.set.belt_hop) {
    p.belt_from = s.origin;
    return false;
  }
  if (p.belt_on && s.onground && across({}, moved) < kJump) {
    const float share = std::min(1.f, dt / kFelt_s);
    p.belt.x += (moved.x / dt - s.velocity.x - p.belt.x) * share;
    p.belt.y += (moved.y / dt - s.velocity.y - p.belt.y) * share;
  }
  p.belt_from = s.origin;
  p.belt_on = s.onground;
  const float pull = across({}, p.belt), run = across({}, s.velocity);
  if (!s.onground || pull < kPull || run < kRun) return false;
  return p.belt.x * s.velocity.x + p.belt.y * s.velocity.y < -0.5f * pull * run;
}

bool hop_the_belt(Pilot& p, const PilotSense& s, float dt, bool platform_ahead, Want& w) {
  const bool dragged = belt_drags(p, s, dt);  // felt every command, hopping or not
  switch (p.mode) {
    case PilotMode::wait:
    case PilotMode::ride:
      return false;
    default:
      break;
  }
  if (platform_ahead || !dragged) return false;
  w.jump = !p.jump_pressed;
  return true;
}

bool rises(const NavMover& m, Vec3f by, Vec3f& lo, Vec3f& hi) {
  float best = 1e30f;
  for (size_t k = 0; k < m.stops.size(); k++) {
    const Vec3f a = m.stops[k] - m.rest, b = m.stops[(k + 1) % m.stops.size()] - m.rest;
    const float up = std::fabs(b.z - a.z);
    if (across(a, b) > 1 || up <= kStepHeight) continue;
    // The leg of its way that is straight up and nearest him: one that goes on level from there
    // (e3m4's, round the well and over the wall) is not in the way all along it.
    const Vec3f base{m.absmin.x + a.x, m.absmin.y + a.y, m.absmin.z + std::min(a.z, b.z)};
    const Vec3f top{m.absmax.x + a.x, m.absmax.y + a.y, m.absmax.z + std::max(a.z, b.z)};
    const float far = across(by, {(base.x + top.x) * 0.5f, (base.y + top.y) * 0.5f, 0});
    if (best < 1e30f && std::fabs(far - best) <= 1 && across(base, lo) <= 1) {
      // The same way up in parts (`nav_pass_floors`): all of it.
      lo.z = std::min(lo.z, base.z);
      hi.z = std::max(hi.z, top.z);
      continue;
    }
    if (far >= best) continue;
    best = far;
    lo = base;
    hi = top;
  }
  return best < 1e30f;
}

// Whether a mover standing still `up` off its rest is at neither end of its travel: held there by
// whoever is under it (bunk1's crusher floor hung on a partner in its pit, who took it for one at
// rest, with the leader on top of it, to the end of the map).
static bool hung(const NavMover& m, float up) {
  return std::abs(up) > kRideRest && std::abs(up - m.travel.z) > kRideRest;
}

const NavMover* over_him(const Pilot& p, const PilotSense& s, float margin) {
  if (!p.set.under_plat) return nullptr;
  const float feet = s.origin.z + kPlayerMins.z;
  for (const NavMover& rm : p.g->movers) {
    if (!ridden(rm) || moving_platform(rm)) continue;
    const NavMover* nm = mover_of(s.movers, rm.ent);
    if (nm == nullptr) continue;
    const float up = nm->absmin.z - rm.absmin.z;
    if (silent(p, rm.ent) && !hung(rm, up)) continue;
    if ((up <= kRideRest && up >= -kRideRest) || aboard(p, s, rm.ent)) continue;
    // Standing on its bottom (a car's floor inside its box: base2's lift down to bunk1, ridden
    // in, is no plat coming down on him). Not on the map's own floor at its bottom: a slab on legs
    // (bunk1's sinking floor, raised) has its box's bottom at the floor of the recess under it,
    // where he stood as a car's rider and was pinned when it came down.
    if (feet >= nm->absmin.z && feet <= nm->absmin.z + kCageFloor && !on_world_floor(s)) continue;
    if (s.origin.x + kPlayerMaxs.x > nm->absmin.x - margin &&
        s.origin.x + kPlayerMins.x < nm->absmax.x + margin &&
        s.origin.y + kPlayerMaxs.y > nm->absmin.y - margin &&
        s.origin.y + kPlayerMins.y < nm->absmax.y + margin && nm->absmax.z > feet + kStepHeight &&
        nm->absmin.z < s.origin.z + kPlayerMaxs.z)
      return &rm;
  }
  return nullptr;
}

bool boards_platform(const NavGraph& g, const NavLink& l, int32_t a, int32_t b) {
  if ((l.kind != NavKind::walk && l.kind != NavKind::drop) || l.mover < 0 ||
      node(g, b).mover != l.mover || node(g, a).mover == l.mover)
    return false;
  const NavMover* m = mover_of(g.movers, l.mover);
  return m != nullptr && moving_platform(*m);
}

bool leaves_platform(const Pilot& p, const PilotSense& s, const NavLink& l, int32_t a, int32_t b) {
  constexpr float kSunk = 40;  // gone down this far since the stop, the run off it still lands
  const NavGraph& g = *p.g;
  if ((l.kind != NavKind::walk && l.kind != NavKind::drop) || node(g, a).mover < 0 ||
      node(g, a).mover != l.mover || node(g, b).mover == l.mover)
    return false;
  const NavMover* m = mover_of(g.movers, l.mover);
  const Vec3f at = node(g, a).origin;
  return m != nullptr && moving_platform(*m) && s.origin.z > at.z - kSunk &&
         s.origin.z > node(g, b).origin.z - kStepHeight;
}

void board_the_nearer(Pilot& p, const PilotSense& s) {
  const NavGraph& g = *p.g;
  // The boarding ahead of him, within the next two links.
  size_t i = p.k;
  const NavLink* on = nullptr;
  for (; i + 1 < p.route.size() && i < p.k + 2; i++) {
    const NavLink* l = link_of(g, p.route[i], p.route[i + 1]);
    if (l != nullptr && boards_platform(g, *l, p.route[i], p.route[i + 1])) {
      on = l;
      break;
    }
  }
  if (on == nullptr || !mover_in_way(p, s, *on, p.route[i], p.route[i + 1])) return;
  const int32_t held = on->mover;
  const auto same = [&](int32_t n, int32_t as) {
    const Vec3f d = node(g, n).origin - node(g, as).origin;
    return d.x * d.x + d.y * d.y + d.z * d.z < 1;
  };
  const NavNode& from = node(g, p.route[i]);
  for (int32_t li = from.first_link; li < from.first_link + from.links; li++) {
    const NavLink& l = g.links[static_cast<size_t>(li)];
    if (l.mover == held || !boards_platform(g, l, p.route[i], l.to) ||
        !same(l.to, p.route[i + 1]) || mover_in_way(p, s, l, p.route[i], l.to))
      continue;
    // The same way on it: each place he goes to on the one held, on this one, and off it where he
    // meant to step off.
    std::vector<int32_t> way{l.to};
    size_t k = i + 2;
    bool whole = true;
    for (; whole && k < p.route.size() && node(g, p.route[k]).mover == held; k++) {
      const NavNode& at = node(g, way.back());
      whole = false;
      for (int32_t lj = at.first_link; !whole && lj < at.first_link + at.links; lj++) {
        const NavLink& m = g.links[static_cast<size_t>(lj)];
        if (node(g, m.to).mover != l.mover || !same(m.to, p.route[k])) continue;
        way.push_back(m.to);
        whole = true;
      }
    }
    if (!whole || (k < p.route.size() && link_of(g, way.back(), p.route[k]) == nullptr)) continue;
    std::copy(way.begin(), way.end(), p.route.begin() + static_cast<std::ptrdiff_t>(i) + 1);
    return;
  }
}

// Whether the jump `l` onto the top of a platform that rises and sinks between two stops, a moment
// at the one it is boarded at, comes down with the platform there when it is begun now, from the
// run-up's start or a standing jump's foot (cool1's pumps: half a second at the bottom, his flight
// two thirds of one; jumped at as they stood there, he met their side seven times in ten). Nothing
// for any other link or platform.
static std::optional<bool> lands_in_step(const Pilot& p, const PilotSense& s, const NavLink& l,
                                         int32_t a, int32_t b) {
  constexpr float kMoment_s = 1;      // a longer wait is caught as it stands there
  constexpr float kRun = 300;         // the run to the lip and the flight, units a second
  constexpr float kOff_s = 0.1f;      // getting up to it
  constexpr float kStand_s = 0.5f;    // a standing jump up and onto it, at the least
  constexpr float kMoving_s = 0.15f;  // it moves when its height changed this lately
  constexpr float kNear = 12;         // this near the stop as he lands is at it, units
  if (l.kind != NavKind::jump || l.mover < 0 || l.stop < 0 || node(*p.g, a).mover == l.mover)
    return std::nullopt;
  const NavMover* rest = mover_of(p.g->movers, l.mover);
  const NavMover* now = mover_of(s.movers, l.mover);
  if (rest == nullptr || now == nullptr || rest->stops.size() != 2 || l.stop > 1 ||
      rest->stop_wait_s.size() != 2 || rest->speed <= 0 || elevator(*rest))
    return std::nullopt;
  const auto k = static_cast<size_t>(l.stop);
  const float wait = rest->stop_wait_s[k], over = rest->stop_wait_s[1 - k];
  const Vec3f far = rest->stops[1 - k] - rest->stops[k];
  if (wait <= 0 || wait > kMoment_s || across({}, far) > 1 || far.z == 0) return std::nullopt;
  const Pilot::MoverSeen* seen = nullptr;
  for (const Pilot::MoverSeen& v : p.movers_seen)
    if (v.ent == l.mover) seen = &v;
  if (seen == nullptr || seen->moved_at < 0) return std::nullopt;
  const Vec3f S = node(*p.g, a).origin, T = node(*p.g, b).origin;
  const float flight = across(S, T) / kRun;
  const float lead = l.speed > 0 ? across(s.origin, S) / kRun + kOff_s + flight
                                 : std::max(kStand_s, flight + kOff_s);
  // Until it is at the stop next, and gone from it again.
  const float still = static_cast<float>(p.clock_s - seen->moved_at);
  const float dz = platform_at(*rest, *now).z - rest->stops[k].z;
  const float way = far.z < 0 ? -far.z : far.z, off = dz < 0 ? -dz : dz;
  float in = 0, out = wait - still;
  if (still < kMoving_s) {
    const bool away = seen->up == (far.z > 0);
    in = (away ? 2 * way - off : off) / rest->speed + (away ? over : 0.f);
    out = in + wait;
  } else if (off > way * 0.5f) {  // stood at its other stop
    in = way / rest->speed + std::max(0.f, over - still);
    out = in + wait;
  }
  const float slack = kNear / rest->speed;
  const float round = 2 * way / rest->speed + wait + over;
  float at = lead;
  while (at >= 0) {
    if (at >= in - slack && at <= out + slack) return true;
    at -= round;
  }
  return false;
}

bool jump_out_of_step(const Pilot& p, const PilotSense& s, const NavLink& l, int32_t a, int32_t b) {
  if (const auto there = passing_in_step(p, s, l, a, b)) return !*there;
  return !lands_in_step(p, s, l, a, b).value_or(true);
}

bool round_open_leaf(Pilot& p, const NavMover& now, float dt) {
  constexpr float kOpenStill_s = 0.25f;
  const Vec3f moved = now.absmin - p.wait_at;
  p.wait_at = now.absmin;
  p.open_still_s = dot(moved, moved) > 0 ? 0 : p.open_still_s + dt;
  const bool long_wait = p.wait_s > p.set.wait_s;
  if (!long_wait && p.open_still_s < kOpenStill_s) return false;
  const NavGraph& g = *p.g;
  const size_t before = p.cut.size();
  bool free = false;
  for (size_t a = 0; a < g.nodes.size(); a++) {
    const NavNode& n = g.nodes[a];
    for (int32_t k = 0; k < n.links; k++) {
      const NavLink& l = g.links[static_cast<size_t>(n.first_link) + static_cast<size_t>(k)];
      if (l.mover != now.ent) continue;
      const Vec3f to = node(g, l.to).origin;
      if (leaf_in_way(n.origin, to, from_take_off(l.kind, to, now.absmin, now.absmax), now.absmin,
                      now.absmax))
        p.cut.push_back({static_cast<int32_t>(a), l.to, l.kind, l.time_s});
      else
        free = true;
    }
  }
  if (free || long_wait) return true;
  p.cut.resize(before);
  p.open_still_s = 0;  // looked at again a moment on (a secret door between its two moves)
  return false;
}

bool carried_to_goal(const Pilot& p, const PilotSense& s) {
  constexpr float kUnderWay = 12;  // this far over its rest it has started up, units
  if (p.g == nullptr || p.goal < 0) return false;
  const NavGraph& g = *p.g;
  const Vec3f goal = node(g, p.goal).origin;
  const Vec3f lo = s.origin + kPlayerMins, hi = s.origin + kPlayerMaxs;
  for (const NavMover& m : s.movers) {
    if (lo.x >= m.absmax.x || hi.x <= m.absmin.x || lo.y >= m.absmax.y || hi.y <= m.absmin.y ||
        lo.z < m.absmax.z - kStepHeight || lo.z > m.absmax.z + kStandUp || goal.x < m.absmin.x ||
        goal.x > m.absmax.x || goal.y < m.absmin.y || goal.y > m.absmax.y || goal.z > s.origin.z)
      continue;
    const NavMover* rest = mover_of(g.movers, m.ent);
    if (rest != nullptr && ridden(*rest) && rest->by_touch &&
        m.absmin.z > rest->absmin.z + kUnderWay)
      return true;
  }
  return false;
}

bool off_what_floats(Pilot& p, const PilotSense& s, Vec3f to, Want& w) {
  constexpr float kUnder = 32;  // his way down this near its edge is under it, units
  const Vec3f lo = s.origin + kPlayerMins, hi = s.origin + kPlayerMaxs;
  for (const NavMover& m : s.movers) {
    if (lo.x >= m.absmax.x || hi.x <= m.absmin.x || lo.y >= m.absmax.y || hi.y <= m.absmin.y ||
        lo.z < m.absmax.z - kStepHeight || lo.z > m.absmax.z + kStandUp ||
        to.x < m.absmin.x - kUnder || to.x > m.absmax.x + kUnder || to.y < m.absmin.y - kUnder ||
        to.y > m.absmax.y + kUnder)
      continue;
    // The side least far to his box's far edge, one with room to go down past it before any other
    // (city1's lift up out of the pool: open on one side only, and it never sank while he pressed
    // at the wall on another).
    float side[4] = {m.absmax.x - lo.x, hi.x - m.absmin.x, m.absmax.y - lo.y, hi.y - m.absmin.y};
    const float yaws[4] = {0, 180, 90, 270};
    constexpr Vec3f kWay[4] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}};
    constexpr float kPast = 0.5f, kWalled = 4096;
    if (s.world != nullptr)
      for (size_t k = 0; k < 4; k++) {
        const Vec3f past = s.origin + kWay[k] * (side[k] + kPast);
        const HullTrace out = player_trace(*s.world, s.origin, past);
        const HullTrace down =
            player_trace(*s.world, past, past - Vec3f{0, 0, 2 * kStepHeight + kPast});
        if (out.fraction < 1 || down.fraction < 1) side[k] += kWalled;
      }
    size_t near = 0;
    for (size_t k = 1; k < 4; k++)
      if (side[k] < side[near]) near = k;
    w.yaw = unwrap(yaws[near], p.yaw);
    w.forward = 1;
    w.side = 0;
    p.brink_free = true;  // the water under it is where he goes
    return true;
  }
  return false;
}

float still_waits(const Pilot& p, const NavMover* rest) {
  constexpr float kStillWaits = 6;
  if (rest == nullptr || !rest->top_called) return kStillWaits;
  return p.set.lip_walk > 0 ? 0.f : 1.f;
}

bool never_waits(const NavMover& m) {
  return std::none_of(m.stop_wait_s.begin(), m.stop_wait_s.end(), [](float w) { return w > 0; });
}

void watch_platform(Pilot& p, const PilotSense& s, int32_t ent, float dt) {
  const NavMover* now = ent >= 0 ? mover_of(s.movers, ent) : nullptr;
  if (now == nullptr || p.plat_seen != ent) {
    p.plat_seen = now != nullptr ? ent : -1;
    p.plat_at = now != nullptr ? now->absmin : Vec3f{};
    p.plat_way = {};
    p.plat_still_s = 0;
    return;
  }
  const Vec3f moved = now->absmin - p.plat_at;
  p.plat_at = now->absmin;
  if (dot(moved, moved) > 0.01f) {
    p.plat_way = moved;
    p.plat_still_s = 0;
  } else {
    p.plat_still_s += dt;
  }
}

void watch_gate(Pilot& p, const PilotSense& s, const NavLink& l, int32_t a, int32_t b) {
  const NavMover* rest = l.mover >= 0 ? mover_of(p.g->movers, l.mover) : nullptr;
  const NavMover* now = l.mover >= 0 ? mover_of(s.movers, l.mover) : nullptr;
  if (rest == nullptr || now == nullptr || ridden(*rest)) return;
  if (length(now->absmin - rest->absmin) < 1) return;
  const Vec3f from = node(*p.g, a).origin, to = node(*p.g, b).origin;
  if (!leaf_in_way(from, to, false, rest->absmin, rest->absmax)) p.thwarted_s = p.clock_s;
}

namespace {

// A PISTON: a platform that goes straight up and down and stands at its lowest stop `k` for less
// than a jump onto it takes.
bool piston(const NavMover& m, size_t k) {
  if (k >= m.stop_wait_s.size() || m.stop_wait_s[k] <= 0 || m.stop_wait_s[k] >= kJumpOn_s)
    return false;
  return std::all_of(m.stops.begin(), m.stops.end(), [&](Vec3f o) {
    return o.x == m.stops[k].x && o.y == m.stops[k].y && o.z >= m.stops[k].z;
  });
}

// Whether a jump onto piston `m` at its lowest stop, `up` over it now, goes now: as it comes down
// the last of its way, so that he lands on it standing. Begun only once it stood there, it rose
// into his flight and knocked him off (cool1's rock on its way up out of the rubble).
bool piston_goes(const Pilot& p, const NavMover& m, size_t k, float up) {
  if (p.mode != PilotMode::wait && up <= kAtStop) return true;
  if (p.plat_still_s > kStoodStill_s)
    return up <= kAtStop && m.stop_wait_s[k] - p.plat_still_s > kJumpOn_s;
  return p.plat_way.z < 0 && up <= m.speed * kJumpOn_s;
}

}  // namespace

bool slot_beside(const MoveWorld& w, Vec3f a, Vec3f b, Vec3f lo, Vec3f hi) {
  constexpr float kSlotRoom = 3;
  if (!leaf_in_way(a, b, false, lo, hi)) return false;
  Vec3f dir{b.x - a.x, b.y - a.y, 0};
  const float len = normalize(dir);
  if (len == 0) return false;
  const Vec3f mid = (lo + hi) * 0.5f;
  const float along = (mid.x - a.x) * dir.x + (mid.y - a.y) * dir.y;
  if (along <= 0 || along >= len) return false;  // the door is beside one of its ends only
  const float right = (mid.x - a.x) * dir.y - (mid.y - a.y) * dir.x;
  const float off = right > 0 ? -kSlotRoom : kSlotRoom;
  const Vec3f p{a.x + dir.x * along, a.y + dir.y * along, a.z + (b.z - a.z) * (along / len) + 1};
  return player_trace(w, p, {p.x + dir.y * off, p.y - dir.x * off, p.z}).fraction < 1;
}

bool steps_off_now(const Pilot& p, const PilotSense& s, const NavMover& m, const NavNode& to) {
  const float up = s.origin.z - to.origin.z;
  const NavMover* now = mover_of(s.movers, m.ent);
  // (Run at as it comes up to the floor: a step under it by the time he is at its edge.)
  if (s.world == nullptr || now == nullptr || !aboard(p, s, m.ent) || up > kLateDrop ||
      up <= -kStepHeight - m.speed * kOutLead_s)
    return false;
  const float z = std::max(s.origin.z, to.origin.z) + 1;
  for (const float at : {z, z + m.speed * kLateOut_s}) {
    if (player_trace(*s.world, {s.origin.x, s.origin.y, at}, {to.origin.x, to.origin.y, at})
            .fraction < 1)
      return false;
  }
  // Floor all the way from the platform's edge on.
  const Vec3f way = to.origin - s.origin;
  for (int i = 1; i <= kOffLooks; ++i) {
    const float f = static_cast<float>(i) / kOffLooks;
    const Vec3f o{s.origin.x + way.x * f, s.origin.y + way.y * f, z};
    if (o.x > now->absmin.x + kPlayerMins.x && o.x < now->absmax.x + kPlayerMaxs.x &&
        o.y > now->absmin.y + kPlayerMins.y && o.y < now->absmax.y + kPlayerMaxs.y)
      continue;
    if (player_trace(*s.world, o, {o.x, o.y, to.origin.z - kStepHeight}).fraction == 1)
      return false;
  }
  return true;
}

bool mover_in_way(const Pilot& p, const PilotSense& s, const NavLink& l, int32_t a, int32_t b) {
  return mover_in_way(p, s, l, a, b, p.set.under_plat);
}

bool mover_in_way(const Pilot& p, const PilotSense& s, const NavLink& l, int32_t a, int32_t b,
                  bool under) {
  // (`under_plat`) Another ridden mover on its way, away from its rest, whose box takes the place
  // the link goes to: waited for out of its reach (bunk1's floor that sinks, called by its button
  // beside the pit: walked into as it came down, along nodes of the pit's rim the mover does not
  // hold, he was pinned under it in its recess and it stalled on him for good).
  if (under) {
    // One on its way near him now (`over_him`): no link is his until he is clear of it (the next
    // link's place outside it, his way there crossed under it).
    if (p.crushing) return true;
    const NavNode& nb = node(*p.g, b);
    for (const NavMover& rm : p.g->movers) {
      if (!ridden(rm) || moving_platform(rm)) continue;
      const NavMover* nm = mover_of(s.movers, rm.ent);
      if (nm == nullptr) continue;
      const float up = nm->absmin.z - rm.absmin.z;
      if ((up <= kRideRest && up >= -kRideRest) || aboard(p, s, rm.ent)) continue;
      // Raised and still, a few units of it over the way: gone round (`pillar_aside`).
      if (const Vec3f by = pillar_by(p, s, rm, a, b); by.x != 0 || by.y != 0) continue;
      // Already inside it (its middle over him): on out, never held there; held (to step clear)
      // only while it comes down on him.
      if (s.origin.x > nm->absmin.x + kClearIn && s.origin.x < nm->absmax.x - kClearIn &&
          s.origin.y > nm->absmin.y + kClearIn && s.origin.y < nm->absmax.y - kClearIn) {
        if (over_him(p, s, 0) == &rm) return true;
        continue;
      }
      // On its way, a run's length short of it too: at a run he was a step inside before the
      // link that went in was his.
      const float m = silent(p, rm.ent) ? 0 : kCrushNear;
      if (nb.origin.x + kPlayerMaxs.x > nm->absmin.x - m &&
          nb.origin.x + kPlayerMins.x < nm->absmax.x + m &&
          nb.origin.y + kPlayerMaxs.y > nm->absmin.y - m &&
          nb.origin.y + kPlayerMins.y < nm->absmax.y + m &&
          nm->absmax.z > nb.origin.z + kPlayerMins.z + kStepHeight &&
          nm->absmin.z < nb.origin.z + kPlayerMaxs.z)
        return true;
    }
  }
  if (l.mover < 0) return false;
  const NavMover* rest = mover_of(p.g->movers, l.mover);
  const NavMover* now = mover_of(s.movers, l.mover);
  if (rest == nullptr || now == nullptr) return false;
  if (moving_platform(*rest)) {
    // A MOVING PLATFORM: a ride is never waited for (it carries him); onto it, the spot on its top
    // he steps to must be under its top now (it moves on under him); off it, it stands at the stop.
    if (l.kind == NavKind::ride || l.stop < 0) return false;
    // (From the floor he stands at its run-up's start till then, `jump_out_of_step`; on a platform
    // of his own he only keeps his feet.)
    if (const auto there = passing_in_step(p, s, l, a, b)) return !*there && transfer(*p.g, l, a);
    if (const auto there = stepping_in_step(p, s, l, a, b)) return !*there;
    const NavNode& nb = node(*p.g, b);
    // Off it, and he stands down there on the floor beside it already: it has nothing to wait for
    // (ware2's ledge, run to off the stop over it: he stood on it till the platform came round);
    // nor has he in the air past its edge, on his way down there.
    const bool past_it =
        s.origin.x < now->absmin.x + kPlayerMins.x || s.origin.x > now->absmax.x + kPlayerMaxs.x ||
        s.origin.y < now->absmin.y + kPlayerMins.y || s.origin.y > now->absmax.y + kPlayerMaxs.y;
    if (p.set.board_free && nb.mover != l.mover && node(*p.g, a).mover == l.mover &&
        (s.onground || past_it) && !aboard(p, s, l.mover) &&
        s.origin.z > nb.origin.z - kStepHeight && s.origin.z < node(*p.g, a).origin.z + kStepHeight)
      return false;
    if (p.set.board_free && nb.mover != l.mover && steps_off_now(p, s, *rest, nb)) return false;
    // Onto it, it waits at the stop of the node stepped to, as a step off it does: at another
    // stop the node's spot may lie under its top too, and the ride planned from it starts from
    // the wrong end (boss1's ferry, boarded at its far stop: he jumped for the ledge from the
    // near end, into the lava).
    if (nb.mover == l.mover && node(*p.g, a).mover != l.mover) {
      const Vec3f d = platform_at(*rest, *now) - rest->stops[static_cast<size_t>(l.stop)];
      // One that turns there without waiting is stepped onto as it comes in, as a person does
      // (e3m6's lava ferry stood within `kAtStop` a third of a second in seven: he watched it
      // come and go for two minutes).
      const float in = passing_s(*rest, static_cast<size_t>(l.stop)) > 0 || never_waits(*rest)
                           ? std::max(kAtStop, rest->speed * kStepOn_s)
                           : kAtStop;
      // Jumped onto: held at the jump's start till it would land in step (`jump_out_of_step`).
      if (lands_in_step(p, s, l, a, b)) return false;
      const size_t stop = static_cast<size_t>(l.stop);
      if (l.kind == NavKind::jump && piston(*rest, stop)) {
        if (!piston_goes(p, *rest, stop, d.z)) return true;
      } else if (d.x * d.x + d.y * d.y + d.z * d.z > in * in ||
                 (in > kAtStop && d.z > kStepHeight &&
                  rest->stops[(stop + 1) % rest->stops.size()].z > rest->stops[stop].z)) {
        return true;  // (on its way up and past the floor already: a wall, or the way under it)
      }
    }
    if (nb.mover == l.mover) {
      const Vec3f o = nb.origin;
      return !(o.x - now->absmin.x >= kOnTop && now->absmax.x - o.x >= kOnTop &&
               o.y - now->absmin.y >= kOnTop && now->absmax.y - o.y >= kOnTop);
    }
    const Vec3f d = platform_at(*rest, *now) - rest->stops[static_cast<size_t>(l.stop)];
    return d.x * d.x + d.y * d.y + d.z * d.z > kAtStop * kAtStop;
  }
  if (l.kind == NavKind::ride) {
    const float up = now->absmin.z - rest->absmin.z;
    if ((p.set.under_plat || (p.set.ride_out_from_under && !rest->sinks)) &&
        !aboard(p, s, l.mover) && under_raised(p, s, l.mover))
      return true;
    // A floor that sinks only when called, standing raised and still: nothing brings it down to
    // him (e3m2's lift, whose trigger is in its car at the top), so the ride waits, and the wait
    // bars it after one `wait_s` (pilot.cpp) instead of six.
    if (rest->top_called && up > kRideRest && silent(p, l.mover) && !aboard(p, s, l.mover))
      return true;
    return p.set.floor_swim && s.waterlevel >= 2 && (up > kRideRest || up < -kRideRest) &&
           s.origin.z + kPlayerMins.z < now->absmax.z - kStandUp;
  }
  const NavNode& na = node(*p.g, a);
  const NavNode& nb = node(*p.g, b);
  if (ridden(*rest)) {
    // A ridden mover is stepped onto only at its rest and silent (down, and still a beat: a plat
    // on its way or settling is waited for clear of it, as a person waits for it to come down and
    // stop); stepped off any time, unless it hangs over the player (raised over the shaft he
    // walked into: out from under it first). With a node on it reached only on its top
    // (`reached`) and a plan never started under it (`plan_from`): dm2, 12 ten-minute seeds,
    // speed 182 -> 203 u/s, frags a minute 8.5 -> 10.4, waits 382 -> 197 a match, time stood at
    // a mover 7.4 -> 5.0 %; head to head the side with it +16 and +19 u/s, +2.4 frags a match.
    const float up = now->absmin.z - rest->absmin.z;
    const bool away = up > kRideRest || up < -kRideRest;
    // A floor that sinks only when called, standing raised and still well clear over the node, its
    // box held at rest (the nav, built without it, laid its pit's floor there): the pit's floor is
    // walked under it (e3m2's lift by the gold key's hall, called only from its top: the way on
    // from the bottom crosses its shaft, and he waited there for it to come down for good).
    if (rest->top_called && up > kRideRest && silent(p, l.mover) &&
        nb.origin.z + kPlayerMins.z < rest->absmax.z - kStepHeight &&
        now->absmin.z > nb.origin.z + kPlayerMaxs.z + kStepHeight &&
        (na.mover != l.mover || now->absmin.z > s.origin.z + kPlayerMaxs.z + kStepHeight))
      return false;
    // A node it holds where it stands now, away from its rest, is filled by it: bunk1's floor that
    // sinks, half way down its pit, came down onto him there and stalled on him for good.
    if (nb.mover == l.mover && away && !aboard(p, s, l.mover) &&
        now->absmax.z > nb.origin.z + kPlayerMins.z + kStepHeight &&
        now->absmin.z < nb.origin.z + kPlayerMaxs.z)
      return true;
    // A pillar that sinks when called, raised and still, stands in the whole fall past it: the fall
    // waits until it is sent down (jail4's lift: he walked onto its top to drop down the shaft it
    // fills, and stood on it for the rest of the map). On its way down he steps on and rides.
    if (rest->sinks && up > kRideRest && silent(p, l.mover) && nb.mover != l.mover &&
        nb.origin.z + kPlayerMins.z < now->absmax.z - kStepHeight &&
        stands_in_fall(na.origin, nb.origin, now->absmin, now->absmax) &&
        !falls_beside(p, na.origin, nb.origin, *now)) {
      // (A walk along its foot, a few units under it, is gone round it all the same.)
      const Vec3f by = pillar_aside(p, s, l, a, b);
      return by.x == 0 && by.y == 0;
    }
    if (nb.mover != l.mover || na.mover == l.mover)
      return away && s.onground && now->absmin.z > s.origin.z + kPlayerMins.z &&
             s.origin.x + kPlayerMaxs.x > now->absmin.x &&
             s.origin.x + kPlayerMins.x < now->absmax.x &&
             s.origin.y + kPlayerMaxs.y > now->absmin.y &&
             s.origin.y + kPlayerMins.y < now->absmax.y;
    // Aboard it, raised and still, and the way goes down where it stands: waited for till it sinks
    // (e1m1's slab over the way on: he pressed at the wall beside it, its button by him unpressed).
    if (aboard(p, s, l.mover) && up > kRideRest && silent(p, l.mover) &&
        nb.origin.z + kPlayerMins.z < now->absmax.z - kStepHeight)
      return true;
    // Already aboard (it starts up under him as he steps on): no longer in his way.
    if (aboard(p, s, l.mover)) return false;
    if (away || up > kBoardRest || up < -kBoardRest || !silent(p, l.mover)) return true;
    // A cage (its floor inside its box: base2's lift, whose box reaches 132 over its floor) is
    // boarded at its floor, where its node was found at rest.
    if (nb.origin.z + kPlayerMins.z < rest->absmax.z - kStepHeight) return false;
    // Its top already more than a step over the feet (rising off its rest under another rider):
    // walked on, the player goes in under it, and standing in its field holds it up for good. From
    // the step's own floor, when he is still on the stair below it (e2m3's plat at the head of
    // three steps: he waited at their foot for the plat to come down that was down already).
    const float feet = std::max(s.origin.z, na.origin.z) + kPlayerMins.z;
    return s.onground && now->absmax.z > feet + kStepHeight;
  }
  // A link inside a hollow door at its rest (`Pilot::hollow`, a lift's car with its nodes on the
  // car's floor: base1's exit, base2's start) was found clear with the car there: walked as
  // found. Out of its rest it is in the way like any door; a shut door's doorway always is.
  bool hollow = false;
  for (const int32_t h : p.hollow) hollow = hollow || h == l.mover;
  if (hollow && na.mover == l.mover && nb.mover == l.mover && now->absmin.x == rest->absmin.x &&
      now->absmin.y == rest->absmin.y && now->absmin.z == rest->absmin.z)
    return false;
  // A door sunk to within a step of the floor (one that opens downward) is walked over. Its box is
  // a unit wider each way than the door: a way that starts beside a shut one and leads from it
  // meets the box's edge only (e2m4's barrier: he stood at it for good).
  constexpr Vec3f kSkin{1.5f, 1.5f, 0};
  if (!leaf_in_way(na.origin, nb.origin,
                   from_take_off(l.kind, nb.origin, now->absmin + kSkin, now->absmax - kSkin),
                   now->absmin + kSkin, now->absmax - kSkin))
    return l.kind == NavKind::walk && s.world != nullptr &&
           slot_beside(*s.world, na.origin, nb.origin, now->absmin, now->absmax);
  // The link starts at the leaf's face, and he stands clear of it with the rest of his way clear
  // too (jail2's gate, shut for good beside his node: he waited for it for the rest of the map).
  if (l.kind == NavKind::walk && s.onground &&
      !leaf_in_way(s.origin, nb.origin, false, now->absmin + kSkin, now->absmax - kSkin))
    return false;
  const Vec3f aside = leaf_aside(s, *p.g, l, a, b);
  return aside.x == 0 && aside.y == 0;
}

PitRim over_pit_rim(const PilotSense& s, Vec3f lo, Vec3f hi, Vec3f& away) {
  constexpr float kPast = 8;   // units past its box he is clear of it
  constexpr float kRise = 43;  // units a jump takes his feet up, short of its top
  constexpr int kAlong = 8;    // places tried along the pit on the way to its middle
  constexpr float kLined = 2;  // units off the place he goes over from: there
  if (s.world == nullptr) return PitRim::none;
  const Vec3f sides[4] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}};
  const float gaps[4] = {hi.x - (s.origin.x + ge::shooter::kPlayerMins.x),
                         (s.origin.x + ge::shooter::kPlayerMaxs.x) - lo.x,
                         hi.y - (s.origin.y + ge::shooter::kPlayerMins.y),
                         (s.origin.y + ge::shooter::kPlayerMaxs.y) - lo.y};
  const auto open = [&](Vec3f at, int i, float up) {
    const Vec3f from = at + Vec3f{0, 0, up};
    const HullTrace tr = player_trace(*s.world, from, from + sides[i] * (gaps[i] + kPast));
    return !tr.startsolid && tr.fraction >= 1;
  };
  int best = -1;
  for (int i = 0; i < 4; i++) {
    if (gaps[i] <= 0 || open(s.origin, i, kStepHeight)) return PitRim::none;
    if ((best < 0 || gaps[i] < gaps[best]) && open(s.origin, i, kRise)) best = i;
  }
  if (best >= 0) {
    away = sides[best];
    return PitRim::jump;
  }
  // The way over is narrower than the pit (jail4's lift, its doorway's jambs a body's width in
  // from the pit's corners: pressed at the wall beside it he held the lift up over him for the
  // rest of the map): along the pit toward its middle, to where a jump clears the rim.
  float least = 0;
  for (int i = 0; i < 4; i++) {
    const bool x_side = sides[i].x != 0;
    const float to_mid =
        x_side ? (lo.y + hi.y) * 0.5f - s.origin.y : (lo.x + hi.x) * 0.5f - s.origin.x;
    for (int k = 1; k <= kAlong; k++) {
      const float off = to_mid * static_cast<float>(k) / static_cast<float>(kAlong);
      const float far = off < 0 ? -off : off;
      if (far < kLined || (best >= 0 && far >= least)) continue;
      const Vec3f at = s.origin + (x_side ? Vec3f{0, off, 0} : Vec3f{off, 0, 0});
      if (player_trace(*s.world, s.origin, at).fraction < 1 || !open(at, i, kRise)) continue;
      best = i;
      least = far;
      away = at - s.origin;
      break;
    }
  }
  return best < 0 ? PitRim::none : PitRim::along;
}

void leave_pit(Pilot& p, const PilotSense& s, Vec3f lo, Vec3f hi, Want& w) {
  if (p.rim_s > 0 || !s.onground) return;
  const PitRim rim = over_pit_rim(s, lo, hi, p.rim_away);
  if (rim == PitRim::jump) p.rim_s = kRimHeld_s;
  if (rim != PitRim::along) return;
  w.yaw = unwrap(heading(p.rim_away.x, p.rim_away.y), p.yaw);
  w.forward = 0.5f;
  w.side = 0;
}

void hold_rim(Pilot& p, const PilotSense& s, double dt, Want& w) {
  constexpr double kUp_s = 0.2;  // off the ground by then
  if (p.rim_s <= 0) return;
  p.rim_s -= dt;
  if (s.onground && p.rim_s < kRimHeld_s - kUp_s) p.rim_s = 0;
  if (p.rim_s <= 0) return;
  // The view held: turned first, the keys ran him about the pit.
  const double rel =
      static_cast<double>(heading(p.rim_away.x, p.rim_away.y) - p.yaw) * (ge::core::kPi / 180);
  w.yaw = p.yaw;
  w.forward = static_cast<float>(ge::core::libm::cos(rel));
  w.side = static_cast<float>(-ge::core::libm::sin(rel));
  w.jump = s.onground;
}

Vec3f leaf_aside(const PilotSense& s, const NavGraph& g, const NavLink& l, int32_t a, int32_t b) {
  constexpr float kMost = 16, kOff = 2;  // half a body at most; past the leaf by this much
  if (l.mover < 0 || l.kind != NavKind::walk || l.teleport || s.world == nullptr) return {};
  const NavMover* rest = mover_of(g.movers, l.mover);
  const NavMover* now = mover_of(s.movers, l.mover);
  if (rest == nullptr || now == nullptr || ridden(*rest)) return {};
  const float sx = now->absmin.x - rest->absmin.x, sy = now->absmin.y - rest->absmin.y;
  if (sx * sx + sy * sy < kMost * kMost) return {};  // shut, or it opens up or down
  const Vec3f A = node(g, a).origin, B = node(g, b).origin;
  if (!leaf_in_way(A, B, false, now->absmin, now->absmax)) return {};
  // Across the way he goes, to the side the leaf does not come from.
  const float dx = B.x > A.x ? B.x - A.x : A.x - B.x, dy = B.y > A.y ? B.y - A.y : A.y - B.y;
  Vec3f by;
  if (dx >= dy) {
    if (sy == 0) return {};
    by.y = sy < 0 ? now->absmax.y + kOff - (std::min(A.y, B.y) + kPlayerMins.y)
                  : now->absmin.y - kOff - (std::max(A.y, B.y) + kPlayerMaxs.y);
  } else {
    if (sx == 0) return {};
    by.x = sx < 0 ? now->absmax.x + kOff - (std::min(A.x, B.x) + kPlayerMins.x)
                  : now->absmin.x - kOff - (std::max(A.x, B.x) + kPlayerMaxs.x);
  }
  if (by.x > kMost || by.x < -kMost || by.y > kMost || by.y < -kMost) return {};
  // Room beside it: the body carried along there, a step up over the way's higher end.
  const float z = std::max(A.z, B.z) + 1;
  const HullTrace tr =
      player_trace(*s.world, {A.x + by.x, A.y + by.y, z}, {B.x + by.x, B.y + by.y, z});
  return tr.startsolid || tr.fraction < 1 ? Vec3f{} : by;
}

Vec3f pillar_by(const Pilot& p, const PilotSense& s, const NavMover& rest, int32_t a, int32_t b) {
  constexpr float kMost = 16, kOff = 2;  // half a body at most; past the pillar by this much
  const NavMover* now = mover_of(s.movers, rest.ent);
  if (now == nullptr || s.world == nullptr || !ridden(rest) || moving_platform(rest) ||
      !silent(p, rest.ent) || now->absmin.z - rest.absmin.z <= kRideRest)
    return {};
  const Vec3f A = node(*p.g, a).origin, B = node(*p.g, b).origin;
  const Vec3f lo = now->absmin, hi = now->absmax;
  if (hi.z <= B.z + kPlayerMins.z + kStepHeight || lo.z >= B.z + kPlayerMaxs.z) return {};
  // The four ways off it, the shortest that has room.
  const float off[4] = {lo.x - kOff - (B.x + kPlayerMaxs.x), hi.x + kOff - (B.x + kPlayerMins.x),
                        lo.y - kOff - (B.y + kPlayerMaxs.y), hi.y + kOff - (B.y + kPlayerMins.y)};
  if (off[0] >= 0 || off[1] <= 0 || off[2] >= 0 || off[3] <= 0) return {};  // clear of it
  Vec3f best;
  float least = kMost;
  for (int i = 0; i < 4; i++) {
    const float d = std::fabs(off[i]);
    if (d > least) continue;
    const Vec3f by = i < 2 ? Vec3f{off[i], 0, 0} : Vec3f{0, off[i], 0};
    const float z = std::max(A.z, B.z) + 1;
    const HullTrace tr =
        player_trace(*s.world, {A.x + by.x, A.y + by.y, z}, {B.x + by.x, B.y + by.y, z});
    if (tr.startsolid || tr.fraction < 1) continue;
    least = d;
    best = by;
  }
  return best;
}

Vec3f pillar_aside(const Pilot& p, const PilotSense& s, const NavLink& l, int32_t a, int32_t b) {
  if (!p.set.under_plat || l.kind != NavKind::walk || l.teleport) return {};
  for (const NavMover& rm : p.g->movers)
    if (const Vec3f by = pillar_by(p, s, rm, a, b); by.x != 0 || by.y != 0) return by;
  return {};
}

bool from_take_off(NavKind k, Vec3f b, Vec3f lo, Vec3f hi) {
  if (flies(k)) return true;
  return k == NavKind::drop && !(b.x + kPlayerMins.x < hi.x && b.x + kPlayerMaxs.x > lo.x &&
                                 b.y + kPlayerMins.y < hi.y && b.y + kPlayerMaxs.y > lo.y);
}

bool leaf_in_way(Vec3f a, Vec3f b, bool leap, Vec3f lo, Vec3f hi) {
  Vec3f wlo = a, whi = a;
  for (int i = 0; i < 3; i++) {
    if (b[i] < wlo[i]) wlo[i] = b[i];
    if (b[i] > whi[i]) whi[i] = b[i];
  }
  // The take-off's height: a jumper rises from it, and a walker a step down off a higher floor
  // steps over a door sunk to within a step of that floor (e3m2's gate beside the plat, lip 24:
  // open, its top stands 9 over the plat's and 25 over the floor beyond). Walked down further,
  // the way's floor is the lower end's.
  if (leap || (a.z > b.z && a.z - b.z <= kStepOver)) wlo.z = a.z;
  // Walked up a step, the leaf past the middle of the way stands on the higher floor and is stepped
  // over from there (e1m7's bar before the way out, sunk open: its top stands 8 over the head of
  // the step and 24 over its foot, and he waited there for good).
  if (!leap && b.z > a.z && b.z - a.z <= kStepOver) {
    const Vec3f mid{(a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f, a.z};
    const bool at_foot = std::min(a.x, mid.x) + kPlayerMins.x < hi.x &&
                         std::max(a.x, mid.x) + kPlayerMaxs.x > lo.x &&
                         std::min(a.y, mid.y) + kPlayerMins.y < hi.y &&
                         std::max(a.y, mid.y) + kPlayerMaxs.y > lo.y;
    if (!at_foot) wlo.z = b.z;
  }
  return boxes_meet(wlo + kPlayerMins + Vec3f{0, 0, kStepOver}, whi + kPlayerMaxs, lo, hi);
}

bool over_plat_edge(const Pilot& p, const PilotSense& s, int32_t m, Vec3f& spot) {
  const NavMover* now = mover_of(s.movers, m);
  if (!p.set.whole_ride || now == nullptr || !s.onground) return false;
  // The mover's box is a unit wider each way than its model.
  const auto in = [&](float at, float lo, float hi, float room) {
    lo += kPlayerMaxs.x + 1 + room;
    hi -= kPlayerMaxs.x + 1 + room;
    return lo > hi ? (lo + hi) * 0.5f : std::clamp(at, lo, hi);
  };
  const Vec3f lo = now->absmin, hi = now->absmax, o = s.origin;
  spot = {in(spot.x, lo.x, hi.x, kWellIn), in(spot.y, lo.y, hi.y, kWellIn), spot.z};
  if (o.x < lo.x || o.x > hi.x || o.y < lo.y || o.y > hi.y) return false;  // not on it yet
  return in(o.x, lo.x, hi.x, 0) != o.x || in(o.y, lo.y, hi.y, 0) != o.y;
}

// Whether the player is UNDER ridden mover `m`, away from its rest: his feet within a step of its
// bottom (a raised slab's edge stands on the floor's height) and a step under its top (a rider's
// are at the top, whatever the client's lag). The graph's nodes on a plat stand where its top is
// at rest, so a player on the floor under the raised plat (dm2's plat 206 is a slab on legs) is
// near them and on none of them.
bool under_raised(const Pilot& p, const PilotSense& s, int32_t m) {
  if (m < 0) return false;
  const NavMover* rest = mover_of(p.g->movers, m);
  const NavMover* now = mover_of(s.movers, m);
  if (rest == nullptr || now == nullptr || !ridden(*rest)) return false;
  const float up = now->absmin.z - rest->absmin.z;
  const float feet = s.origin.z + kPlayerMins.z;
  // Or inside its box's height (a floor that sinks into the pit he stands in, coming down round
  // him: bunk1's stalled on him there for good).
  const bool inside = now->absmin.z < feet && now->absmax.z > feet + kStepHeight;
  return (up > kRideRest || up < -kRideRest) &&
         (feet < std::min(now->absmin.z + kStepHeight, now->absmax.z - kStepHeight) || inside);
}

bool leads_back(std::span<const int32_t> route, int32_t from) {
  const auto first = route.first(std::min<size_t>(route.size(), 2));
  return std::find(first.begin(), first.end(), from) != first.end();
}

bool on_car_floor(const PilotSense& s, int32_t m) {
  const NavMover* now = m >= 0 ? mover_of(s.movers, m) : nullptr;
  if (now == nullptr) return false;
  const float feet = s.origin.z + kPlayerMins.z;
  return feet >= now->absmin.z - 1 && feet <= now->absmin.z + kCageFloor &&
         now->absmax.z > feet + kStepHeight && s.origin.x > now->absmin.x &&
         s.origin.x < now->absmax.x && s.origin.y > now->absmin.y && s.origin.y < now->absmax.y;
}

bool off_platform(const Pilot& p, const PilotSense& s, int32_t m) {
  const NavMover* rest = m >= 0 ? mover_of(p.g->movers, m) : nullptr;
  const NavMover* now = m >= 0 ? mover_of(s.movers, m) : nullptr;
  if (rest == nullptr || now == nullptr || !moving_platform(*rest)) return false;
  const float feet = s.origin.z + kPlayerMins.z;
  const float over = feet - now->absmax.z;
  return over < -kRideLag || over > kOffTop ||
         s.origin.x + kPlayerMins.x > now->absmax.x + kRideLag ||
         s.origin.x + kPlayerMaxs.x < now->absmin.x - kRideLag ||
         s.origin.y + kPlayerMins.y > now->absmax.y + kRideLag ||
         s.origin.y + kPlayerMaxs.y < now->absmin.y - kRideLag;
}

bool borne_past(const Pilot& p, const PilotSense& s, const NavLink& l, int32_t a, int32_t b) {
  if (p.set.lip_walk <= 0 || p.mode != PilotMode::wait || l.mover < 0 || l.stop < 0 ||
      l.kind == NavKind::ride || node(*p.g, a).mover != l.mover || node(*p.g, b).mover == l.mover)
    return false;
  const NavMover* rest = mover_of(p.g->movers, l.mover);
  const NavMover* now = mover_of(s.movers, l.mover);
  if (rest == nullptr || now == nullptr || !moving_platform(*rest) || elevator(*rest) ||
      !aboard(p, s, l.mover))
    return false;
  // (Stood there, not on its way round the corner: the way on from a corner it only passed was a
  // step off it into the well.)
  for (const Pilot::MoverSeen& v : p.movers_seen)
    if (v.ent == l.mover && p.clock_s - v.at_s <= kStoodStill_s) return false;
  const Vec3f at = platform_at(*rest, *now);
  for (size_t k = 0; k < rest->stops.size(); k++)
    if (k != static_cast<size_t>(l.stop) && k < rest->stop_wait_s.size() &&
        rest->stop_wait_s[k] > 0 && length(at - rest->stops[k]) <= kAtStop &&
        length(rest->stops[k] - rest->stops[static_cast<size_t>(l.stop)]) > kAtStop)
      return true;
  return false;
}

bool call_beside(Pilot& p, const PilotSense& s, Want& w) {
  constexpr size_t kAhead = 4;       // links ahead the ride may be
  constexpr float kNear = 160;       // units from its button
  constexpr double kAboard_s = 1.5;  // from the push until he is on it, or pushes again
  constexpr float kInFront = 28;     // stood this far before its face, then straight in, units
  constexpr float kHalf = 16;        // half a player's width
  if (!s.onground || p.clock_s - p.called_at < kAboard_s) return false;
  for (size_t j = p.k; j < p.k + kAhead && j + 1 < p.route.size(); j++) {
    const NavNode& to = node(*p.g, p.route[j + 1]);
    if (to.mover < 0 || to.stop < 0 || node(*p.g, p.route[j]).mover != to.mover ||
        node(*p.g, p.route[j]).stop == to.stop)
      continue;
    const NavMover* rest = mover_of(p.g->movers, to.mover);
    const NavMover* now = mover_of(s.movers, to.mover);
    if (rest == nullptr || now == nullptr || !elevator(*rest) || !silent(p, to.mover)) return false;
    const Vec3f at = platform_at(*rest, *now);
    for (const NavMover::Call& c : rest->calls) {
      const Vec3f off = at - rest->stops[static_cast<size_t>(c.stop)];
      if (!c.beside || dot(off, off) > kAtFloor * kAtFloor || c.up != (to.stop > c.stop)) continue;
      const Vec3f mid = (c.lo + c.hi) * 0.5f, half = (c.hi - c.lo) * 0.5f;
      if (across(s.origin, mid) > kNear || std::fabs(s.origin.z - mid.z) > 48) return false;
      const float deep = std::fabs(c.into.x) * half.x + std::fabs(c.into.y) * half.y;
      const float wide = std::fabs(c.into.y) * half.x + std::fabs(c.into.x) * half.y;
      const Vec3f d = s.origin - mid;
      const float aside = std::fabs(d.x * c.into.y - d.y * c.into.x);
      const float gap = -(d.x * c.into.x + d.y * c.into.y) - deep - kHalf;
      const bool before = gap > -1 && aside < wide + kHalf - 4;
      if (before && gap <= 1) {
        p.called_at = p.clock_s;
        return false;
      }
      const Vec3f spot = before ? s.origin + c.into * 32.f : mid - c.into * (deep + kInFront);
      w.yaw = unwrap(yaw_at(s.origin, spot), p.yaw);
      w.forward = facing(w.yaw, p.yaw);
      return true;
    }
    return false;
  }
  return false;
}

bool lifted_soon(const Pilot& p, const PilotSense& s, const NavLink& l, int32_t a, int32_t b,
                 Want& w) {
  if (l.kind != NavKind::ride || l.stop < 0 || node(*p.g, a).mover == l.mover) return false;
  if (aboard(p, s, l.mover) && s.onground) return false;
  const Vec3f over = node(*p.g, b).origin;
  if (s.waterlevel >= 3) w.pitch = -kUpForAir;
  if (const float d = across(s.origin, over); d > p.set.arrive || s.waterlevel >= 3) {
    w.yaw = unwrap(yaw_at(s.origin, over), p.yaw);
    w.forward = facing(w.yaw, p.yaw);
  }
  return true;
}

bool sinks(const NavGraph& g, int32_t m) {
  const NavMover* rest = mover_of(g.movers, m);
  return rest != nullptr && rest->sinks;
}

float ride_middle(const Pilot& p, const PilotSense& s, int32_t mover, bool lift, Vec3f top,
                  Vec3f& spot) {
  constexpr float kSmallPlat = 96;  // a plat no wider than this either way is a small one, units
  constexpr float kNearTop = 32;    // carried up this near the top: on to the top node, units
  constexpr float kStill = 20;      // stood still on within this of the middle, units
  constexpr float kUnderRim = 4;    // and this near the spot while a rim is over his head
  const NavMover* m = mover_of(s.movers, mover);
  if (m == nullptr) return p.set.arrive;
  const Vec3f mid{(m->absmin.x + m->absmax.x) * 0.5f, (m->absmin.y + m->absmax.y) * 0.5f, top.z};
  const float wide = std::max(m->absmax.x - m->absmin.x, m->absmax.y - m->absmin.y);
  const float narrow = std::min(m->absmax.x - m->absmin.x, m->absmax.y - m->absmin.y);
  // A small plat is ridden at its middle all the way: the top node may be at its edge, and the
  // step to it as it rose took him off it (ware1's, 56 by 64, the node 16 from its side).
  if (lift && wide <= kSmallPlat) {
    spot = mid;
    return kStill;
  }
  // A floor called down by its button too, all the way to its top where the shaft is open over
  // its middle: the top node is a step from its side, and hunting for it as it rose took him
  // off bunk1's again and again.
  if (sinks(*p.g, mover) && s.world != nullptr && top.z - s.origin.z > kNearTop) {
    const HullTrace up = player_trace(*s.world, {mid.x, mid.y, s.origin.z + 1}, mid);
    if (!up.startsolid && up.fraction >= 1) {
      spot = mid;
      return std::max(kStill, narrow * 0.25f);
    }
  }
  // Under the rim of the hole his plat goes up through, the hole open over the spot he rides at:
  // on till his own head is clear of it (e1m4's: 11 units short of the spot, near enough, the plat
  // turned back under him two hundred times).
  if (lift && p.set.lip_walk > 0 && s.world != nullptr && top.z - s.origin.z > kNearTop) {
    const auto open_over = [&](Vec3f at) {
      const HullTrace up =
          player_trace(*s.world, {at.x, at.y, s.origin.z + 1}, {at.x, at.y, top.z});
      return !up.startsolid && up.fraction >= 1;
    };
    if (!open_over(s.origin) && open_over(spot)) return kUnderRim;
  }
  return p.set.arrive;
}

bool to_call_field(const Pilot& p, const PilotSense& s, int32_t m, Want& w) {
  constexpr float kNear = 256;  // the field walked to from this near, units
  constexpr float kDown = 200;  // and dropped to from this high, off the raised floor's top
  constexpr float kIn = 8;      // his box this far into it
  const NavMover* rest = m >= 0 ? mover_of(p.g->movers, m) : nullptr;
  const NavMover* now = m >= 0 ? mover_of(s.movers, m) : nullptr;
  if (p.set.lip_walk <= 0 || rest == nullptr || now == nullptr || s.world == nullptr ||
      !s.onground || rest->call_lo.x >= rest->call_hi.x ||
      now->absmin.z - rest->absmin.z <= kRideRest || !silent(p, m))
    return false;
  const Vec3f lo = rest->call_lo, hi = rest->call_hi;
  // The nearest spot he touches it from.
  const Vec3f go{
      std::clamp(s.origin.x, lo.x + kPlayerMins.x + kIn, hi.x + kPlayerMaxs.x - kIn) - s.origin.x,
      std::clamp(s.origin.y, lo.y + kPlayerMins.y + kIn, hi.y + kPlayerMaxs.y - kIn) - s.origin.y,
      0};
  const float far = across({}, go);
  if (far > kNear) return false;
  const Vec3f spot = s.origin + go;
  const HullTrace there = player_trace(*s.world, s.origin, spot);
  const HullTrace down = player_trace(*s.world, spot, {spot.x, spot.y, spot.z - kDown});
  if (there.startsolid || there.fraction < 1 || !floor_all_along(s, go, kDown) ||
      down.endpos.z + kPlayerMins.z >= hi.z || down.endpos.z + kPlayerMaxs.z <= lo.z)
    return false;
  if (far > 1) {
    const double rel = static_cast<double>(heading(go.x, go.y) - p.yaw) * (core::kPi / 180);
    w.forward = static_cast<float>(core::libm::cos(rel));
    w.side = static_cast<float>(-core::libm::sin(rel));
  }
  return true;
}

bool let_out(const Pilot& p, const PilotSense& s, int32_t m, Want& w) {
  constexpr float kRoom = 72;  // the room a player needs to walk out past him, units
  const NavMover* rest = m >= 0 ? mover_of(p.g->movers, m) : nullptr;
  const NavMover* now = m >= 0 ? mover_of(s.movers, m) : nullptr;
  if (rest == nullptr || now == nullptr || !ridden(*rest) || moving_platform(*rest) ||
      s.world == nullptr || now->absmin.z - rest->absmin.z <= kRideRest)
    return false;
  const bool held = std::any_of(s.others.begin(), s.others.end(), [&](const OtherBox& o) {
    return o.origin.x > now->absmin.x && o.origin.x < now->absmax.x && o.origin.y > now->absmin.y &&
           o.origin.y < now->absmax.y && o.origin.z + kPlayerMaxs.z < now->absmax.z &&
           o.origin.z > rest->absmin.z - kStepHeight;
  });
  const Vec3f out{s.origin.x - std::clamp(s.origin.x, now->absmin.x, now->absmax.x),
                  s.origin.y - std::clamp(s.origin.y, now->absmin.y, now->absmax.y), 0};
  const float gap = across({}, out);
  if (!held || gap <= 0 || gap >= kRoom) return false;
  const Vec3f back = out * (1 / gap);
  const Vec3f ways[3] = {back, {-back.y, back.x, 0}, {back.y, -back.x, 0}};
  for (const Vec3f& way : ways) {
    const Vec3f step = way * kStandUp;
    const HullTrace tr = player_trace(*s.world, s.origin, s.origin + step);
    if (tr.startsolid || tr.fraction < 1 || !floor_all_along(s, step)) continue;
    const double rel = static_cast<double>(heading(way.x, way.y) - p.yaw) * (core::kPi / 180);
    w.forward = static_cast<float>(core::libm::cos(rel));
    w.side = static_cast<float>(-core::libm::sin(rel));
    return true;
  }
  return false;
}

// The node a plan starts from: the nearest, or the nearest off a ridden mover the player is under
// or off a moving platform that is elsewhere now (its nodes stand at its stops: q2dm2's lift out
// of its pool, gone up without him, was ridden in thought from under the water until he drowned),
// (planned from a node on its top, the walk across it sent him into a leg, out from under it,
// and in again every 0.6 s).
int32_t beside_shut(const NavGraph& g, int32_t from, Vec3f at, std::span<const int32_t> shut,
                    std::span<const NavExtraLink> cut, bool swims) {
  constexpr float kCells = 56;  // from a swimmer to the water's cell beside his, corner to corner
  constexpr float kBeside = 72;
  constexpr float kDeadEndNear = 128;
  constexpr float kShortDrop = 40;  // units down he steps off the doorway's sill
  if (from < 0) return from;
  // Whether every way off node `n` is through a shut door (one with no way off is a dead end).
  const auto shut_in = [&](int32_t n) {
    const NavNode& c = g.nodes[static_cast<size_t>(n)];
    for (int32_t k = 0; k < c.links; k++) {
      const NavLink& l = g.links[static_cast<size_t>(c.first_link) + static_cast<size_t>(k)];
      if (c.mover >= 0 && l.kind == NavKind::swim) continue;  // off it into water past the door
      const int32_t m = l.mover;
      if (m >= 0 && std::find(shut.begin(), shut.end(), m) != shut.end()) continue;
      const auto same = [&](const NavExtraLink& x) {
        return x.from == n && x.to == l.to && x.kind == l.kind;
      };
      if (std::none_of(cut.begin(), cut.end(), same)) return false;
    }
    return c.links > 0;
  };
  // A node no way leaves (a plat's top, the falls off it cut) is no start either (e4m4's lift by
  // its long step: ridden up, he stood there for good, a node with ways off it a stride away).
  const bool dead_end = g.nodes[static_cast<size_t>(from)].links == 0;
  if (!dead_end && ((shut.empty() && cut.empty()) || !shut_in(from))) return from;
  const NavNode& c = g.nodes[static_cast<size_t>(from)];
  int32_t best = from;
  float best_d = kBeside;
  for (int32_t k = 0; k < c.links; k++) {
    const NavLink& l = g.links[static_cast<size_t>(c.first_link) + static_cast<size_t>(k)];
    const Vec3f d = g.nodes[static_cast<size_t>(l.to)].origin - at;
    const float far = std::sqrt(dot(d, d));
    // Down off the sill counts too: he stood on the raised one of jail2's hiding place, its leaf
    // shut behind him and the floor before him 20 lower, until his time ran out.
    const float down = l.kind == NavKind::drop ? kShortDrop : kStepHeight;
    const bool floats = swims && l.kind == NavKind::swim;
    if (!floats &&
        ((l.kind != NavKind::walk && l.kind != NavKind::drop) || d.z > kStepHeight || d.z < -down))
      continue;
    if (far >= best_d || shut_in(l.to)) continue;
    best = l.to;
    best_d = far;
  }
  if (best != from) return best;
  // Its own neighbours are all in the doorway: the nearest node this side of it, no further than a
  // body is wide, so that no wall stands between (e4m1's flood gate, half open: from the node in
  // its leaf no way led anywhere, and he stood before it for ten minutes).
  // (Afloat, the nearest water: train's shut gate, a swimmer pressed to it, no way off its cells.)
  best_d = dead_end ? kDeadEndNear : swims ? kCells : 2 * ge::shooter::kPlayerMaxs.x;
  for (size_t n = 0; n < g.nodes.size(); n++) {
    const Vec3f d = g.nodes[n].origin - at;
    const float far = std::sqrt(dot(d, d));
    const bool level =
        swims ? g.nodes[n].swim : !g.nodes[n].swim && d.z <= kStepHeight && d.z >= -kStepHeight;
    if (!level || far >= best_d || g.nodes[n].links == 0 || shut_in(static_cast<int32_t>(n)))
      continue;
    best = static_cast<int32_t>(n);
    best_d = far;
  }
  return best;
}

namespace {

// Stood on something with no node near (a beam's top a leap or a fall ended on): the nearest floor
// beside and below it he can step off onto, or -1. The way there may leave what he stands on before
// it is over that floor (between the blades of mine1's stopped fan, he stood on one to the end of
// the run): any place on it he falls from onto known floor does.
int32_t floor_beside(const Pilot& p, const PilotSense& s) {
  constexpr float kAcross = 128, kDown = 640, kOff = 48;
  constexpr int kPlaces = 8;
  int32_t best = -1;
  float best_d = kAcross;
  for (size_t k = 0; k < p.g->nodes.size(); k++) {
    const NavNode& c = p.g->nodes[k];
    const float down = s.origin.z - c.origin.z, d = across(s.origin, c.origin);
    if (c.swim || c.mover >= 0 || c.links == 0 || down < 0 || down > kDown || d >= best_d) continue;
    const Vec3f over{c.origin.x, c.origin.y, s.origin.z};
    const HullTrace out = player_trace(*s.world, s.origin, over);
    if (out.startsolid) continue;
    bool falls = false;
    for (int i = 1; i <= kPlaces && !falls; i++) {
      const float share = static_cast<float>(i) / static_cast<float>(kPlaces);
      if (share > out.fraction) break;
      const Vec3f at = s.origin + (over - s.origin) * share;
      const HullTrace fall = player_trace(*s.world, at, {at.x, at.y, c.origin.z - kStepHeight});
      if (fall.startsolid || at.z - fall.endpos.z < kOff) continue;
      const float left = fall.endpos.z - c.origin.z;
      falls = left < kStepHeight && left > -kStepHeight;
      if (!falls) break;  // onto something else first
    }
    if (!falls) continue;
    best = static_cast<int32_t>(k);
    best_d = d;
  }
  return best;
}

}  // namespace

// Afloat under a floor too high to walk on to (`from`, more than `lost_under` over him): the
// nearest water he can swim straight to, else `from`. Planned from the floor he only pressed the
// wall under it, planning again every command (e1m4's well, its rim 50 over the water: four
// minutes, one monster left).
int32_t from_the_water(const Pilot& p, const PilotSense& s, int32_t from) {
  const NavGraph& g = *p.g;
  const NavNode& rim = node(g, from);
  if (s.world == nullptr || s.onground || s.waterlevel < 2 || rim.swim || rim.mover >= 0 ||
      rim.origin.z - s.origin.z <= p.set.lost_under)
    return from;
  int32_t best = from;
  float best_d = p.set.lost * p.set.lost;
  for (size_t k = 0; k < g.nodes.size(); k++) {
    const NavNode& c = g.nodes[k];
    if (!c.swim || c.links == 0) continue;
    const Vec3f d = c.origin - s.origin;
    const float dd = dot(d, d);
    if (dd >= best_d) continue;
    const HullTrace tr = player_trace(*s.world, s.origin, c.origin);
    if (tr.startsolid || tr.fraction < 1) continue;
    best = static_cast<int32_t>(k);
    best_d = dd;
  }
  return best;
}

bool held_by_open_door(const Pilot& p, const PilotSense& s, int32_t a) {
  constexpr float kSlid = 16;  // this far from its rest it is open, units
  const NavNode& n = node(*p.g, a);
  const NavMover* rest = n.mover >= 0 ? mover_of(p.g->movers, n.mover) : nullptr;
  const NavMover* now = n.mover >= 0 ? mover_of(s.movers, n.mover) : nullptr;
  if (!s.onground || rest == nullptr || now == nullptr || ridden(*rest)) return false;
  return length(now->absmin - rest->absmin) > kSlid &&
         leaf_in_way(n.origin, n.origin, false, now->absmin, now->absmax);
}

// Hung halfway up the ladder he was climbing, its foot's node: planned from there, a way that goes
// up starts with the same climb and he keeps the rungs. No node is near him there, or only the
// top's, walked at from under it: with a new goal in mid climb (fact1's ladder, a monster over its
// top seen and lost from sight in turn) he let go and fell, nine climbs in a row.
int32_t climbs_from(const Pilot& p, const PilotSense& s) {
  constexpr float kOnRungs = 40;  // this near the climb's line across, units
  if (p.ladder_from < 0 || p.ladder_to < 0 || s.onground || s.waterlevel >= 2) return -1;
  const Vec3f foot = node(*p.g, p.ladder_from).origin, top = node(*p.g, p.ladder_to).origin;
  // (Climbing down, `foot` is the ledge he left and `top` the floor he goes to.)
  const bool between = foot.z > top.z ? s.origin.z < foot.z && s.origin.z > top.z + kLadderOver
                                      : s.origin.z > foot.z && s.origin.z < top.z - kLadderOver;
  return between && std::min(across(s.origin, foot), across(s.origin, top)) < kOnRungs
             ? p.ladder_from
             : -1;
}

// The world as he stands in it, without the solids he stands inside of: a slab a button raises for
// a while is in the world he plans in as it is raised, and sunk again with him on it every trace
// from where he stood began in it (e2m7's stair of two slabs: minutes on the sunken one, the button
// in the next room). Null when he stands inside none.
std::unique_ptr<MoveWorld> off_sunk_slabs(const MoveWorld& world, Vec3f at) {
  if (box_free(world, at)) return nullptr;
  auto lone = std::make_unique<MoveWorld>();
  auto rest = std::make_unique<MoveWorld>();
  for (int i = 0; i < world.count; i++) {
    lone->count = 1;
    lone->solids[0] = world.solids[i];
    if (i == 0 || box_free(*lone, at)) rest->solids[rest->count++] = world.solids[i];
  }
  return rest;
}

// `off_ledge` for the pilot: in the world he plans in, less a sunk slab under him.
int32_t ledge_under(const Pilot& p, const PilotSense& s, int32_t from) {
  if (!s.onground || s.world == nullptr || s.waterlevel > 0) return -1;
  const std::unique_ptr<MoveWorld> sunk =
      p.set.lip_walk > 0 ? off_sunk_slabs(*s.world, s.origin) : nullptr;
  const MoveWorld& world = sunk != nullptr ? *sunk : *s.world;
  const ClearWay clear = [&](Vec3f a, Vec3f b) {
    const HullTrace tr = player_trace(world, a, b);
    return !tr.startsolid && tr.fraction >= 1;
  };
  // Off a sunk slab over a step: the stair's next slab is in the world raised too.
  const int32_t below = off_ledge(*p.g, from, s.origin, clear, sunk != nullptr ? kStepHeight : 0.f);
  return below >= 0 || p.set.lip_walk <= 0
             ? below
             : off_ledge(*p.g, from, s.origin, clear, kStepHeight, kStepHeight);
}

int32_t plan_from(const Pilot& p, const PilotSense& s) {
  if (const int32_t foot = climbs_from(p, s); foot >= 0) return foot;
  int32_t from = nav_nearest(*p.g, s.origin);
  if (from < 0) return s.onground && s.world != nullptr ? floor_beside(p, s) : from;
  if (const int32_t below = ledge_under(p, s, from); below >= 0) return below;
  if (s.onground && s.world != nullptr) {
    // A door shut under his feet, which the world he traces may leave out (cool1's floor grate).
    constexpr float kOnDoor = 4;
    const NavNode& under = node(*p.g, from);
    const NavMover* lid = under.ride < 0 ? mover_of(s.movers, under.mover) : nullptr;
    const float feet = s.origin.z + kPlayerMins.z;
    const bool on_door = lid != nullptr && std::abs(feet - lid->absmax.z) < kOnDoor &&
                         under.origin.z + kPlayerMins.z < lid->absmax.z - kOnDoor &&
                         s.origin.x > lid->absmin.x && s.origin.x < lid->absmax.x &&
                         s.origin.y > lid->absmin.y && s.origin.y < lid->absmax.y;
    const int32_t beside = off_lid(
        *p.g, from, s.origin,
        [&](Vec3f a, Vec3f b) {
          const HullTrace tr = player_trace(*s.world, a, b);
          return !tr.startsolid && tr.fraction >= 1;
        },
        on_door);
    if (beside != from) return beside;
  }
  from = from_the_water(p, s, from);
  const bool swims = !s.onground && s.waterlevel >= 2;
  if (s.onground || swims) {
    std::vector<int32_t> shut(p.shut.begin(), p.shut.end());
    shut.insert(shut.end(), std::begin(p.barred), std::end(p.barred));
    std::erase(shut, -1);
    from = beside_shut(*p.g, from, s.origin, shut, p.shut_links, swims);
  }
  const NavNode& n = node(*p.g, from);
  const int32_t m = n.mover >= 0 ? n.mover : n.ride;
  const bool left = off_platform(p, s, m);
  const bool held = held_by_open_door(p, s, from);
  if ((!left && !under_raised(p, s, m) && !held) || s.world == nullptr) return from;
  // Off an open hatch the way starts over its hole, to a floor a step up on the far side.
  const Vec3f over{0, 0, held ? kStepHeight : 0.f};
  // The nearest node off it that he can walk straight to and that is no further than a plan
  // keeps him from its first link (`lost`): the nearest by the columns alone was across a wall
  // under dm2's other plat, and planned from there he planned again every other command.
  const NavGraph& g = *p.g;
  // (None so near, a campaign's looks further: backed into the corner of bunk1's raised plat's
  // shaft, 138 from the floor outside it, he had no way at all to the end of the map.)
  constexpr float kWideShaft = 192;
  // Nor one whose every way on is through that mover while it is shut to him: the floor just
  // outside bunk1's plat is swept by it too.
  const auto in_use = [&](int32_t b) { return b == m; };
  const bool barred =
      p.set.lip_walk > 0 && (std::any_of(p.shut.begin(), p.shut.end(), in_use) ||
                             std::any_of(std::begin(p.barred), std::end(p.barred), in_use));
  const auto led_through = [&](const NavNode& c) {
    for (int32_t k = 0; k < c.links; k++)
      if (g.links[static_cast<size_t>(c.first_link) + static_cast<size_t>(k)].mover != m)
        return false;
    return true;
  };
  int32_t best = -1, wide = -1;
  float best_d = p.set.lost * p.set.lost;
  float wide_d = p.set.lip_walk > 0 && s.onground ? kWideShaft * kWideShaft : 0;
  for (size_t k = 0; k < g.nodes.size(); k++) {
    const NavNode& c = g.nodes[k];
    if (c.mover == m || c.ride == m || (c.swim && !(left && s.waterlevel >= 2))) continue;
    const Vec3f d = c.origin - s.origin;
    if (!c.swim && (d.z > kStepHeight || d.z < -kStepHeight)) continue;
    const float dd = dot(d, d);
    if (dd >= best_d && (best >= 0 || dd >= wide_d)) continue;
    if (barred && led_through(c)) continue;
    const HullTrace tr = player_trace(*s.world, s.origin + over, c.origin + over);
    if (tr.startsolid || tr.fraction < 1) continue;
    (dd < best_d ? best : wide) = static_cast<int32_t>(k);
    (dd < best_d ? best_d : wide_d) = dd;
  }
  return best >= 0 ? best : wide >= 0 ? wide : from;
}

void ladder_line(const PilotSense& s, Vec3f A, float face, Want& w) {
  const float rx = face == 90.f ? 1.f : face == 270.f ? -1.f : 0.f;
  const float ry = face == 0.f ? -1.f : face == 180.f ? 1.f : 0.f;
  // A shove aside left him against its edge, where a step forward meets the wall beside it and he
  // never climbs.
  const float across = (A.x - s.origin.x) * rx + (A.y - s.origin.y) * ry;  // to the right, units
  // On the floor beside it, or past its face behind it: to its foot first. bunk1's stands free in a
  // shaft: jumped at along its side he came down in the corner behind it, and pressed his face to
  // the wall there for the rest of the map.
  const float behind = (s.origin.x - A.x) * -ry + (s.origin.y - A.y) * rx;  // the way it is faced
  const float beside = std::fabs(across);
  if (s.onground && s.waterlevel < 2 && std::fabs(A.z - s.origin.z) <= kStepHeight &&
      (behind > kLadderBehind || beside > kLadderBeside)) {
    w.yaw += wrap(yaw_at(s.origin, A) - w.yaw);
    w.pitch = 0;
    w.jump = false;
    return;
  }
  if (across > kLadderCentre || across < -kLadderCentre)
    w.side = std::clamp(across / (2 * kLadderCentre), -1.f, 1.f);
  // Under an edge beside the way up (jail5's beam, four units over his shoulder), where the
  // ladder's own line is clear: a ladder lets him aside only slowly, and pressed up against the
  // edge not at all. Down again, coming back in line.
  const auto shut_over = [&](Vec3f o) {
    return player_trace(*s.world, o, o + Vec3f{0, 0, kLadderLook}).fraction < 1;
  };
  if (!s.onground && s.waterlevel < 2 && s.world != nullptr && shut_over(s.origin)) {
    // The line itself, then a unit to either side of it: jail5's touches the beam.
    for (const float to : {across, across - 1, across + 1}) {
      if (shut_over(s.origin + Vec3f{rx * to, ry * to, 0})) continue;
      w.forward = 0;
      w.side = to > 0 ? 1.f : -1.f;
      w.jump = false;
      w.duck = true;
      break;
    }
  }
  // q2dm7's ladder off the lower floor, jumped at from the side at 300 units/s, was flown past into
  // the slime behind it.
  const float past = s.velocity.x * rx + s.velocity.y * ry;
  if (s.onground && (past > kSlow || past < -kSlow)) {
    w.forward = 0;
    w.jump = false;
    w.side = past > 0 ? -1.f : 1.f;
  }
}

int32_t swum_under(const Pilot& p, const PilotSense& s, int32_t b) {
  constexpr size_t kSoon = 8;  // links on that the ride is looked for in
  constexpr float kField = 8;  // clear of the mover's sides by this much is clear of its field
  if (!p.set.swim_waits || s.waterlevel < 2) return -1;
  for (size_t k = p.k; k + 1 < p.route.size() && k < p.k + kSoon; k++) {
    const NavLink* l = link_of(*p.g, p.route[k], p.route[k + 1]);
    if (l == nullptr || l->kind != NavKind::ride) continue;
    const NavMover* rest = mover_of(p.g->movers, l->mover);
    const NavMover* now = mover_of(s.movers, l->mover);
    if (rest == nullptr || now == nullptr || moving_platform(*rest) || rest->top_called) return -1;
    const float up = now->absmin.z - rest->absmin.z;
    if (up <= kRideRest || aboard(p, s, l->mover)) return -1;
    const auto in_its_way = [&](Vec3f o) {
      return o.x + kPlayerMaxs.x > rest->absmin.x - kField &&
             o.x + kPlayerMins.x < rest->absmax.x + kField &&
             o.y + kPlayerMaxs.y > rest->absmin.y - kField &&
             o.y + kPlayerMins.y < rest->absmax.y + kField && o.z < now->absmin.z;
    };
    return in_its_way(s.origin) || in_its_way(node(*p.g, b).origin) ? l->mover : -1;
  }
  return -1;
}

void wait_afloat(Pilot& p, const PilotSense& s, int32_t ent, int32_t a, Want& w) {
  if (s.waterlevel >= 2) {
    w.jump = true;
    return;
  }
  const NavMover* rest = mover_of(p.g->movers, ent);
  const NavMover* now = mover_of(s.movers, ent);
  if (rest == nullptr || now == nullptr || !moving_platform(*rest) || node(*p.g, a).mover != ent ||
      node(*p.g, a).stop < 0 || !aboard(p, s, ent))
    return;
  // Where the route leaves it, that stop's place on its top as it stands now.
  size_t off = p.k;
  while (off + 1 < p.route.size() && node(*p.g, p.route[off + 1]).mover == ent &&
         node(*p.g, p.route[off + 1]).stop == node(*p.g, a).stop)
    off++;
  const NavNode& last = node(*p.g, p.route[off]);
  const Vec3f slid = platform_at(*rest, *now) - rest->stops[static_cast<size_t>(last.stop)];
  Vec3f leave = last.origin;
  if (off + 1 < p.route.size()) {
    // Off it on foot: from its top's nearest place to the floor he steps onto, his box still on it.
    // From its middle the walk out took longer than the platform stands there (e3m6's rafts side by
    // side: carried to and fro past the floor to the end of the map).
    const NavLink* out = link_of(*p.g, p.route[off], p.route[off + 1]);
    const Vec3f next = node(*p.g, p.route[off + 1]).origin;
    const Vec3f lo = now->absmin - slid - kPlayerMins, hi = now->absmax - slid - kPlayerMaxs;
    if (out != nullptr && out->kind == NavKind::walk &&
        std::fabs(next.z - leave.z) <= kStepHeight && lo.x < hi.x && lo.y < hi.y) {
      const Vec3f rim{std::clamp(next.x, lo.x, hi.x), std::clamp(next.y, lo.y, hi.y), leave.z};
      leave = s.world == nullptr ? rim : player_trace(*s.world, leave, rim).endpos;
    }
  }
  Vec3f place = leave + slid;
  if (s.world != nullptr && length(slid) > 1) {
    // Slid on under a wall (e4m4's first runs in under its quay): short of the wall, the raft
    // passing under him, not pressed along it and off the raft's side.
    const HullTrace tr = player_trace(*s.world, leave, place);
    if (!tr.startsolid && tr.fraction < 1) place = tr.endpos - slid * (kAfloatNear / length(slid));
  }
  const Vec3f to = place - s.origin;
  if (across({}, to) <= kAfloatNear) {
    p.k = off;
    return;
  }
  // From where his run will have carried him: keys held until he is there swing a runner past it
  // and back, and off the raft's end (e4m4's first, slid away from under him).
  const Vec3f left = to - s.velocity * kStops_s;
  if (across({}, left) <= kAfloatNear) return;
  const double rs = static_cast<double>(heading(left.x, left.y) - p.yaw) * (core::kPi / 180);
  w.forward = static_cast<float>(core::libm::cos(rs));
  w.side = static_cast<float>(-core::libm::sin(rs));
}

}  // namespace ge::shooterbots::pilot_parts
