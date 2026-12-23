// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// The bots moving along their ways (bot_move.hpp): the next way chosen, the
// hands for each kind of way on the ground and in the air, blocked and stood-on entities, the
// look ahead along the route. One `Mover` carries a bot's frame through it all.
//
// ge:summary The bots moving: the next way, the hands of each kind, blocked checks
// ge:keywords bot-move travel-walk travel-jump travel-elevator travel-func-bob gap-distance
// ge:keywords barrier-jump air-control avoid-ways
// ge:skill gen3 bots
// ge:test tests/shooters_edge_q3_aas_test.cpp
#include "gen3/bot_move.hpp"

#include "gen3/bot_move_internal.hpp"

namespace ge::gen3 {

using namespace detail::bot_moving;

namespace detail::bot_moving {

bool Mover::looks(sh::Vec3f want) const {
  return std::fabs(turn_between(want.x, ms.view.x)) < 5 &&
         std::fabs(turn_between(want.y, ms.view.y)) < 5;
}

Mover::R Mover::weapon_jump(const AasWay& w, int32_t weapon, bool aims_first) {
  R r;
  sh::Vec3f dir = flat_to(w.start, ms.origin);
  const float d = sh::normalize(dir);
  const auto straight_down = [](sh::Vec3f along) {
    sh::Vec3f v = to_angles(along);
    v.x = 90;
    return v;
  };
  // The rocket jump looks down its way before it checks the aim; the BFG jump checks the aim
  // it has not set yet (straight ahead), as shipped.
  const sh::Vec3f checked = aims_first ? straight_down(dir) : sh::Vec3f{};
  const bool fires = d < 5 && looks(checked);
  if (fires) {
    dir = flat_to(w.end, ms.origin);
    sh::normalize(dir);
    act(botact::kJump);
    act(botact::kAttack);
    move(dir, 800);
    ms.jumped_way = ms.last_way;
  } else {
    move(dir, approach_speed(400, 400, 5, d, 80));
  }
  r.view = straight_down(dir);
  hands.view = r.view;
  hands.weapon = weapon;
  r.weapon = weapon;
  r.flags |= botmr::kMovementViewSet | botmr::kMovementWeapon;
  r.dir = dir;
  return r;
}

Mover::R Mover::weapon_jump_air(const AasWay& w) {
  R r;
  if (!ms.jumped_way) return r;
  sh::Vec3f dir;
  float speed;
  if (!air_control(w.end, dir, speed)) {
    dir = flat_to(w.end, ms.origin);
    sh::normalize(dir);
    speed = 400;
  }
  move(dir, speed);
  r.dir = dir;
  return r;
}

Mover::R Mover::jump_pad(const AasWay& w) {
  R r;
  sh::Vec3f dir = flat_to(w.start, ms.origin);
  sh::normalize(dir);
  check_blocked(dir, true, r);
  move(dir, 400);
  r.dir = dir;
  return r;
}

Mover::R Mover::jump_pad_air(const AasWay& w) {
  R r;
  sh::Vec3f dir;
  float speed;
  if (!air_control(w.end, dir, speed)) {
    dir = flat_to(w.end, ms.origin);
    sh::normalize(dir);
    speed = 400;
  }
  check_blocked(dir, true, r);
  move(dir, speed);
  r.dir = dir;
  return r;
}

Mover::R Mover::travel(const AasWay& w, bool air) {
  const int32_t kind = kind_of(w);
  if (kind < 0 || static_cast<size_t>(kind) >= std::size(kHands)) return R{};
  const KindHands& h = kHands[static_cast<size_t>(kind)];
  return (this->*(air ? h.air : h.ground))(w);
}

Mover::R Mover::in_goal_area(const BotGoal& goal) {
  const bool swimming = (ms.flags & botmfl::kSwimming) != 0;
  // The way chosen is let go: the next frame outside the goal's area chooses afresh.
  ms.last_way = 0;
  ms.last_area = 0;
  ms.last_goal_area = goal.area;
  R r;
  r.travel = static_cast<int32_t>(swimming ? Travel::swim : Travel::walk);
  sh::Vec3f dir = flat_to(goal.origin, ms.origin);
  if (swimming) dir.z = goal.origin.z - ms.origin.z;
  const float d = sh::normalize(dir);
  const float speed = goal.no_slow_approach ? 400 : approach_speed(400, 400, 4, d, 100);
  check_blocked(dir, true, r);
  move(dir, speed < 10 ? 0 : speed);
  r.dir = dir;
  if (swimming) {
    r.view = to_angles(dir);
    r.flags |= botmr::kSwimView;
  }
  ms.last_origin = ms.origin;
  return r;
}

// Standing on an entity: a plat or a bobbing platform takes its own way; a door or a static
// model is fine inside an area with ways; anything else blocks. True when the move ends here.
bool Mover::on_entity(R& r) {
  const int32_t e = stood_on();
  if (e == -1) return false;
  const int32_t n = entity_model(e);
  const BotModelKind k = model(n).kind;
  auto block = [&] {
    r.blocked = true;
    r.blocker = e;
    r.flags |= botmr::kOnObstacle;
    return true;
  };
  if (k == BotModelKind::plat || k == BotModelKind::bob) {
    const Travel own = k == BotModelKind::plat ? Travel::elevator : Travel::func_bob;
    const AasWay& now = way(ms.last_way);
    if (!is(now, own) || model_of(now) != n) {
      const int32_t found = mover_way(n);
      if (found == 0) return block();
      ms.last_way = found;
      ms.way_until = lib.time + keep_for(kind_of(way(found)));
    }
    r.flags |= k == BotModelKind::plat ? botmr::kOnElevator : botmr::kOnBob;
    return false;
  }
  if (k == BotModelKind::still || k == BotModelKind::door) {
    ms.area = bot_way_area(lib, ms.origin);
    return has_ways(ms.area) ? false : block();
  }
  return block();
}

// The first elevator way of inline model `n`, or bobbing way of it.
int32_t Mover::mover_way(int32_t n) const {
  for (size_t i = 1; i < aas.ways.size(); ++i) {
    const AasWay& w = aas.ways[i];
    if (is(w, Travel::elevator) && w.face == n) return static_cast<int32_t>(i);
    if (is(w, Travel::func_bob) && model_of(w) == n) return static_cast<int32_t>(i);
  }
  return 0;
}

// Whether the way from the last frame still holds.
bool Mover::keeps_way(const AasWay& w, const BotGoal& goal, int32_t allowed, const R& r) {
  int32_t need = tfl_of(static_cast<Travel>(kind_of(w)));
  if (w.kind & kTravelNotRed) need |= tfl::kNotRed;
  if (w.kind & kTravelNotBlue) need |= tfl::kNotBlue;
  if (!(need & allowed)) return false;
  if (is(w, Travel::grapple))
    return ms.way_until >= lib.time && !(ms.flags & botmfl::kGrappleReset);
  if (is(w, Travel::elevator) || is(w, Travel::func_bob)) {
    // As shipped, only a bobbing platform underfoot holds the way longer.
    if (r.flags & botmr::kOnBob) ms.way_until = lib.time + 5;
    return ms.area != w.area && ms.way_until >= lib.time;
  }
  return ms.last_goal_area == goal.area && ms.way_until >= lib.time && ms.last_area == ms.area;
}

void Mover::on_ground_or_swimming(const BotGoal& goal, int32_t allowed, R& r) {
  ms.area = bot_way_area(lib, ms.origin);
  if (ms.area == 0) {
    r.failure = r.blocked = true;
    r.blocker = 0;
    r.why = botmr::kInSolid;
    return;
  }
  if (ms.area == goal.area) {
    r = in_goal_area(goal);
    return;
  }
  int32_t n = ms.last_way;
  if (n && !keeps_way(way(n), goal, allowed, r)) n = 0;
  int32_t spot_flags = 0;
  if (!n) {
    n = way_to_goal(ms.origin, ms.area, ms.last_goal_area, ms.last_area, avoid_of(), goal, allowed,
                    allowed, &ms.spots, &spot_flags);
    ms.way_area = ms.area;
    ms.jumped_way = 0;
    ms.flags &= ~botmfl::kGrappleReset;
    if (n) {
      ms.way_until = lib.time + keep_for(kind_of(way(n)));
      avoid_later(n);
    }
  }
  ms.last_way = n;
  ms.last_goal_area = goal.area;
  ms.last_area = ms.area;
  if (!n) {
    r.failure = true;
    r.flags |= spot_flags;
    return;
  }
  const AasWay& w = way(n);
  const int32_t kept = r.flags;
  r = travel(w, false);
  r.flags |= kept & (botmr::kOnElevator | botmr::kOnBob);
  r.travel = w.kind;
  r.flags |= spot_flags;
  sh::Vec3f target;
  if (ms.look_ahead && !(r.flags & (botmr::kMovementView | botmr::kSwimView)) &&
      look_along(w, goal, allowed, target)) {
    r.look = to_angles(target - ms.origin);
    r.flags |= botmr::kLookAhead;
  }
}

// Where to look along the route from way `w`'s end: the goal once the route enters its area, or
// the end of the first way more than 120 time units nearer the goal than `w`'s end. Followed
// only while the time to the goal shrinks.
bool Mover::look_along(const AasWay& w, const BotGoal& goal, int32_t allowed, sh::Vec3f& target) {
  constexpr int32_t kNearer = 120;
  constexpr int kMostWays = 64;  // a bound beside the shrinking time
  if (w.area == goal.area) {
    target = goal.origin;
    return true;
  }
  int32_t first_time = 0, first_way = 0;
  if (!aas_route(lib.routes, w.area, &w.end, goal.area, allowed, first_time, first_way))
    return false;
  int32_t area = w.area, last_area = ms.area, last_time = first_time;
  sh::Vec3f at = w.end;
  for (int i = 0; i < kMostWays; ++i) {
    const int32_t n = way_to_goal(at, area, goal.area, last_area, Avoid{}, goal, allowed, allowed,
                                  nullptr, nullptr);
    if (!n) return false;
    const AasWay& next = way(n);
    if (next.area == goal.area) {
      target = goal.origin;
      return true;
    }
    int32_t time = 0, first = 0;
    if (!aas_route(lib.routes, next.area, &next.end, goal.area, allowed, time, first)) return false;
    if (first_time - time > kNearer) {
      target = next.end;
      return true;
    }
    if (time >= last_time) return false;  // no nearer: a loop ends here
    last_time = time;
    last_area = area;
    area = next.area;
    at = next.end;
  }
  return false;
}

// In the air: find the way being finished, a jump pad used unknowingly included.
void Mover::in_air(const BotGoal& goal, int32_t allowed, R& r) {
  const sh::Vec3f back = sh::mad(ms.origin, -2 * ms.think_time, ms.velocity);
  const std::vector<AasCrossing> crossed = aas_trace_areas(aas, ms.origin, back, 16);
  for (auto c = crossed.rbegin(); c != crossed.rend(); ++c) {
    if (!(settings(c->area).contents & kAasJumpPad)) continue;
    int32_t n = way_to_goal(back, c->area, ms.last_goal_area, ms.last_area, avoid_of(), goal,
                            allowed, tfl::kJumpPad, &ms.spots, nullptr);
    // Avoid spots are not asked for a jump pad's route: an empty list asks none.
    if (!n) {
      const AasAreaSettings& s = settings(c->area);
      for (int32_t i = s.first_way; i < s.first_way + s.way_count && !n; ++i)
        if (is(way(i), Travel::jump_pad)) n = i;
    }
    if (n) {
      ms.last_way = n;
      ms.last_area = c->area;
      break;
    }
  }
  if (!ms.last_way) return;
  const AasWay& w = way(ms.last_way);
  const int32_t kept = r.flags;
  r = travel(w, true);
  r.flags |= kept & (botmr::kOnElevator | botmr::kOnBob);
  r.travel = w.kind;
}

}  // namespace detail::bot_moving

BotLib bot_lib(const Aas& aas, const BotSettings& settings, std::vector<BotModel> models) {
  BotLib lib;
  lib.aas = &aas;
  lib.routes = aas_routes(aas);
  lib.links.in_area.resize(aas.areas.size());
  lib.physics = aas_physics_from(settings);
  const auto n = [&](std::string_view name) { return bot_setting_number(settings, name); };
  lib.step = n("sv_step");
  lib.barrier = n("sv_maxbarrier");
  lib.gravity = n("sv_gravity");
  lib.rocket_weapon = static_cast<int32_t>(n("weapindex_rocketlauncher"));
  lib.bfg_weapon = static_cast<int32_t>(n("weapindex_bfg10k"));
  lib.grapple_weapon = static_cast<int32_t>(n("weapindex_grapple"));
  lib.missile_kind = static_cast<int32_t>(n("entitytypemissile"));
  const int32_t clients = static_cast<int32_t>(n("maxclients"));
  lib.hands.resize(static_cast<size_t>(clients > 0 ? clients : 0));
  lib.entities = bot_entities(std::move(models), static_cast<int32_t>(n("maxentities")));
  return lib;
}

void bot_start_frame(BotLib& lib, float time) {
  lib.time = time;
  bot_world_frame(lib.entities, lib.links);
}

void bot_move_begin(BotMoveState& ms, const BotMoveInit& init) {
  ms.origin = init.origin;
  ms.velocity = init.velocity;
  ms.view_offset = init.view_offset;
  ms.entity = init.entity;
  ms.client = init.client;
  ms.think_time = init.think_time;
  ms.presence = init.presence;
  ms.view = init.view;
  constexpr int32_t kFromGame = botmfl::kOnGround | botmfl::kTeleported | botmfl::kWaterJump |
                                botmfl::kWalk | botmfl::kGrapplePull;
  ms.flags = (ms.flags & ~kFromGame) | (init.flags & kFromGame);
}

BotMoveResult bot_move_to_goal(BotLib& lib, BotMoveState& ms, const BotGoal* goal,
                               int32_t allowed) {
  BotMoveResult r;
  if (!lib.aas || ms.client < 0 || static_cast<size_t>(ms.client) >= lib.hands.size()) {
    r.failure = true;
    return r;
  }
  Mover m(lib, ms);
  m.grapple_let_go(m.way(ms.last_way));
  if (!goal) {
    r.failure = true;
    return r;
  }
  ms.flags &= ~(botmfl::kSwimming | botmfl::kAgainstLadder);
  if (aas_on_ground(*lib.aas, &lib.links, lib.physics, ms.origin, ms.presence, ms.entity))
    ms.flags |= botmfl::kOnGround;
  if ((ms.flags & botmfl::kOnGround) && m.on_entity(r)) return r;
  if (aas_swimming(lib.world, ms.origin)) ms.flags |= botmfl::kSwimming;
  if (aas_against_ladder(*lib.aas, ms.origin)) ms.flags |= botmfl::kAgainstLadder;
  if (ms.flags & (botmfl::kOnGround | botmfl::kSwimming | botmfl::kAgainstLadder))
    m.on_ground_or_swimming(*goal, allowed, r);
  else
    m.in_air(*goal, allowed, r);
  if (r.blocked) ms.way_until -= 10 * ms.think_time;
  ms.last_origin = ms.origin;
  return r;
}

namespace detail::bot_moving {

// Whether a step (or with `jump` a jump) along `flat` at `speed` is safe by the bot map's
// foresight: it ends no hard landing, slime or lava, a jump comes down within its 30 frames onto
// no gap, and it carries the bot at least half a think's run.
bool safe_step(BotLib& lib, const BotMoveState& ms, Mover& m, sh::Vec3f flat, float speed,
               bool jump, int32_t presence) {
  constexpr int32_t kHarm = aas_stop::kHardLanding | aas_stop::kEnterSlime | aas_stop::kEnterLava;
  constexpr int32_t kWet = aas_stop::kEnterWater | kHarm;
  AasMoveAsk ask;
  ask.entity = ms.entity;
  ask.origin = {ms.origin.x, ms.origin.y, ms.origin.z + 0.5f};
  ask.presence = presence;
  ask.velocity = ms.velocity;
  ask.wish = flat * speed;
  ask.wish.z = jump ? 400.0f : ask.wish.z;
  ask.frames = jump ? 30 : 2;
  ask.wish_frames = jump ? 1 : 2;
  ask.stop = jump ? (kWet | aas_stop::kHitGround) : kWet;
  AasMove seen;
  aas_predict(*lib.aas, &lib.links, lib.world, lib.physics, ask, seen);
  if (jump && seen.frames >= ask.frames) return false;  // never came down
  if (seen.stopped_by & kHarm) return false;
  if (seen.stopped_by & aas_stop::kHitGround) {
    sh::Vec3f along = seen.velocity;
    sh::normalize(along);
    for (const sh::Vec3f on : {along, flat})
      if (m.gap_distance(seen.end, on, ms.entity) > 0) return false;
  }
  return sh::length(flat_to(seen.end, ms.origin)) >= speed * ms.think_time * 0.5f;
}

}  // namespace detail::bot_moving

bool bot_move_in_direction(BotLib& lib, BotMoveState& ms, sh::Vec3f dir, float speed,
                           int32_t kind) {
  if (!lib.aas || ms.client < 0 || static_cast<size_t>(ms.client) >= lib.hands.size()) return false;
  Mover m(lib, ms);
  // In water any way goes.
  if (aas_swimming(lib.world, ms.origin)) {
    sh::Vec3f unit = dir;
    sh::normalize(unit);
    m.move(unit, speed);
    return true;
  }
  const bool grounded =
      (ms.flags & botmfl::kOnGround) ||
      aas_on_ground(*lib.aas, &lib.links, lib.physics, ms.origin, ms.presence, ms.entity);
  if (grounded) ms.flags |= botmfl::kOnGround;
  if (!grounded) {
    // In the air after a barrier jump: steer once near the top or coming down.
    const bool steering = (ms.flags & botmfl::kBarrierJump) && ms.velocity.z < 50;
    if (steering) m.move(dir, speed);
    return true;
  }
  if (m.barrier_jump(dir, speed)) return true;
  ms.flags &= ~botmfl::kBarrierJump;
  sh::Vec3f flat{dir.x, dir.y, 0};
  sh::normalize(flat);
  // A gap ahead is jumped.
  const bool jump = (kind & botmv::kJump) || m.gap_distance(ms.origin, flat, ms.entity) > 0;
  const bool crouch = (kind & botmv::kCrouch) != 0;
  const int32_t presence =
      crouch && !(kind & botmv::kJump) ? kAasPresenceCrouch : kAasPresenceStand;
  if (!safe_step(lib, ms, m, flat, speed, jump, presence)) return false;
  if (jump) m.act(botact::kJump);
  if (crouch) m.act(botact::kCrouch);
  m.move(flat, speed);
  return true;
}

int32_t bot_way_area_at_floor(const BotLib& lib, sh::Vec3f origin, bool at_floor) {
  const Aas& aas = *lib.aas;
  auto has_ways = [&](int32_t a) {
    return a > 0 && static_cast<size_t>(a) < aas.settings.size() &&
           aas.settings[static_cast<size_t>(a)].way_count > 0;
  };
  int32_t first = 0;
  for (int pass = 0; pass < 2; ++pass) {
    sh::Vec3f at = origin;
    if (pass > 0) {
      const AasHit down = aas_trace(aas, origin, {origin.x, origin.y, origin.z - 800},
                                    kAasPresenceCrouch, nullptr, -1);
      if (!down.start_solid) at = down.end;
    }
    first = 0;
    const int32_t here = aas_area_at(aas, at);
    if (here) {
      first = here;
      if (has_ways(here)) return here;
    }
    int32_t best = 0;
    float best_d = 999999;
    for (int z = 1; z >= -1; --z) {
      for (int x = 1; x >= -1; --x) {
        for (int y = 1; y >= -1; --y) {
          const sh::Vec3f probe{at.x + static_cast<float>(x * 8), at.y + static_cast<float>(y * 8),
                                at.z + static_cast<float>(z * 12)};
          for (const AasCrossing& c : aas_trace_areas(aas, at, probe, 10)) {
            if (!has_ways(c.area)) continue;
            const float d = sh::length(c.at - at);
            if (d < best_d) {
              best = c.area;
              best_d = d;
            }
          }
        }
      }
      if (best) return best;
    }
    if (!at_floor) break;
  }
  return first;
}

int32_t bot_way_area(const BotLib& lib, sh::Vec3f origin) {
  const Aas& aas = *lib.aas;
  auto has_ways = [&](int32_t a) {
    return a > 0 && static_cast<size_t>(a) < aas.settings.size() &&
           aas.settings[static_cast<size_t>(a)].way_count > 0;
  };
  int32_t first = aas_area_at(aas, origin);
  if (first && has_ways(first)) return first;
  for (const AasCrossing& c : aas_trace_areas(aas, origin, {origin.x, origin.y, origin.z + 4}, 10))
    if (has_ways(c.area)) return c.area;
  int32_t best = 0;
  float best_d = 999999;
  for (int z = 1; z >= -1; --z) {
    for (int x = 1; x >= -1; --x) {
      for (int y = 1; y >= -1; --y) {
        const sh::Vec3f probe{origin.x + static_cast<float>(x * 8),
                              origin.y + static_cast<float>(y * 8),
                              origin.z + static_cast<float>(z * 12)};
        for (const AasCrossing& c : aas_trace_areas(aas, origin, probe, 10)) {
          if (has_ways(c.area)) {
            const float d = sh::length(c.at - origin);
            if (d < best_d) {
              best = c.area;
              best_d = d;
            }
          }
          if (!first) first = c.area;
        }
      }
    }
    if (best) return best;
  }
  return first;
}

namespace detail::bot_moving {

// Adds the stretch `from`..`to` to a look-ahead of `most` units: true once it is used up.
bool add_stretch(sh::Vec3f from, sh::Vec3f to, float most, float& gone, sh::Vec3f& target) {
  sh::Vec3f dir = to - from;
  const float d = sh::normalize(dir);
  if (gone + d < most) {
    target = to;
    gone += d;
    return false;
  }
  target = sh::mad(from, most - gone, dir);
  gone = most;
  return true;
}

}  // namespace detail::bot_moving

int32_t bot_standing_area(const BotLib& lib, sh::Vec3f origin, int32_t entity) {
  const Aas& aas = *lib.aas;
  sh::Vec3f mins, maxs;
  aas_presence_box(aas, kAasPresenceCrouch, mins, maxs);
  AasWorldHit under;
  if (lib.world.trace != nullptr)
    lib.world.trace(lib.world.context, origin, mins, maxs, {origin.x, origin.y, origin.z - 3},
                    entity, kSolidMask, under);
  if (lib.world.trace == nullptr || under.start_solid || under.fraction >= 1 ||
      under.entity == kAasNoEntity || under.entity == kAasWorldEntity)
    return bot_way_area(lib, origin);
  // On a mover: the area its first way leads to.
  const int32_t model = bot_entity_model(lib.entities, under.entity);
  const std::vector<BotModel>& models = lib.entities.models;
  const BotModelKind kind = model >= 0 && static_cast<size_t>(model) < models.size()
                                ? models[static_cast<size_t>(model)].kind
                                : BotModelKind::other;
  if (kind == BotModelKind::plat || kind == BotModelKind::bob) {
    for (size_t i = 1; i < aas.ways.size(); ++i) {
      const AasWay& w = aas.ways[i];
      if ((is(w, Travel::elevator) && w.face == model) ||
          (is(w, Travel::func_bob) && (w.face & 0xFFFF) == model))
        return w.area;
    }
  }
  if (aas_swimming(lib.world, origin)) return bot_way_area(lib, origin);
  const int32_t here = bot_way_area(lib, origin);
  if (here > 0 && static_cast<size_t>(here) < aas.settings.size() &&
      aas.settings[static_cast<size_t>(here)].way_count > 0)
    return here;
  // On another body: the area of the ground under it.
  const AasHit down =
      aas_trace(aas, origin, {origin.x, origin.y, origin.z - 800}, kAasPresenceCrouch, nullptr, -1);
  return bot_way_area(lib, down.start_solid ? origin : down.end);
}

bool bot_view_target(BotLib& lib, const BotMoveState& ms, const BotGoal* goal, int32_t allowed,
                     float ahead, sh::Vec3f& target) {
  if (!lib.aas || !ms.last_way || !goal || static_cast<size_t>(ms.client) >= lib.hands.size())
    return false;
  BotMoveState copy = ms;
  Mover m(lib, copy);
  int32_t n = ms.last_way, last_area = ms.last_area;
  sh::Vec3f at = ms.origin;
  float gone = 0;
  while (n && gone < ahead) {
    const AasWay& w = m.way(n);
    if (add_stretch(at, w.start, ahead, gone, target)) return true;
    if (is(w, Travel::teleport) || is(w, Travel::rocket_jump) || is(w, Travel::bfg_jump))
      return true;  // never look past these
    if (!is(w, Travel::jump_pad) && !is(w, Travel::elevator) && !is(w, Travel::func_bob)) {
      if (add_stretch(w.start, w.end, ahead, gone, target)) return true;
    }
    n = m.way_to_goal(w.end, w.area, ms.last_goal_area, last_area, m.avoid_of(), *goal, allowed,
                      allowed, nullptr, nullptr);
    at = w.end;
    last_area = w.area;
    if (last_area == goal->area) {
      add_stretch(w.end, goal->origin, ahead, gone, target);
      return true;
    }
  }
  return false;
}

bool bot_predict_visible(BotLib& lib, sh::Vec3f origin, int32_t area, const BotGoal* goal,
                         int32_t allowed, sh::Vec3f& target) {
  if (!lib.aas || !goal || !area || !goal->area || lib.hands.empty()) return false;
  BotMoveState scratch;
  Mover m(lib, scratch);
  auto seen = [&](sh::Vec3f p) {
    return m.trace(goal->origin, {}, {}, p, goal->entity, kSolidMask).fraction >= 1;
  };
  int32_t last_area = area;
  sh::Vec3f at = origin;
  for (int i = 0; i < 20 && area != goal->area; ++i) {
    const int32_t n = m.way_to_goal(at, area, goal->area, last_area, Mover::Avoid{}, *goal, allowed,
                                    allowed, nullptr, nullptr);
    if (!n) return false;
    const AasWay& w = m.way(n);
    if (seen(w.start)) {
      target = w.start;
      return true;
    }
    if (seen(w.end) || w.area == goal->area) {
      target = w.end;
      return true;
    }
    last_area = area;
    area = w.area;
    at = w.end;
  }
  return false;
}

void bot_add_avoid_spot(BotMoveState& ms, sh::Vec3f at, float radius, int32_t kind) {
  if (kind == kAvoidClear) {
    ms.spots.clear();
    return;
  }
  if (static_cast<int32_t>(ms.spots.size()) >= kMostSpots) return;
  ms.spots.push_back({at, radius, kind});
}

void bot_reset_avoid_ways(BotMoveState& ms) {
  ms.avoid_way = ms.avoid_tries = 0;
  ms.avoid_until = 0;
}

void bot_reset_last_avoid_way(BotMoveState& ms) {
  if (ms.avoid_until <= 0) return;
  ms.avoid_until = 0;
  if (ms.avoid_tries > 0) --ms.avoid_tries;
}

void bot_avoid_this_way(BotMoveState& ms, float until) {
  if (ms.last_way == 0) return;
  ms.avoid_way = ms.last_way;
  ms.avoid_tries = kAvoidTries + 1;
  ms.avoid_until = until;
  ms.last_way = 0;
}

BotModelKind bot_model_kind(const char* classname) {
  struct Named {
    const char* name;
    BotModelKind kind;
  };
  static constexpr Named kNamed[] = {{"func_bobbing", BotModelKind::bob},
                                     {"func_plat", BotModelKind::plat},
                                     {"func_train", BotModelKind::bob},
                                     {"func_door", BotModelKind::door},
                                     {"func_static", BotModelKind::still}};
  for (const Named& n : kNamed) {
    const char* a = n.name;
    const char* b = classname;
    while (*a && *b &&
           std::tolower(static_cast<unsigned char>(*a)) ==
               std::tolower(static_cast<unsigned char>(*b))) {
      ++a;
      ++b;
    }
    if (*a == 0 && *b == 0) return n.kind;
  }
  return BotModelKind::other;
}

}  // namespace ge::gen3
