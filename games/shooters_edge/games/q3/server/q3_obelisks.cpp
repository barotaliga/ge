// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// TEAM ARENA'S GOALS IN QUAKE III ARENA'S RULES: the obelisks that stand at each side's base and
// in the middle of a Team Arena map, and what Overload and Harvester make of them.
//
// - **A base marker** (`team_redobelisk`, `team_blueobelisk`) stays as the map placed it, for
//   clients to draw; the goal itself is a second entity at the same place, a 30-unit-wide,
//   87-high box dropped to the floor unless the map hangs it (spawn flag 1). The middle marker
//   (`team_neutralobelisk`) stands in One Flag and Harvester, with a goal only in Harvester.
//   Nothing of them is met outside the team goal games, or without Team Arena.
// - **Overload**: each side's obelisk is solid and has health (2500), regrowing 15 a second.
//   Only the other side can hurt it (its own side's hits pass harmlessly), and each hit gives
//   the dealer a tenth of its damage as points; the side it belongs to hears it is under attack,
//   at most every twenty seconds. Destroyed, it gives the other side a point and its destroyer
//   a capture's points, and stands again ten seconds later at full health. The marker carries
//   its state to clients: health in 0..255, and whether it stands, is hit or is down.
// - **Harvester**: a player killed (or leaving) sends a cube of his side up out of the middle
//   obelisk, thrown a way that turns with the clock; it lies thirty seconds. The cubes he
//   carried are lost. A player touching a cube of the other side carries one more; one of his
//   own is cleared away. Carrying cubes into the other side's obelisk scores them all: that
//   many team points and a capture's points each for him. A personal teleporter drops what he
//   carries where he stood.
//
// ge:summary Team Arena's obelisks: Overload's destructible bases, Harvester's cubes and goals
// ge:keywords q3 team-arena overload obelisk harvester cube skull goal regen destroyed
// ge:keywords obelisk-attacked team-score capture
// ge:skill shooter classic
// ge:test tests/shooters_edge_q3_game_test.cpp
#include <algorithm>
#include <string>

#include "shooters_edge/games/q3/defs/q3_items.hpp"
#include "shooters_edge/games/q3/defs/q3_move.hpp"
#include "shooters_edge/games/q3/server/q3_rules.hpp"

namespace shooters_edge::server {

namespace {

constexpr int32_t kRed = gc::kQ3TeamRed, kBlue = gc::kQ3TeamBlue;
constexpr int32_t kAttackCalledEveryMs = 20000;
constexpr float kCubeRiseFromMiddle = 44;
// The marker's frame: the obelisk standing, just hit, or down.
constexpr int32_t kStanding = 0, kHit = 1, kDown = 2;
constexpr int32_t kWhole = 0xff;

int32_t rival(int32_t team) { return team == kRed ? kBlue : kRed; }

bool overload(const Q3Game& g) { return g.set.game_type == gc::kQ3GameObelisk; }
bool harvest(const Q3Game& g) { return g.set.game_type == gc::kQ3GameHarvester; }

// The marker clients read the obelisk's state off.
Q3Ent& marker_of(Q3Game& g, const Q3Ent& goal) { return g.ents[goal.activator]; }

int32_t health_shown(const Q3Game& g, const Q3Ent& goal) {
  return goal.health * kWhole / std::max(g.set.obelisk_health, 1);
}

// The goal standing where the marker is, on the floor below unless the map hangs it.
Q3Ent& raise_goal(Q3Game& g, const Q3Ent& marker, int32_t team) {
  Q3Ent& goal = q3_spawn(g);
  const sh::Vec3f at = gc::q3_vec(marker.s.origin);
  q3_set_origin(goal, at);
  goal.r.mins = {-15, -15, 0};
  goal.r.maxs = {15, 15, 87};
  goal.s.type = gc::kQ3KindGeneral;
  goal.flags = kQ3FlNoKnockback;
  if (overload(g)) {
    goal.r.contents = gc::kQ3Solid;
    goal.take_damage = true;
    goal.health = g.set.obelisk_health;
    goal.die = Q3Die::obelisk;
    goal.think = Q3Think::obelisk_regen;
    goal.next_think = g.level.time + g.set.obelisk_regen_period * 1000;
  } else {
    goal.r.contents = gc::kQ3Trigger;
    goal.touch = Q3Touch::obelisk;
  }
  if (!(marker.spawn_flags & 1)) {
    // A unit up first: a box laid exactly on the floor may start inside it.
    const sh::Vec3f lifted = at + sh::Vec3f{0, 0, 1};
    const gc::Q3Trace fall =
        q3_trace(g.space, g.ents, lifted, goal.r.mins, goal.r.maxs, lifted - sh::Vec3f{0, 0, 4096},
                 q3_num(g, goal), gc::kQ3MaskSolid);
    if (fall.start_solid) {
      q3_print(g, "An obelisk starts inside the map at " + std::to_string(at.x) + " " +
                      std::to_string(at.y) + " " + std::to_string(at.z) + ".\n");
      goal.s.ground_entity = gc::kQ3EntityNone;
    } else {
      goal.s.ground_entity = fall.entity;  // it rides a mover it stands on
      q3_set_origin(goal, fall.end);
    }
  }
  goal.spawn_flags = team;
  goal.activator = q3_num(g, marker);
  q3_link(g.space, goal);
  return goal;
}

void regen(Q3Game& g, Q3Ent& goal) {
  goal.next_think = g.level.time + g.set.obelisk_regen_period * 1000;
  goal.think = Q3Think::obelisk_regen;
  if (goal.health >= g.set.obelisk_health) return;
  q3_add_event(g, goal, gc::kQ3EvPowerupRegeneration, 0);
  goal.health = std::min(goal.health + g.set.obelisk_regen_amount, g.set.obelisk_health);
  Q3Ent& marker = marker_of(g, goal);
  marker.s.model2 = health_shown(g, goal);
  marker.s.frame = kStanding;
}

void stand_again(Q3Game& g, Q3Ent& goal) {
  goal.take_damage = true;
  goal.health = g.set.obelisk_health;
  goal.think = Q3Think::obelisk_regen;
  goal.next_think = g.level.time + g.set.obelisk_regen_period * 1000;
  marker_of(g, goal).s.frame = kStanding;
}

// A capture's points and the capture shown over the scorer's head, `count` times counted.
void credit_capture(Q3Game& g, Q3Ent& scorer, sh::Vec3f at, int32_t count) {
  q3_add_score(g, scorer, at, q3_team_points(g).capture * count);
  Q3Client& c = g.client_of(scorer);
  q3_award(g, c, gc::kQ3EfAwardCapture, gc::kQ3PersCaptures);
  c.ps.persistant[gc::kQ3PersCaptures] += count - 1;
}

int32_t cube_of(int32_t team) {
  return gc::q3_find_item(team == kRed ? "item_redcube" : "item_bluecube", true);
}

}  // namespace

void q3_sp_obelisk(Q3Game& g, Q3Ent& e) {
  if (!g.set.team_arena) {
    q3_print(
        g, "No rule makes anything of a map entity of class " + std::string(e.class_name) + ".\n");
    return q3_free(g, e);
  }
  const bool middle = e.class_name == "team_neutralobelisk";
  const int32_t type = g.set.game_type;
  const bool wanted = middle ? type == gc::kQ3GameOneFlag || harvest(g) : type > gc::kQ3GameTeam;
  if (!wanted) return q3_free(g, e);
  const int32_t team = middle ? gc::kQ3TeamFree : e.class_name == "team_redobelisk" ? kRed : kBlue;
  e.s.type = gc::kQ3KindTeam;
  if (overload(g) && !middle) {
    raise_goal(g, e, team);
    e.s.model2 = kWhole;
    e.s.frame = kStanding;
  } else if (harvest(g)) {
    const Q3Ent& goal = raise_goal(g, e, team);
    if (middle) g.level.middle_obelisk = q3_num(g, goal);
  }
  e.s.model = team;
  q3_link(g.space, e);
}

void q3_obelisk_think(Q3Game& g, Q3Ent& e) {
  if (e.think == Q3Think::obelisk_respawn)
    stand_again(g, e);
  else
    regen(g, e);
}

void q3_obelisk_touch(Q3Game& g, Q3Ent& e, Q3Ent& other) {
  if (!other.is_client) return;
  Q3Client& c = g.client_of(other);
  if (rival(c.sess.team) != e.spawn_flags || c.sess.team == gc::kQ3TeamFree) return;
  const int32_t cubes = c.ps.generic1;
  if (cubes <= 0) return;
  q3_team_tell(g, -1, c.pers.name + "^7 brought in " + std::to_string(cubes) + " skulls.\n");
  q3_team_score(g, gc::q3_vec(e.s.pos.base), c.sess.team, cubes);
  q3_team_gesture(g, c.sess.team);
  credit_capture(g, other, e.r.origin, cubes);
  c.ps.generic1 = 0;
  q3_calculate_ranks(g);
  Q3Ent& call = q3_temp_entity(g, gc::q3_vec(e.s.pos.base), gc::kQ3EvGlobalTeamSound);
  call.s.event_parm = e.spawn_flags == kBlue ? gc::kQ3CallBlueCapture : gc::kQ3CallRedCapture;
  call.r.sv_flags |= kQ3SvBroadcast;
}

void q3_obelisk_die(Q3Game& g, Q3Ent& e, int32_t attacker) {
  const int32_t winners = rival(e.spawn_flags);
  q3_team_score(g, gc::q3_vec(e.s.pos.base), winners, 1);
  q3_team_gesture(g, winners);
  q3_calculate_ranks(g);
  e.take_damage = false;
  e.think = Q3Think::obelisk_respawn;
  e.next_think = g.level.time + g.set.obelisk_respawn_delay * 1000;
  Q3Ent& marker = marker_of(g, e);
  marker.s.model2 = kWhole;
  marker.s.frame = kDown;
  q3_add_event(g, marker, gc::kQ3EvObeliskExplode, 0);
  if (q3_player(g, attacker)) credit_capture(g, g.ents[attacker], e.r.origin, 1);
  std::ranges::fill(g.level.obelisk_called_time, 0);
}

void q3_obelisk_pain(Q3Game& g, Q3Ent& e, int32_t attacker, int32_t take) {
  Q3Ent& marker = marker_of(g, e);
  marker.s.model2 = health_shown(g, e);
  if (marker.s.frame == kStanding) q3_add_event(g, e, gc::kQ3EvObeliskPain, 0);
  marker.s.frame = kHit;
  q3_add_score(g, g.ents[attacker], e.r.origin, std::max(take / 10, 1));
}

bool q3_obelisk_spared(Q3Game& g, const Q3Ent& e, const Q3Ent& by) {
  if (e.die != Q3Die::obelisk || !by.is_client) return false;
  const int32_t side = e.spawn_flags;
  if (side == g.client_of(by).sess.team) return true;
  int32_t& called = g.level.obelisk_called_time[side];
  if (called < g.level.time - kAttackCalledEveryMs) {
    Q3Ent& call = q3_temp_entity(g, gc::q3_vec(e.s.pos.base), gc::kQ3EvGlobalTeamSound);
    call.s.event_parm =
        side == kRed ? gc::kQ3CallRedObeliskAttacked : gc::kQ3CallBlueObeliskAttacked;
    call.r.sv_flags |= kQ3SvBroadcast;
    called = g.level.time;
  }
  return false;
}

void q3_toss_cubes(Q3Game& g, Q3Ent& self) {
  Q3Client& c = g.client_of(self);
  c.ps.generic1 = 0;
  const int32_t cube = cube_of(c.sess.team);
  if (!cube) return;
  // Thrown out level with the floor, the way turning a degree a millisecond.
  float angles[3] = {0, static_cast<float>(g.level.time % 360), 0};
  sh::Vec3f velocity = gc::q3_view_axes(angles).forward * 150.0f;
  velocity.z += 200.0f + q3_crandom(g) * 50.0f;
  sh::Vec3f from{};
  if (g.level.middle_obelisk >= 0)
    from = gc::q3_vec(g.ents[g.level.middle_obelisk].s.pos.base) +
           sh::Vec3f{0, 0, kCubeRiseFromMiddle};
  Q3Ent& lying = g.ents[q3_launch_item(g, cube, from, velocity)];
  lying.think = Q3Think::free;
  lying.next_think = g.level.time + g.set.cube_timeout * 1000;
  lying.spawn_flags = c.sess.team;
}

void q3_drop_cubes(Q3Game& g, Q3Ent& self) {
  Q3Client& c = g.client_of(self);
  const int32_t theirs = rival(c.sess.team);
  if (const int32_t cube = cube_of(theirs))
    for (int32_t n = 0; n < c.ps.generic1; ++n)
      g.ents[q3_drop_item(g, self, cube, 0)].spawn_flags = theirs;
  c.ps.generic1 = 0;
}

}  // namespace shooters_edge::server
