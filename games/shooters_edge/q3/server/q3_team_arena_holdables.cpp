// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// TEAM ARENA'S HELD ITEMS IN QUAKE III ARENA'S RULES: the kamikaze, the portal and the
// invulnerability sphere, each used once from the holdable slot (the move raises its use event).
//
// - **The kamikaze** kills its holder and leaves a blast where he stood that grows for two
//   seconds, a tick every tenth: a shock wave that knocks everyone in its ring away (25 points,
//   friends too) and, from a quarter second on, a burning sphere that takes 400 from everything
//   inside it. Each reaches a thing once in three seconds. The ground shakes under every player
//   while it lasts, and everyone hears it. Killed while holding it, a player leaves a timer that
//   sets it off from his corpse five seconds later; a corpse that bursts first takes it away.
// - **The portal**: the first use drops the way out where he stands and hands the item back; the
//   second drops the way in, which opens a second later. Both last two minutes and break after
//   200 points. Walking in drops a carried flag and comes out at the way out; with the way out
//   gone it kills (at the place the way out stood, if it ever did).
// - **The sphere**: ten seconds in which the holder cannot move and nothing harms him but a mine
//   stuck on him, which then goes off in two seconds instead of ten, takes 1000 and ends the
//   sphere. A hit that meets the sphere ripples it where it struck. It grows wide only where it
//   traps nobody.
//
// ge:summary Team Arena's held items in the rules: kamikaze blast, portal pair, invulnerability
// ge:keywords q3 team-arena holdable kamikaze shock-wave death-timer portal teleporter
// ge:keywords invulnerability sphere juiced earthquake
// ge:skill shooter classic
// ge:test tests/shooters_edge_q3_game_test.cpp
#include <algorithm>
#include <span>
#include <utility>

#include "shooters_edge/q3/defs/q3_items.hpp"
#include "shooters_edge/q3/defs/q3_move.hpp"
#include "shooters_edge/q3/defs/q3_player_entity.hpp"
#include "shooters_edge/q3/server/q3_rules.hpp"

namespace shooters_edge::server {

namespace {

// The kamikaze, in ms from the blast's start: a tick each tenth of a second, the burning sphere
// from a quarter second on, both grown to their widest at the end.
constexpr int32_t kTickMs = 100, kBurnFromMs = 250, kBlastEndsMs = 2000;
constexpr int32_t kShockWidest = 1320, kBurnWidest = 720;
constexpr int32_t kShockHarm = 25, kBurnHarm = 400;
constexpr float kShockPush = 400, kShockLift = 100;
constexpr int32_t kReachedOnceInMs = 3000;
constexpr float kAimedAbove = 24;  // a blast pushes at a point this far over a thing's origin
constexpr int32_t kTimerMs = 5000;
// The ground shaking: the view tilted up to this many degrees, a standing player shoved up to
// this far each way and hopped.
constexpr float kQuakeTilt = 2, kQuakeShove = 120, kQuakeHop = 30, kQuakeHopMore = 25;
constexpr int32_t kCertainDeath = 100000;

constexpr int32_t kPortalLastsMs = 2 * 60 * 1000, kPortalOpensMs = 1000, kPortalHealth = 200;
constexpr std::string_view kWayOut = "hi_portal destination", kWayIn = "hi_portal source";

constexpr int32_t kSphereMs = 10000;
constexpr float kSphereRadius = 42, kSphereWide = 42;

// How far `at` lies from `e`'s box (0 inside it).
float gap_to(const Q3Ent& e, sh::Vec3f at) {
  const auto out = [](float v, float lo, float hi) {
    return v < lo ? lo - v : v > hi ? v - hi : 0;
  };
  return sh::length({out(at.x, e.r.absmin.x, e.r.absmax.x), out(at.y, e.r.absmin.y, e.r.absmax.y),
                     out(at.z, e.r.absmin.z, e.r.absmax.z)});
}

// The slots of what lies within `reach` of `at`.
std::span<const int32_t> around(Q3Game& g, sh::Vec3f at, float reach,
                                int32_t (&found)[gc::kQ3MaxEntities]) {
  reach = std::max(reach, 1.0f);
  const sh::Vec3f r{reach, reach, reach};
  const int n = q3_entities_in_box(g.space, g.ents, at - r, at + r, found, gc::kQ3MaxEntities);
  return {found, static_cast<size_t>(n)};
}

// One ring of the blast: the shock wave knocks, the burning sphere hurts.
void ring(Q3Game& g, const Q3Ent& blast, float reach, bool burning) {
  const sh::Vec3f at = blast.r.origin;
  const int32_t now = g.level.time;
  int32_t found[gc::kQ3MaxEntities];
  for (const int32_t slot : around(g, at, reach, found)) {
    Q3Ent& e = g.ents[slot];
    int32_t& until = burning ? e.kamikaze_hit_until : e.kamikaze_shock_until;
    if ((burning && !e.take_damage) || until > now || gap_to(e, at) >= std::max(reach, 1.0f))
      continue;
    sh::Vec3f way = e.r.origin - at;
    way.z += kAimedAbove;
    q3_damage(g, e,
              {.damage = burning ? kBurnHarm : kShockHarm,
               .means = gc::kQ3MeansKamikaze,
               .flags = kQ3DamageRadius | kQ3DamageNoTeamProtection,
               .attacker = blast.activator,
               .dir = &way,
               .point = &at});
    until = now + kReachedOnceInMs;
    if (burning || !e.is_client) continue;
    sh::Vec3f flat{way.x, way.y, 0};
    sh::normalize(flat);
    float* const v = g.client_of(e).ps.velocity;
    v[0] = flat.x * kShockPush;
    v[1] = flat.y * kShockPush;
    v[2] = kShockLift;
  }
}

// The ground shakes: every player's view tilts anew, and those standing are shoved and hopped.
void shake(Q3Game& g, Q3Ent& blast) {
  const float tilt[3] = {q3_crandom(g) * kQuakeTilt, q3_crandom(g) * kQuakeTilt, 0};
  const float was[3] = {blast.move_dir.x, blast.move_dir.y, blast.move_dir.z};
  for (int32_t n = 0; n < g.level.max_clients; ++n) {
    if (!g.ents[n].in_use) continue;
    gc::Q3PlayerState& ps = g.clients[n].ps;
    if (ps.ground_entity != gc::kQ3EntityNone) {
      ps.velocity[0] += q3_crandom(g) * kQuakeShove;
      ps.velocity[1] += q3_crandom(g) * kQuakeShove;
      ps.velocity[2] = kQuakeHop + q3_random(g) * kQuakeHopMore;
    }
    for (int k = 0; k < 3; ++k) ps.delta_angles[k] += gc::q3_angle_to_short(tilt[k] - was[k]);
  }
  blast.move_dir = {tilt[0], tilt[1], tilt[2]};
}

void blast_grows(Q3Game& g, Q3Ent& blast) {
  const int32_t age = blast.count += kTickMs;
  // Each ring's reach in whole units.
  const int32_t shock = age * kShockWidest / kBlastEndsMs;
  ring(g, blast, static_cast<float>(shock), false);
  if (age >= kBurnFromMs) {
    const int32_t burn = (age - kBurnFromMs) * kBurnWidest / (kBlastEndsMs - kBurnFromMs);
    ring(g, blast, static_cast<float>(burn), true);
  }
  if (age >= kBlastEndsMs) return q3_free(g, blast);
  blast.next_think = g.level.time + kTickMs;
  shake(g, blast);
}

// The timer a dead holder of the kamikaze left, found by whom it waits on.
Q3Ent* timer_on(Q3Game& g, int32_t holder) {
  for (Q3Ent& e : std::span(g.ents, static_cast<size_t>(g.level.entity_count)))
    if (e.in_use && e.activator == holder && e.class_name == "kamikaze timer") return &e;
  return nullptr;
}

sh::Vec3f snapped(const float at[3]) {
  return {gc::q3_snap(at[0]), gc::q3_snap(at[1]), gc::q3_snap(at[2])};
}

// The way out of the portal numbered `id`, if it still stands.
const Q3Ent* way_out(const Q3Game& g, int32_t id) {
  for (int32_t at = q3_find_class(g, -1, kWayOut); at >= 0; at = q3_find_class(g, at, kWayOut))
    if (g.ents[at].count == id) return &g.ents[at];
  return nullptr;
}

// A gate of the portal where the player stands, with his box.
Q3Ent& gate_at(Q3Game& g, const Q3Ent& player, std::string_view model) {
  Q3Ent& gate = q3_spawn(g);
  gate.s.model = q3_model_index(g, model);
  q3_set_origin(gate, snapped(player.s.pos.base));
  gate.r.mins = player.r.mins;
  gate.r.maxs = player.r.maxs;
  gate.take_damage = true;
  gate.health = kPortalHealth;
  gate.die = Q3Die::portal;
  return gate;
}

void drop_way_out(Q3Game& g, Q3Ent& player) {
  Q3Ent& gate = gate_at(g, player, "models/powerups/teleporter/tele_exit.md3");
  gate.class_name = kWayOut;
  gate.r.contents = gc::kQ3Corpse;
  std::ranges::copy(player.s.apos.base, gate.s.angles);
  gate.think = Q3Think::free;
  gate.next_think = g.level.time + kPortalLastsMs;
  q3_link(g.space, gate);
  Q3Client& c = g.client_of(player);
  gate.count = c.portal_id = ++g.level.portal_sequence;
  // The item comes back for the way in.
  c.ps.stats[gc::kQ3StatHoldable] = gc::q3_find_item(gc::kQ3ItemHoldable, gc::kQ3HoldPortal, true);
}

void drop_way_in(Q3Game& g, Q3Ent& player) {
  Q3Ent& gate = gate_at(g, player, "models/powerups/teleporter/tele_enter.md3");
  gate.class_name = kWayIn;
  gate.r.contents = gc::kQ3Corpse | gc::kQ3Trigger;
  q3_link(g.space, gate);
  gate.count = std::exchange(g.client_of(player).portal_id, 0);
  gate.think = Q3Think::portal_open;
  gate.next_think = g.level.time + kPortalOpensMs;
  // Where the way out stands now: the way in still sends there, to die, once it is gone.
  if (const Q3Ent* out = way_out(g, gate.count)) gate.pos1 = gc::q3_vec(out->s.pos.base);
}

// The ripple a hit leaves on the sphere: where its line, run back from `point` against `dir`,
// meets the sphere on the near side.
void ripple(Q3Game& g, const Q3Ent& target, sh::Vec3f dir, sh::Vec3f point) {
  const sh::Vec3f middle = gc::q3_vec(g.client_of(target).ps.origin);
  sh::Vec3f back = -dir;
  sh::normalize(back);
  const sh::Vec3f off = point - middle;
  const float b = 2 * sh::dot(back, off);
  const float gap = b * b - 4 * (sh::dot(off, off) - kSphereRadius * kSphereRadius);
  if (gap < 0) return;
  const float run = (gap > 0 ? sh::root_of(gap) - b : -b) / 2;
  const sh::Vec3f met = point + back * run;
  Q3Ent& mark = q3_temp_entity(g, middle, gc::kQ3EvInvulnerabilityImpact);
  sh::Vec3f facing = gc::q3_to_angles(met - middle);
  facing.x += 90;
  if (facing.x > 360) facing.x -= 360;
  gc::q3_put(mark.s.angles, facing);
}

}  // namespace

void q3_use_team_arena_item(Q3Game& g, Q3Ent& player, int32_t event) {
  const int32_t held = event - gc::kQ3EvUseItem0;
  Q3Client& c = g.client_of(player);
  if (held == gc::kQ3HoldKamikaze) {
    c.invulnerable_until = 0;
    q3_start_kamikaze(g, player);
  } else if (held == gc::kQ3HoldPortal) {
    if (c.portal_id)
      drop_way_in(g, player);
    else
      drop_way_out(g, player);
  } else if (held == gc::kQ3HoldInvulnerability) {
    c.invulnerable_until = g.level.time + kSphereMs;
  }
}

void q3_start_kamikaze(Q3Game& g, Q3Ent& from) {
  const Q3Ent& stood = from.is_client ? from : g.ents[from.activator];
  const sh::Vec3f at = snapped(stood.s.pos.base);
  Q3Ent& blast = q3_spawn(g);
  blast.class_name = "kamikaze";
  blast.s.type = gc::kQ3KindEvents + static_cast<int32_t>(gc::kQ3EvKamikaze);
  blast.event_time = g.level.time;
  q3_set_origin(blast, at);
  blast.think = Q3Think::kamikaze;
  blast.next_think = g.level.time + kTickMs;
  blast.count = 0;
  blast.move_dir = {};
  q3_link(g.space, blast);
  if (from.is_client) {
    blast.activator = from.s.number;
    from.s.flags &= ~gc::kQ3EfKamikaze;
    g.client_of(from).ps.entity_flags &= ~gc::kQ3EfKamikaze;
    q3_damage(g, from,
              {.damage = kCertainDeath,
               .means = gc::kQ3MeansKamikaze,
               .flags = kQ3DamageNoProtection,
               .inflictor = from.s.number,
               .attacker = from.s.number});
  } else {
    // A timer: the blast is the dead holder's, also when his corpse carried it.
    blast.activator = stood.class_name == "bodyque" ? stood.r.owner : from.activator;
  }
  Q3Ent& call = q3_temp_entity(g, at, gc::kQ3EvGlobalTeamSound);
  call.s.event_parm = gc::kQ3CallKamikaze;
  call.r.sv_flags |= kQ3SvBroadcast;
}

void q3_kamikaze_death_timer(Q3Game& g, Q3Ent& player) {
  Q3Ent& timer = q3_spawn(g);
  timer.class_name = "kamikaze timer";
  std::ranges::copy(player.s.pos.base, timer.s.pos.base);
  timer.r.sv_flags |= kQ3SvNoClient;
  timer.think = Q3Think::kamikaze_timer;
  timer.next_think = g.level.time + kTimerMs;
  timer.activator = player.s.number;
}

void q3_kamikaze_to_body(Q3Game& g, int32_t player, int32_t body) {
  if (Q3Ent* timer = timer_on(g, player)) timer->activator = body;
}

void q3_kamikaze_defused(Q3Game& g, const Q3Ent& body) {
  if (!(body.s.flags & gc::kQ3EfKamikaze)) return;
  if (Q3Ent* timer = timer_on(g, body.s.number)) q3_free(g, *timer);
}

void q3_holdables_think(Q3Game& g, Q3Ent& e) {
  if (e.think == Q3Think::kamikaze) return blast_grows(g, e);
  if (e.think == Q3Think::kamikaze_timer) {
    q3_start_kamikaze(g, e);
    return q3_free(g, e);
  }
  // A way in opens, and goes when its two minutes are up.
  e.touch = Q3Touch::portal;
  e.think = Q3Think::free;
  e.next_think = g.level.time + kPortalLastsMs;
}

void q3_portal_touch(Q3Game& g, Q3Ent& gate, Q3Ent& other) {
  if (other.health <= 0 || !other.is_client) return;
  gc::Q3PlayerState& ps = g.client_of(other).ps;
  if (const int32_t flag = q3_carried_flag(ps)) {
    q3_drop_item(g, other, q3_item_of_power(flag), 0);
    ps.powerups[flag] = 0;
  }
  const sh::Vec3f facing = gc::q3_vec(gate.s.angles);
  if (const Q3Ent* out = way_out(g, gate.count))
    return q3_teleport_player(g, other, gc::q3_vec(out->s.pos.base), gc::q3_vec(out->s.angles));
  if (gate.pos1.x != 0 || gate.pos1.y != 0 || gate.pos1.z != 0)
    q3_teleport_player(g, other, gate.pos1, facing);
  q3_damage(g, other,
            {.damage = kCertainDeath,
             .means = gc::kQ3MeansTelefrag,
             .flags = kQ3DamageNoProtection,
             .inflictor = other.s.number,
             .attacker = other.s.number});
}

bool q3_sphere_spares(Q3Game& g, const Q3Ent& target, const Q3Strike& hit) {
  if (!target.is_client || hit.means == gc::kQ3MeansJuiced) return false;
  if (g.client_of(target).invulnerable_until <= g.level.time) return false;
  if (hit.dir && hit.point) ripple(g, target, *hit.dir, *hit.point);
  return true;
}

void q3_sphere_widen(Q3Game& g, Q3Ent& player) {
  gc::Q3PlayerState& ps = g.client_of(player).ps;
  if (!ps.powerups[gc::kQ3PowerInvulnerability] || (ps.move_flags & gc::kQ3MfInvulExpand)) return;
  const sh::Vec3f mins = player.r.mins, maxs = player.r.maxs;
  player.r.mins = {-kSphereWide, -kSphereWide, -kSphereWide};
  player.r.maxs = {kSphereWide, kSphereWide, kSphereWide};
  q3_link(g.space, player);
  bool traps = false;
  for (int32_t n = 0; n < g.level.max_clients && !traps; ++n) {
    const Q3Ent& other = g.ents[n];
    if (&other == &player || !other.in_use || other.health <= 0) continue;
    traps = other.r.absmin.x <= player.r.absmax.x && other.r.absmin.y <= player.r.absmax.y &&
            other.r.absmin.z <= player.r.absmax.z && other.r.absmax.x >= player.r.absmin.x &&
            other.r.absmax.y >= player.r.absmin.y && other.r.absmax.z >= player.r.absmin.z;
  }
  if (!traps) ps.move_flags |= gc::kQ3MfInvulExpand;
  player.r.mins = mins;
  player.r.maxs = maxs;
  q3_link(g.space, player);
}

}  // namespace shooters_edge::server
