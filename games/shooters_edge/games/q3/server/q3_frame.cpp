// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// A MATCH OF QUAKE III ARENA STARTED, STEPPED AND PUT BY, and every entity's behaviour sent on
// to the file that owns it.
//
// - **A start** (`q3_game_start`) clears the match (on a restart the numbered texts stay, so
//   every name keeps its number), seeds the random numbers, takes the first sound's number for
//   the burn of lava, puts the eight corpse slots after the players', reads the map's entities,
//   chains the entities that share a `team` key under the first of each (which also takes a
//   member's target name, so targets reach the chain's head), and tells clients which items the
//   map holds.
// - **A frame** (`q3_game_frame`) runs every entity in use in slot order: an event more than
//   300 ms old is cleared (and an entity that was only its event goes, one hiding after its
//   event is unlinked); then a missile flies, an item falls, a mover moves, a player takes his
//   turn, and anything else thinks when its time has come. Then every player's frame ends, and
//   the match's own rules are looked at: the warm-up, the limits, the teams' notes, the votes.
// - **A think's time is compared as a 32-bit float**, like the rules always did.
// - **The end** (`q3_game_end`) puts each player's session by for the next start.
//
// ge:summary Quake III Arena's rules' start, frame and end; team chains; the behaviour dispatch
// ge:keywords q3 q3-frame game-start game-frame game-end run-think dispatch think touch use die
// ge:keywords find-teams team-chain team-master event-valid free-after-event restart session
// ge:skill shooter classic
// ge:test tests/shooters_edge_q3_game_test.cpp
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <utility>

#include "shooters_edge/games/q3/defs/q3_items.hpp"
#include "shooters_edge/games/q3/server/q3_antilag.hpp"
#include "shooters_edge/games/q3/server/q3_flag_things.hpp"
#include "shooters_edge/games/q3/server/q3_lent_wear.hpp"
#include "shooters_edge/games/q3/server/q3_mod_host.hpp"
#include "shooters_edge/games/q3/server/q3_rules.hpp"

namespace shooters_edge::server {

namespace {

// Entities that share a `team` key become one chain: the first is its master, each later one
// is put right behind the master and marked a member. A member's target name moves to the
// master, so whatever targets the team reaches its head.
void chain_teams(Q3Game& g) {
  const int32_t count = g.level.entity_count;
  const auto loose = [&](int32_t n) {
    const Q3Ent& e = g.ents[n];
    return e.in_use && q3_has(e.team) && !(e.flags & kQ3FlTeamSlave);
  };
  int32_t teams = 0, chained = 0;
  for (int32_t first = 1; first < count; ++first) {
    if (!loose(first)) continue;
    Q3Ent& master = g.ents[first];
    master.team_master = first;
    ++teams, ++chained;
    for (int32_t n = first + 1; n < count; ++n) {
      Q3Ent& member = g.ents[n];
      if (!loose(n) || member.team != master.team) continue;
      ++chained;
      member.team_chain = std::exchange(master.team_chain, n);
      member.team_master = first;
      member.flags |= kQ3FlTeamSlave;
      if (q3_has(member.target_name))
        master.target_name = std::exchange(member.target_name, std::string_view{});
    }
  }
  q3_print(g, std::to_string(teams) + " teams with " + std::to_string(chained) + " entities\n");
}

// A capture game on a map without one of the flags is played anyway: the console is told.
void miss_flags(Q3Game& g) {
  const bool one_flag = g.set.game_type == gc::kQ3GameOneFlag;
  if (g.set.game_type != gc::kQ3GameCaptureTheFlag && !one_flag) return;
  q3_team_flags_start(g);
  const std::string_view flags[] = {"team_CTF_redflag", "team_CTF_blueflag",
                                    one_flag ? "team_CTF_neutralflag" : ""};
  for (const std::string_view flag : flags) {
    if (flag.empty()) continue;
    const int32_t item = gc::q3_find_item(flag, g.set.team_arena);
    if (!item || !g.level.items_registered[item])
      q3_print(g, "The map has no " + std::string(flag) + ": nobody can capture it.\n");
  }
}

// The line the log draws between two matches.

void clear_match(Q3Game& g, bool restart) {
  g.level = {};
  g.lag = {};
  std::ranges::fill(g.ents, Q3Ent{});
  std::ranges::fill(g.clients, Q3Client{});
  if (!restart) std::ranges::fill(g.config, std::string{});
  g.fault.clear();
  g.texts.clear();
  g.spawn_vars.clear();
  g.remaps.clear();
}

// An event everyone has had time to see is cleared. True when the entity went with it.
bool outlive_event(Q3Game& g, Q3Ent& e) {
  if (g.level.time - e.event_time <= gc::kQ3EventValidMs) return false;
  if (std::exchange(e.s.event, 0) && e.is_client) g.client_of(e).ps.external_event = 0;
  if (e.free_after_event) {
    q3_free(g, e);
    return true;
  }
  if (std::exchange(e.unlink_after_event, false)) q3_unlink(g.space, e);
  return false;
}

void run(Q3Game& g, int32_t n) {
  Q3Ent& e = g.ents[n];
  if (outlive_event(g, e) || e.free_after_event) return;
  if (e.never_free && !e.r.linked) return;  // an empty corpse slot
  const int32_t kind = e.s.type;
  if (kind == gc::kQ3KindMissile) return q3_run_missile(g, e);
  if (kind == gc::kQ3KindItem || e.physics_object) return q3_run_item(g, e);
  if (kind == gc::kQ3KindMover) return q3_run_mover(g, e);
  if (n < gc::kQ3MaxClients) return q3_run_client(g, e);
  q3_run_think(g, e);
}

// A number as a console shows it: whole when it is whole.
std::string shown(float v) {
  if (v == static_cast<float>(static_cast<int32_t>(v)))
    return std::to_string(static_cast<int32_t>(v));
  char text[32];
  std::snprintf(text, sizeof text, "%g", static_cast<double>(v));
  return text;
}

// THE SETTINGS EVERYONE IS TOLD OF: the rules a match is played by. One that differs from what
// was last told is printed to all, by the name its server types; a level's first frame only
// takes note, so a new map tells nothing.
void tell_changes(Q3Game& g) {
  const Q3Settings& set = g.set;
  const std::pair<std::string_view, std::string> now[] = {
      {"dmflags", std::to_string(set.dm_flags)},
      {"fraglimit", std::to_string(set.frag_limit)},
      {"timelimit", std::to_string(set.time_limit)},
      {"capturelimit", std::to_string(set.capture_limit)},
      {"g_friendlyFire", set.friendly_fire ? "1" : "0"},
      {"g_warmup", std::to_string(set.warmup)},
      {"g_doWarmup", set.do_warmup ? "1" : "0"},
      {"g_speed", shown(set.speed)},
      {"g_gravity", shown(set.gravity)},
      {"g_knockback", shown(set.knockback)},
      {"g_quadfactor", shown(set.quad_factor)},
      {"g_weaponrespawn", std::to_string(set.weapon_respawn)},
      {"g_weaponTeamRespawn", std::to_string(set.weapon_team_respawn)},
      {"g_forcerespawn", std::to_string(set.force_respawn)},
      {"g_inactivity", std::to_string(set.inactivity)},
  };
  std::vector<std::string>& told = g.level.told_settings;
  const bool first = told.size() != std::size(now);
  if (first) told.resize(std::size(now));
  for (size_t i = 0; i < std::size(now); ++i) {
    if (told[i] == now[i].second) continue;
    if (!first)
      q3_send(
          g, -1,
          "print \"Server: " + std::string(now[i].first) + " changed to " + now[i].second + "\n\"");
    told[i] = now[i].second;
  }
}

// The whole entity table, a line a slot the map has reached: its number, right-aligned to four
// places, and its class (nothing for a free slot).
void list_every_slot(Q3Game& g) {
  for (int32_t n = 0; n < g.level.entity_count; ++n) {
    std::string number = std::to_string(n);
    number.insert(0, number.size() < 4 ? 4 - number.size() : 0, ' ');
    const Q3Ent& e = g.ents[n];
    q3_print(g, number + ": " + (e.in_use ? std::string(e.class_name) : std::string()) + "\n");
  }
}

}  // namespace

void q3_game_start(Q3Game& g, std::string_view entities, const Q3Collide& map, int32_t time,
                   uint32_t seed, bool restart) {
  if (g.module) return q3_mod_start(g, entities, map, time, seed, restart);
  clear_match(g, restart);
  q3_print(g, "------- Game Initialization -------\n");
  q3_print(g, "gamename: baseq3\n");
  q3_print(g, "gamedate: " + g.set.game_date + "\n");
  if (g.set.game_type < 0 || g.set.game_type >= gc::kQ3GameTypeCount) {
    q3_print(
        g, "g_gametype " + std::to_string(g.set.game_type) + " is out of range, defaulting to 0\n");
    g.set.game_type = gc::kQ3GameFreeForAll;
  }
  q3_read_bans(g);
  g.rand.seed = static_cast<int32_t>(seed);
  Q3Level& level = g.level;
  level.time = level.start_time = time;
  q3_log(g, gc::kLogRule);
  q3_log(g, gc::log_begins(g.set.server_info));
  // A single-player match keeps no log, whatever the host does.
  if (!g.set.keeps_log || g.set.game_type == gc::kQ3GameSinglePlayer)
    q3_print(g, "Not logging to disk.\n");
  level.sound_fry = q3_sound_index(g, "sound/player/fry.wav");
  // Sessions kept under another game type mean nothing here.
  level.game_type = g.set.game_type;
  level.new_session = g.session_game_type != g.set.game_type;
  if (level.new_session) q3_print(g, "Gametype changed, clearing session data.\n");
  level.max_clients = g.set.max_clients;
  for (int32_t n = 0; n < level.max_clients; ++n) g.ents[n].is_client = true;
  q3_space_clear(g.space, map);

  q3_init_body_queue(g);
  q3_clear_registered_items(g);
  q3_spawn_entities(g, entities);
  chain_teams(g);
  miss_flags(g);
  q3_save_registered_items(g);
  if (g.set.game_type == gc::kQ3GameSinglePlayer) {
    // What the winners' stand at a single-player match's end needs.
    q3_model_index(g, "models/mapobjects/podium/podium4.md3");
    for (const std::string_view gulp : {"sound/player/gurp1.wav", "sound/player/gurp2.wav"})
      q3_sound_index(g, gulp);
  }
  q3_flag_start(g);
  q3_swap_team_textures(g);
}

void q3_store_sessions(Q3Game& g) {
  g.session_game_type = g.level.game_type;
  for (int32_t n = 0; n < g.level.max_clients; ++n)
    if (g.clients[n].pers.connected == Q3Connected::yes) g.session_store[n] = g.clients[n].sess;
}

void q3_game_end(Q3Game& g) {
  if (g.module) return q3_mod_end(g, g.level.restarted);
  q3_print(g, "==== ShutdownGame ====\n");
  q3_log(g, gc::log_ends());
  q3_log(g, gc::kLogRule);
  q3_store_sessions(g);
}

void q3_game_frame(Q3Game& g, int32_t time) {
  if (g.module) return q3_mod_frame(g, time);
  Q3Level& level = g.level;
  if (level.restarted) return;  // the restart it asked for is on its way
  ++level.frame;
  level.previous_time = std::exchange(level.time, time);
  if (const std::string told = std::exchange(level.world_gravity, {}); !told.empty()) {
    tell_changes(g);  // noted as the server had it, so a map's own gravity is told as a change
    g.set.gravity = static_cast<float>(std::strtod(told.c_str(), nullptr));
  }
  tell_changes(g);

  for (int32_t n = 0; n < level.entity_count; ++n)
    if (g.ents[n].in_use) run(g, n);
  for (int32_t n = 0; n < level.max_clients; ++n)
    if (g.ents[n].in_use) q3_client_end_frame(g, g.ents[n]);

  q3_lent_frame(g);
  q3_flag_frame(g);
  q3_lag_keep(g);

  q3_check_warmup(g);
  q3_check_exit_rules(g);
  q3_team_check_status(g);
  q3_check_votes(g);
  if (std::exchange(g.set.list_entities, false)) list_every_slot(g);
}

namespace {

// A missile's, a hook's or a mine's own think: the weapons' to run.
constexpr bool thrown_by_a_weapon(Q3Think think) {
  constexpr Q3Think kThrown[] = {Q3Think::missile_explode, Q3Think::weapon_hook, Q3Think::mine_arm,
                                 Q3Think::mine_burst, Q3Think::mine_on_player};
  for (const Q3Think t : kThrown)
    if (t == think) return true;
  return false;
}

// A held item's own think: the kamikaze's blast and timer, a portal opening.
constexpr bool left_by_a_held_item(Q3Think think) {
  return think == Q3Think::kamikaze || think == Q3Think::kamikaze_timer ||
         think == Q3Think::portal_open;
}

}  // namespace

void q3_run_think(Q3Game& g, Q3Ent& e) {
  const auto due = static_cast<float>(e.next_think);
  if (due <= 0 || due > static_cast<float>(g.level.time)) return;
  e.next_think = 0;
  if (thrown_by_a_weapon(e.think)) return q3_weapons_think(g, e);
  if (left_by_a_held_item(e.think)) return q3_holdables_think(g, e);
  switch (e.think) {
    case Q3Think::none:
      return q3_fault(g, "an entity of class " + std::string(e.class_name) +
                             " is due to think and has nothing to do: the rules are broken");
    case Q3Think::free:
      return q3_free(g, e);
    case Q3Think::body_sink:
      return q3_think_body_sink(g, e);
    case Q3Think::item_finish:
      return q3_think_item_finish(g, e);
    case Q3Think::item_respawn:
      return q3_think_item_respawn(g, e);
    case Q3Think::mover_return:
    case Q3Think::mover_spawn_trigger:
    case Q3Think::mover_match_team:
    case Q3Think::train_setup:
    case Q3Think::train_next:
    case Q3Think::secret_next:
      return q3_movers_think(g, e);
    case Q3Think::team_return_flag:
      return q3_team_flag_home(g, e);
    case Q3Think::obelisk_regen:
    case Q3Think::obelisk_respawn:
      return q3_obelisk_think(g, e);
    case Q3Think::podium_place:
    case Q3Think::podium_celebrate:
    case Q3Think::podium_rest:
      return q3_podium_think(g, e);
    default:
      return q3_triggers_think(g, e);
  }
}

void q3_touch(Q3Game& g, Q3Ent& self, Q3Ent& other) {
  switch (self.touch) {
    case Q3Touch::none:
      return;
    case Q3Touch::item:
      return q3_touch_item(g, self, other);
    case Q3Touch::tech:
      return q3_tech_touch(g, self, other);
    case Q3Touch::obelisk:
      return q3_obelisk_touch(g, self, other);
    case Q3Touch::mine_trigger:
      return q3_mine_touch(g, self, other);
    case Q3Touch::portal:
      return q3_portal_touch(g, self, other);
    case Q3Touch::multi:
    case Q3Touch::push:
    case Q3Touch::teleport:
    case Q3Touch::hurt:
      return q3_triggers_touch(g, self, other);
    default:
      return q3_movers_touch(g, self, other);
  }
}

void q3_use(Q3Game& g, Q3Ent& self, int32_t activator) {
  const Q3Use how = self.use;
  if (how == Q3Use::none) return;
  if (how == Q3Use::item)
    q3_think_item_respawn(g, self);  // an item the map holds back appears
  else if (how == Q3Use::mover || how == Q3Use::secret_door)
    q3_movers_use(g, self, activator);
  else
    q3_triggers_use(g, self, activator);
}

void q3_die(Q3Game& g, Q3Ent& self, const Q3Kill& how) {
  if (self.die == Q3Die::player) return q3_die_player(g, self, how);
  if (self.die == Q3Die::body) q3_die_body(g, self);
  if (self.die == Q3Die::obelisk) q3_obelisk_die(g, self, how.attacker);
  if (self.die == Q3Die::mine) q3_mine_die(g, self);
  if (self.die == Q3Die::portal) q3_free(g, self);
}

}  // namespace shooters_edge::server
