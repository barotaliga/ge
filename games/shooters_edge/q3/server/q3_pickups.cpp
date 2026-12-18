// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// QUAKE III ARENA'S ITEMS IN THE WORLD: put on the floor, picked up, back after their time,
// thrown by a dying player.
//
// - **A map's item** settles two frames after the map starts: dropped onto what is under it
//   (unless the map hangs it in the air), hidden when it waits for a trigger or shares its place
//   with a team of items, a power hidden for its first 30 to 60 seconds.
// - **A touch** by a living player who may take it (shooters_edge/q3/defs/q3_body.hpp) gives it,
// tells
//   everyone (a power's pickup is heard by all; an enemy within 192 units looking at it is told
//   he was denied), uses the item's targets, and hides it until its time is up: the kind's, the
//   map's `wait`, thrown about by `random`. A dropped one is gone for good.
// - **Coming back**, one of a team of items is drawn to appear; a power's return is heard by all.
// - **A thrown item** flies on a gravity trajectory, bounces at half speed off what it hits,
//   rests once it lands slowly on a floor, and is removed after 30 seconds, or at once where
//   nothing may be dropped.
//
// ge:summary Quake III Arena's rules: items spawned, touched, respawned, dropped and bounced
// ge:keywords q3 q3-pickups item-spawn finish-spawning touch-item pickup respawn-item
// ge:keywords denied-reward drop-item launch-item bounce-item run-item registered-items
// ge:keywords item-team global-pickup nodrop
// ge:skill shooter classic
// ge:test tests/shooters_edge_q3_game_test.cpp
#include <algorithm>
#include <span>
#include <string_view>

#include "shooters_edge/q3/defs/q3_body.hpp"
#include "shooters_edge/q3/defs/q3_items.hpp"
#include "shooters_edge/q3/defs/q3_move.hpp"
#include "shooters_edge/q3/server/q3_rules.hpp"

namespace shooters_edge::server {

namespace {

constexpr float kItemRadius = 15;

// Team Arena's table holds every base row at its own number, so a row is read from it alone.
const gc::Q3Item& row(const Q3Ent& e) { return gc::q3_items(true)[static_cast<size_t>(e.item)]; }

// A power picked up: a rival who was after it (close, looking its way, nothing in between) is
// told he was denied.
void deny_others(Q3Game& g, const Q3Ent& item, const Q3Client& taker) {
  constexpr float kWithin = 192, kFacing = 0.4f;
  const sh::Vec3f prize = gc::q3_vec(item.s.pos.base);
  const auto was_after_it = [&](const gc::Q3PlayerState& ps) {
    const sh::Vec3f eye = gc::q3_vec(ps.origin);
    sh::Vec3f toward = prize - eye;
    if (sh::normalize(toward) > kWithin) return false;
    if (sh::dot(toward, gc::q3_view_axes(ps.view_angles).forward) < kFacing) return false;
    const gc::Q3Trace sight =
        q3_trace(g.space, g.ents, eye, {}, {}, prize, gc::kQ3EntityNone, gc::kQ3Solid);
    return sight.fraction == 1.0f;
  };
  const bool sides = g.set.game_type >= gc::kQ3GameTeam;
  for (Q3Client& c : std::span(g.clients, static_cast<size_t>(g.level.max_clients))) {
    const bool rival = &c != &taker && c.pers.connected != Q3Connected::no &&
                       c.ps.stats[gc::kQ3StatHealth] > 0 &&
                       !(sides && c.sess.team == taker.sess.team);
    if (rival && was_after_it(c.ps))
      c.ps.persistant[gc::kQ3PersPlayerEvents] ^= kQ3PlayerEventDenied;
  }
}

void hide(Q3Ent& e) {
  e.r.sv_flags |= kQ3SvNoClient;
  e.s.flags |= gc::kQ3EfNoDraw;
  e.r.contents = 0;
}

// A thrown item meets something: it bounces, or rests when it lands slowly on a floor.
void bounce(Q3Game& g, Q3Ent& e, gc::Q3Trace& trace) {
  const int32_t hit_ms = gc::q3_hit_ms(g.level.previous_time, g.level.time, trace.fraction);
  const sh::Vec3f velocity = gc::q3_rate_at(e.s.pos, hit_ms);
  const float along = sh::dot(velocity, trace.normal);
  const sh::Vec3f away = sh::mad(velocity, -2 * along, trace.normal) * e.physics_bounce;
  gc::q3_put(e.s.pos.delta, away);
  if (trace.normal.z > 0 && away.z < 40) {
    trace.end.z += 1.0f;
    q3_set_origin(e, gc::q3_whole(trace.end));
    e.s.ground_entity = trace.entity;
    return;
  }
  e.r.origin = e.r.origin + trace.normal;
  gc::q3_put(e.s.pos.base, e.r.origin);
  e.s.pos.time = g.level.time;
}

int32_t launch(Q3Game& g, int32_t item, sh::Vec3f origin, sh::Vec3f velocity) {
  Q3Ent& e = q3_spawn(g);
  const gc::Q3Item& def = gc::q3_items(true)[static_cast<size_t>(item)];
  e.s.type = gc::kQ3KindItem;
  e.s.model = item;
  e.s.model2 = 1;  // tells a predicting client it was dropped
  e.class_name = def.class_name;
  e.item = item;
  e.r.mins = {-kItemRadius, -kItemRadius, -kItemRadius};
  e.r.maxs = {kItemRadius, kItemRadius, kItemRadius};
  e.r.contents = gc::kQ3Trigger;
  e.touch = Q3Touch::item;
  q3_set_origin(e, origin);
  e.s.pos.kind = gc::kQ3TrGravity;
  e.s.pos.time = g.level.time;
  gc::q3_put(e.s.pos.delta, velocity);
  e.s.flags |= gc::kQ3EfBounceHalf;
  e.next_think = g.level.time + 30000;
  const bool flags =
      g.set.game_type == gc::kQ3GameCaptureTheFlag || g.set.game_type == gc::kQ3GameOneFlag;
  if (flags && def.kind == gc::kQ3ItemTeam) {
    // A flag goes home after its time, and says it lies here.
    e.think = Q3Think::team_return_flag;
    q3_team_dropped_flag(g, e);
  } else {
    e.think = Q3Think::free;
  }
  e.flags = kQ3FlDroppedItem;
  q3_link(g.space, e);
  return q3_num(g, e);
}

// The pickup itself: the seconds until the item is back (0: it was not taken). A power is never
// predicted by the taker's client.
int32_t taken(Q3Game& g, Q3Ent& e, Q3Ent& other, bool& predicted) {
  const gc::Q3ItemKind kind = row(e).kind;
  switch (kind) {
    case gc::kQ3ItemTeam:
      return q3_team_pickup(g, e, other);
    case gc::kQ3ItemWeapon:
    case gc::kQ3ItemAmmo:
    case gc::kQ3ItemArmor:
    case gc::kQ3ItemHealth:
    case gc::kQ3ItemPowerup:
    case gc::kQ3ItemHoldable:
      break;
    case gc::kQ3ItemPersistantPowerup:
      return q3_take_persistent(g, e, other);
    default:
      return 0;
  }
  Q3Client& c = g.client_of(other);
  gc::Q3Pickup how;
  how.now_ms = g.level.time;
  how.game_type = g.set.game_type;
  how.weapon_team_return = g.set.weapon_team_respawn;
  how.weapon_return = g.set.weapon_respawn;
  how.dropped = (e.flags & kQ3FlDroppedItem) != 0;
  how.count = e.count;
  how.worn = g.set.worn_items;
  const int32_t back = gc::q3_pick_up(c.ps, other.health, e.item, how);
  if (kind == gc::kQ3ItemPowerup) {
    deny_others(g, e, c);
    predicted = false;
  }
  if (kind == gc::kQ3ItemHoldable && row(e).tag == gc::kQ3HoldKamikaze)
    c.ps.entity_flags |= gc::kQ3EfKamikaze;
  return back;
}

// A taken item out of sight: for good (the map's wait of -1), until its think brings it back
// after `seconds` (the map's wait and random instead when set), or until something else does
// (no seconds). A dropped one is gone once its event was sent.
void put_away(Q3Game& g, Q3Ent& e, int32_t seconds) {
  const bool for_good = e.wait == -1;
  if (!for_good) {
    if (e.wait != 0) seconds = static_cast<int32_t>(e.wait);
    if (e.random != 0) {
      const float varied = static_cast<float>(seconds) + q3_crandom(g) * e.random;
      seconds = std::max(static_cast<int32_t>(varied), 1);
    }
    if (e.flags & kQ3FlDroppedItem) e.free_after_event = true;
  }
  hide(e);
  if (for_good) {
    e.unlink_after_event = true;
    return;
  }
  const bool returns = seconds > 0;
  e.think = returns ? Q3Think::item_respawn : Q3Think::none;
  e.next_think = returns ? g.level.time + seconds * 1000 : 0;
  q3_link(g.space, e);
}

}  // namespace

void q3_register_item(Q3Game& g, int32_t item) {
  if (item > 0 && item < kQ3MaxItems) g.level.items_registered[item] = true;
}

void q3_clear_registered_items(Q3Game& g) {
  for (bool& on : g.level.items_registered) on = false;
  // What everybody spawns with.
  q3_register_item(g, gc::q3_find_item(gc::kQ3ItemWeapon, gc::kQ3Machinegun));
  q3_register_item(g, gc::q3_find_item(gc::kQ3ItemWeapon, gc::kQ3Gauntlet));
  // The harvest's cubes are never on the map, and always met.
  if (g.set.game_type == gc::kQ3GameHarvester && g.set.team_arena)
    for (const std::string_view cube : {"item_redcube", "item_bluecube"})
      q3_register_item(g, gc::q3_find_item(cube, true));
}

void q3_save_registered_items(Q3Game& g) {
  const size_t count = gc::q3_items(g.set.team_arena).size();
  std::string text(count, '0');
  int32_t kinds = 0;
  for (size_t i = 0; i < count; ++i)
    if (g.level.items_registered[i]) {
      text[i] = '1';
      ++kinds;
    }
  q3_print(g, std::to_string(kinds) + " items registered\n");
  q3_set_config(g, kQ3CsItems, std::move(text));
}

void q3_spawn_item(Q3Game& g, Q3Ent& e, int32_t item) {
  q3_spawn_float(g, "random", "0", e.random);
  q3_spawn_float(g, "wait", "0", e.wait);
  q3_register_item(g, item);
  const gc::Q3Item& def = gc::q3_items(true)[static_cast<size_t>(item)];
  for (const std::string& off : g.set.disabled_items)
    if (off == def.class_name) return;
  e.item = item;
  // It settles later: what it lies on may not have spawned yet.
  e.next_think = g.level.time + kQ3FrameMs * 2;
  e.think = Q3Think::item_finish;
  e.physics_bounce = 0.5f;
  if (def.kind == gc::kQ3ItemPowerup) {
    q3_sound_index(g, "sound/items/poweruprespawn.wav");
    q3_spawn_float(g, "noglobalsound", "0", e.speed);
  }
  if (def.kind == gc::kQ3ItemPersistantPowerup) e.s.generic1 = e.spawn_flags;  // whose side's
}

void q3_think_item_finish(Q3Game& g, Q3Ent& e) {
  e.r.mins = {-kItemRadius, -kItemRadius, -kItemRadius};
  e.r.maxs = {kItemRadius, kItemRadius, kItemRadius};
  e.s.type = gc::kQ3KindItem;
  e.s.model = e.item;
  e.s.model2 = 0;
  e.r.contents = gc::kQ3Trigger;
  e.touch = Q3Touch::item;
  e.use = Q3Use::item;

  const sh::Vec3f origin = gc::q3_vec(e.s.origin);
  if (e.spawn_flags & 1) {
    q3_set_origin(e, origin);  // hung in the air
  } else {
    const gc::Q3Trace tr =
        q3_trace(g.space, g.ents, origin, e.r.mins, e.r.maxs, {origin.x, origin.y, origin.z - 4096},
                 e.s.number, gc::kQ3MaskSolid);
    if (tr.start_solid) {
      q3_print(g, "The map's " + std::string(e.class_name) + " starts inside a wall.\n");
      q3_free(g, e);
      return;
    }
    e.s.ground_entity = tr.entity;
    q3_set_origin(e, tr.end);
  }

  // One of a team, or one a trigger brings: hidden until then.
  if ((e.flags & kQ3FlTeamSlave) || q3_has(e.target_name)) {
    e.s.flags |= gc::kQ3EfNoDraw;
    e.r.contents = 0;
    return;
  }
  if (row(e).kind == gc::kQ3ItemPowerup) {
    const float seconds = static_cast<float>(gc::kQ3PowerFirstSeconds) +
                          q3_crandom(g) * static_cast<float>(gc::kQ3PowerFirstSpread);
    e.s.flags |= gc::kQ3EfNoDraw;
    e.r.contents = 0;
    e.next_think = static_cast<int32_t>(static_cast<float>(g.level.time) + seconds * 1000.0f);
    e.think = Q3Think::item_respawn;
    return;
  }
  q3_link(g.space, e);
}

void q3_think_item_respawn(Q3Game& g, Q3Ent& first) {
  Q3Ent* e = &first;
  // Of a team of items one is drawn to appear.
  if (q3_has(first.team)) {
    if (first.team_master < 0) {
      if (g.fault.empty())
        g.fault = "an item of the team '" + std::string(first.team) + "' has no team master";
      return;
    }
    int32_t count = 0;
    for (int32_t at = first.team_master; at >= 0; at = g.ents[at].team_chain) ++count;
    int32_t at = first.team_master;
    for (int32_t pick = g.rand.next() % count; pick > 0; --pick) at = g.ents[at].team_chain;
    e = &g.ents[at];
  }
  e->r.contents = gc::kQ3Trigger;
  e->s.flags &= ~gc::kQ3EfNoDraw;
  e->r.sv_flags &= ~kQ3SvNoClient;
  q3_link(g.space, *e);

  // A power, and the kamikaze, are heard by everyone coming back, unless the map says only
  // nearby.
  const gc::Q3Item& back = row(*e);
  const bool kamikaze = back.kind == gc::kQ3ItemHoldable && back.tag == gc::kQ3HoldKamikaze;
  if (back.kind == gc::kQ3ItemPowerup || kamikaze) {
    const sh::Vec3f at = gc::q3_vec(e->s.pos.base);
    const bool local = e->speed != 0;
    Q3Ent& te = q3_temp_entity(g, at, local ? gc::kQ3EvGeneralSound : gc::kQ3EvGlobalSound);
    te.s.event_parm = q3_sound_index(
        g, kamikaze ? "sound/items/kamikazerespawn.wav" : "sound/items/poweruprespawn.wav");
    te.r.sv_flags |= kQ3SvBroadcast;
  }
  q3_add_event(g, *e, gc::kQ3EvItemRespawn, 0);
  e->next_think = 0;
}

void q3_touch_item(Q3Game& g, Q3Ent& e, Q3Ent& other) {
  if (!other.is_client || other.health < 1) return;
  Q3Client& c = g.client_of(other);
  const gc::Q3WornItems* worn = g.set.worn_items;
  if (!gc::q3_can_grab(g.set.game_type, e.s.model, e.s.model2 != 0, c.ps, e.s.generic1, worn))
    return;
  q3_log(g, "Item: " + std::to_string(other.s.number) + " " + std::string(e.class_name));
  bool predicted = c.pers.predict_item_pickup;
  const int32_t back = taken(g, e, other, predicted);
  if (!back) return;

  const int32_t model = e.s.model;
  if (predicted)
    q3_add_predictable_event(g, other, gc::kQ3EvItemPickup, model);
  else
    q3_add_event(g, other, gc::kQ3EvItemPickup, model);
  // A power or a flag taken is news for everyone (for the taker alone when the map says so).
  if (const auto kind = row(e).kind; kind == gc::kQ3ItemPowerup || kind == gc::kQ3ItemTeam) {
    Q3Ent& news = q3_temp_entity(g, gc::q3_vec(e.s.pos.base), gc::kQ3EvGlobalItemPickup);
    news.s.event_parm = model;
    if (e.speed != 0)
      q3_only_for(news, other.s.number);
    else
      news.r.sv_flags |= kQ3SvBroadcast;
  }
  q3_use_targets(g, e, q3_num(g, other));
  put_away(g, e, back);
}

Q3Ent& q3_throw_power(Q3Game& g, Q3Ent& from, int32_t item, int32_t power, float angle) {
  Q3Ent& lying = g.ents[q3_drop_item(g, from, item, angle)];
  const int32_t left_ms = g.client_of(from).ps.powerups[power] - g.level.time;
  lying.count = std::max(left_ms / 1000, 1);
  return lying;
}

int32_t q3_drop_item(Q3Game& g, Q3Ent& from, int32_t item, float angle) {
  float angles[3] = {0, from.s.apos.base[1] + angle, from.s.apos.base[2]};
  sh::Vec3f velocity = gc::q3_view_axes(angles).forward * 150.0f;
  velocity.z += 200.0f + q3_crandom(g) * 50.0f;
  return launch(g, item, gc::q3_vec(from.s.pos.base), velocity);
}

int32_t q3_launch_item(Q3Game& g, int32_t item, sh::Vec3f origin, sh::Vec3f velocity) {
  return launch(g, item, origin, velocity);
}

void q3_run_item(Q3Game& g, Q3Ent& e) {
  // What it lay on moved away under it: it falls.
  if (e.s.ground_entity == -1 && e.s.pos.kind != gc::kQ3TrGravity) {
    e.s.pos.kind = gc::kQ3TrGravity;
    e.s.pos.time = g.level.time;
  }
  if (e.s.pos.kind == gc::kQ3TrStationary) {
    q3_run_think(g, e);
    return;
  }
  const sh::Vec3f to = gc::q3_at(e.s.pos, g.level.time);
  const int32_t mask = e.clip_mask ? e.clip_mask : gc::kQ3MaskPlayerSolid & ~gc::kQ3Body;
  gc::Q3Trace tr = q3_trace(g.space, g.ents, e.r.origin, e.r.mins, e.r.maxs, to, e.r.owner, mask);
  e.r.origin = tr.end;
  if (tr.start_solid) tr.fraction = 0;
  q3_link(g.space, e);
  q3_run_think(g, e);
  if (tr.fraction == 1) return;

  const auto contents = static_cast<uint32_t>(q3_point_contents(g.space, g.ents, e.r.origin, -1));
  if (contents & gc::kQ3NoDrop) {
    if (e.item && row(e).kind == gc::kQ3ItemTeam)
      q3_team_free_entity(g, e);
    else
      q3_free(g, e);
    return;
  }
  bounce(g, e, tr);
}

}  // namespace shooters_edge::server
