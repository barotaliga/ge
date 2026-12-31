// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// TEAM ARENA'S WEAPONS IN QUAKE III ARENA'S RULES: the nailgun's spread and the proximity
// launcher's mines (the chaingun is a bullet like the machinegun's, q3_weapons.cpp).
//
// - **The nailgun** throws 15 nails a shot, each along a line thrown round the aim the way a
//   bullet's is (spread 500), at 555 units a second and up to 1800 more, its own. A nail hurts by
//   20 and flies ten seconds at most.
// - **The proximity launcher** throws a mine (aim lifted by 0.2) at 700 that falls. Until it has
//   left its owner's box it passes through him; after, it may stick even to him. It sticks where it
//   lands (an 8-unit box, turned to the surface) and arms two seconds later: from then a shot
//   sets it off (it has 1 health), it ticks, and a player who comes within its blast's radius
//   (150), whom its blast could reach and who is not on its owner's side in a team game, sets it
//   off: half a second later it bursts (blast 100). Left alone it bursts by itself after
//   `g_proxMineTimeout` ms. Unarmed in the air it bursts after three seconds.
// - **On a mover**: a mine stuck on a door, a lift or a train rides with it (its watched room
//   too) and goes off where the move leaves it no room; any other mine a mover closes on goes off
//   the same way.
// - **A mine that hits a living player** sticks to him unseen and ticks; ten seconds later it
//   bursts on him. A second one on a ticking player adds its blast to the first and widens its
//   radius by half. A player who dies with one on him takes it with him unburst.
// - **A mine's blast** never hurts its owner nor anyone on its owner's side (it still pushes).
//
// ge:summary Team Arena's weapons: the nailgun's spread of nails and the proximity mines
// ge:keywords q3 team-arena nailgun nails prox-launcher proximity-mine mine stick arm ticking
// ge:keywords mine-trigger g_proxminetimeout chaingun
// ge:skill shooter classic
// ge:test tests/shooters_edge_q3_game_test.cpp
#include <algorithm>

#include "shooters_edge/games/q3/defs/q3_arms.hpp"
#include "shooters_edge/games/q3/defs/q3_move.hpp"
#include "shooters_edge/games/q3/defs/q3_player_entity.hpp"
#include "shooters_edge/games/q3/server/q3_rules.hpp"

namespace shooters_edge::server {

namespace {

constexpr std::string_view kTick = "sound/weapons/proxmine/wstbtick.wav";
constexpr float kMineFaceOff = 0.125f, kMineRoom = 2;  // the room a stuck mine needs off its face

// The mine's room to watch, and the mine itself, gone.
void drop_trigger(Q3Game& g, Q3Ent& mine) {
  if (mine.activator >= 0) q3_free(g, g.ents[mine.activator]);
  mine.activator = -1;
}

void arm(Q3Game& g, Q3Ent& mine) {
  mine.think = Q3Think::mine_burst;
  mine.next_think = g.level.time + g.set.prox_mine_timeout;
  mine.take_damage = true;
  mine.health = 1;
  mine.die = Q3Die::mine;
  mine.s.loop_sound = q3_sound_index(g, kTick);
  Q3Ent& watch = q3_spawn(g);
  watch.class_name = "proxmine_trigger";
  const auto r = static_cast<float>(mine.splash_radius);
  watch.r.mins = {-r, -r, -r};
  watch.r.maxs = {r, r, r};
  q3_set_origin(watch, gc::q3_vec(mine.s.pos.base));
  watch.parent = q3_num(g, mine);
  watch.r.contents = gc::kQ3Trigger;
  watch.touch = Q3Touch::mine_trigger;
  q3_link(g.space, watch);
  mine.activator = q3_num(g, watch);
}

// A mine stuck on a player bursts on him.
// A mine stuck on a player in the invulnerability sphere goes off sooner, and takes this much.
constexpr int32_t kOnSphereMs = 2000, kJuicedHarm = 1000;

bool in_sphere(const Q3Game& g, const Q3Ent& player) {
  return player.is_client && g.client_of(player).invulnerable_until > g.level.time;
}

void burst_on_player(Q3Game& g, Q3Ent& mine) {
  Q3Ent& player = g.ents[mine.enemy];
  if (player.is_client) g.client_of(player).ps.entity_flags &= ~gc::kQ3EfTicking;
  player.activator = -1;
  // In the invulnerability sphere it bursts the sphere: him with it, and nobody else.
  if (in_sphere(g, player)) {
    Q3Client& c = g.client_of(player);
    const sh::Vec3f at = gc::q3_vec(mine.s.pos.base);
    sh::Vec3f no_way{};
    q3_damage(g, player,
              {.damage = kJuicedHarm,
               .means = gc::kQ3MeansJuiced,
               .flags = kQ3DamageNoKnockback,
               .inflictor = mine.parent,
               .attacker = mine.parent,
               .dir = &no_way,
               .point = &at});
    c.invulnerable_until = 0;
    q3_temp_entity(g, gc::q3_vec(c.ps.origin), gc::kQ3EvJuiced);
    return q3_free(g, mine);
  }
  q3_set_origin(mine, gc::q3_vec(player.s.pos.base));
  mine.r.sv_flags &= ~kQ3SvNoClient;  // the blast is seen
  mine.splash_means = gc::kQ3MeansProximityMine;
  q3_missile_time_out(g, mine);
}

void stick_on_player(Q3Game& g, Q3Ent& mine, Q3Ent& player) {
  if (mine.s.flags & gc::kQ3EfNoDraw) return;
  q3_add_event(g, mine, gc::kQ3EvProximityMineStick, 0);
  if ((player.s.flags & gc::kQ3EfTicking) && player.activator >= 0) {
    // One already ticks on him: it grows.
    Q3Ent& first = g.ents[player.activator];
    first.splash_damage += mine.splash_damage;
    first.splash_radius =
        static_cast<int32_t>(static_cast<float>(first.splash_radius) * gc::kQ3MineChainGrowth);
    mine.think = Q3Think::free;
    mine.next_think = g.level.time;
    return;
  }
  g.client_of(player).ps.entity_flags |= gc::kQ3EfTicking;
  player.activator = q3_num(g, mine);
  mine.s.flags |= gc::kQ3EfNoDraw;
  mine.r.sv_flags |= kQ3SvNoClient;
  mine.s.pos.kind = gc::kQ3TrLinear;
  gc::q3_put(mine.s.pos.delta, {});
  mine.enemy = q3_num(g, player);
  mine.think = Q3Think::mine_on_player;
  mine.next_think = g.level.time + (in_sphere(g, player) ? kOnSphereMs : gc::kQ3MineOnPlayerMs);
}

}  // namespace

void q3_fire_nails(Q3Game& g, Q3Ent& by, sh::Vec3f muzzle, const sh::ViewAxes& aim, float harm) {
  const gc::Q3Missile row = gc::q3_missile(gc::kQ3Nailgun);
  for (int n = 0; n < gc::kQ3NailCount; ++n) {
    const sh::Vec3f end = gc::q3_bullet_end(muzzle, aim, gc::kQ3NailSpread, g.rand);
    sh::Vec3f way = end - muzzle;
    sh::normalize(way);
    const float speed = gc::kQ3NailSpeedLeast + q3_random(g) * gc::kQ3NailSpeedMore;
    gc::Q3Trajectory path{};
    path.kind = gc::kQ3TrLinear;
    path.time = g.level.time;
    gc::q3_put(path.base, muzzle);
    gc::q3_put(path.delta, gc::q3_whole(way * speed));
    Q3Ent& nail = q3_launch_on(g, by, gc::kQ3Nailgun, path, row);
    nail.damage = static_cast<int32_t>(static_cast<float>(nail.damage) * harm);
  }
}

void q3_fire_mine(Q3Game& g, Q3Ent& by, sh::Vec3f muzzle, sh::Vec3f aim, float harm) {
  aim.z += gc::kQ3MineLoft;
  sh::normalize(aim);
  Q3Ent& mine = q3_launch_on(g, by, gc::kQ3ProxLauncher,
                             gc::q3_throw(gc::kQ3ProxLauncher, muzzle, aim, g.level.time),
                             gc::q3_missile(gc::kQ3ProxLauncher));
  mine.splash_damage = static_cast<int32_t>(static_cast<float>(mine.splash_damage) * harm);
  mine.count = 0;  // 1 once it has left its owner's box
  mine.s.generic1 = by.is_client ? g.client_of(by).sess.team : gc::kQ3TeamFree;
}

void q3_mine_land(Q3Game& g, Q3Ent& mine, const gc::Q3Trace& hit, Q3Ent& other) {
  if (mine.s.pos.kind != gc::kQ3TrGravity) return;  // stuck already
  if (other.s.type == gc::kQ3KindPlayer && other.health > 0) return stick_on_player(g, mine, other);
  q3_set_origin(mine, gc::q3_snap_towards(hit.end, gc::q3_vec(mine.s.pos.base)));
  q3_add_event(g, mine, gc::kQ3EvProximityMineStick, hit.surface_flags);
  mine.think = Q3Think::mine_arm;
  mine.next_think = g.level.time + gc::kQ3MineArmMs;
  const sh::Vec3f facing = gc::q3_to_angles(hit.normal);
  mine.s.angles[0] = facing.x + 90;
  mine.s.angles[1] = facing.y;
  mine.s.angles[2] = facing.z;
  mine.enemy = hit.entity;  // what it is stuck to
  mine.die = Q3Die::mine;
  mine.move_dir = hit.normal;
  mine.r.mins = {-gc::kQ3MineBox, -gc::kQ3MineBox, -gc::kQ3MineBox};
  mine.r.maxs = {gc::kQ3MineBox, gc::kQ3MineBox, gc::kQ3MineBox};
  q3_link(g.space, mine);
}

int32_t q3_missile_pass(const Q3Ent& m) {
  if (m.target_ent >= 0) return m.target_ent;  // the one whose sphere it glanced off
  const bool loose_mine = m.s.weapon == gc::kQ3ProxLauncher && m.count;
  return loose_mine ? gc::kQ3EntityNone : m.r.owner;
}

void q3_mine_left_owner(Q3Game& g, Q3Ent& mine) {
  if (mine.s.weapon != gc::kQ3ProxLauncher || mine.count) return;
  const gc::Q3Trace here = q3_trace(g.space, g.ents, mine.r.origin, mine.r.mins, mine.r.maxs,
                                    mine.r.origin, gc::kQ3EntityNone, mine.clip_mask);
  if (!here.start_solid || here.entity != mine.r.owner) mine.count = 1;
}

void q3_mine_think(Q3Game& g, Q3Ent& mine) {
  switch (mine.think) {
    case Q3Think::mine_arm:
      return arm(g, mine);
    case Q3Think::mine_on_player:
      return burst_on_player(g, mine);
    default:
      drop_trigger(g, mine);
      return q3_missile_time_out(g, mine);
  }
}

namespace {

// Room for a stuck mine where it is: nothing solid from just off its face to two units out.
bool has_room(Q3Game& g, const Q3Ent& mine) {
  const sh::Vec3f at = gc::q3_vec(mine.s.pos.base);
  const gc::Q3Trace t =
      q3_trace(g.space, g.ents, sh::mad(at, kMineFaceOff, mine.move_dir), {}, {},
               sh::mad(at, kMineRoom, mine.move_dir), mine.s.number, gc::kQ3MaskSolid);
  return !t.start_solid && t.fraction >= 1;
}

}  // namespace

bool q3_mine_meets_mover(Q3Game& g, Q3Ent& mine, const Q3Ent& pusher, sh::Vec3f shift) {
  if (mine.s.type != gc::kQ3KindMissile || mine.s.weapon != gc::kQ3ProxLauncher) return false;
  if (mine.think == Q3Think::mine_on_player) return true;  // its player carries it
  if (mine.enemy == pusher.s.number) {  // stuck on this mover: it rides along, its watch too
    const sh::Vec3f was = gc::q3_vec(mine.s.pos.base);
    gc::q3_put(mine.s.pos.base, was + shift);
    if (has_room(g, mine)) {
      mine.r.origin = gc::q3_vec(mine.s.pos.base);
      q3_link(g.space, mine);
      if (mine.activator >= 0) {
        Q3Ent& watch = g.ents[mine.activator];
        q3_set_origin(watch, watch.r.origin + shift);
        q3_link(g.space, watch);
      }
      return true;
    }
  } else if (has_room(g, mine)) {
    return true;
  }
  // Crushed, or torn off: it goes off where it is.
  mine.s.loop_sound = 0;
  q3_add_event(g, mine, gc::kQ3EvProximityMineTrigger, 0);
  drop_trigger(g, mine);
  q3_missile_time_out(g, mine);
  return true;
}

void q3_mine_die(Q3Game& g, Q3Ent& mine) {
  mine.think = Q3Think::mine_burst;
  mine.next_think = g.level.time + 1;
}

void q3_mine_touch(Q3Game& g, Q3Ent& watch, Q3Ent& other) {
  if (!other.is_client || watch.parent < 0) return;
  Q3Ent& mine = g.ents[watch.parent];
  // The room is a box; the mine watches a ball.
  const sh::Vec3f off = gc::q3_vec(watch.s.pos.base) - gc::q3_vec(other.s.pos.base);
  if (sh::length(off) > static_cast<float>(mine.splash_radius)) return;
  if (g.set.game_type >= gc::kQ3GameTeam && mine.s.generic1 == g.client_of(other).sess.team) return;
  if (!q3_can_damage(g, other, gc::q3_vec(watch.s.pos.base), sh::kQ3Hits)) return;
  mine.s.loop_sound = 0;
  q3_add_event(g, mine, gc::kQ3EvProximityMineTrigger, 0);
  mine.next_think = g.level.time + gc::kQ3MineFuseMs;
  mine.activator = -1;
  q3_free(g, watch);
}

void q3_mine_dies_with(Q3Game& g, Q3Ent& player) {
  Q3Client& c = g.client_of(player);
  if (!(c.ps.entity_flags & gc::kQ3EfTicking) || player.activator < 0) return;
  c.ps.entity_flags &= ~gc::kQ3EfTicking;
  Q3Ent& mine = g.ents[player.activator];
  mine.think = Q3Think::free;
  mine.next_think = g.level.time;
  player.activator = -1;
}

bool q3_mine_spares(const Q3Game& g, const Q3Ent& target, const Q3Strike& hit) {
  if (hit.means != gc::kQ3MeansProximityMine || !target.is_client) return false;
  if (hit.attacker == target.s.number) return true;
  if (hit.inflictor < 0) return false;
  const int32_t owner = g.ents[hit.inflictor].parent;
  return owner >= 0 && q3_same_team(g, target, g.ents[owner]);
}

}  // namespace shooters_edge::server
