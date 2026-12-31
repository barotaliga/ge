// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// A MAP'S ENTITIES READ INTO QUAKE III ARENA'S RULES. The map's entity text is blocks of
// `"key" "value"` pairs in braces. The first is the world's (its music, its message, its
// gravity); each one after takes a slot, has the keys every entity knows written into it, is
// dropped when the map keeps it out of this game type, and is then handed to what its class
// makes of it (an item by the item table, anything else by the class table below). A class
// nobody knows frees the slot again.
//
// - **The keys of the entity being read stay readable** by its class (`q3_spawn_text` and its
//   float and int forms), by name without regard to case; the last entity's stay after the map
//   is read.
// - **A text value's `\n` is a line break**; any other escaped byte is dropped for a backslash.
// - **Numbers are read by the game's own rules** (gen3/text.hpp): `origin` and `angles` three out
//   of one text, `angle` as a yaw alone.
//
// ge:summary Quake III Arena's map entities read: the token rules, the keys, the class table
// ge:keywords q3 q3-spawn entity-text spawn-vars worldspawn class-table spawn-fields notfree
// ge:keywords notteam notsingle gametype-filter angle-hack new-string entity-token
// ge:skill shooter classic
// ge:test tests/shooters_edge_q3_game_test.cpp
#include <cstdlib>

#include "gen3/spawn_text.hpp"
#include "gen3/text.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"
#include "shooters_edge/games/q3/server/q3_rules.hpp"

namespace shooters_edge::server {

namespace {

void fault(Q3Game& g, std::string text) {
  if (g.fault.empty()) g.fault = "the map's entity text is damaged: " + std::move(text);
}

// One block's keys and values into `g.spawn_vars` (the kit's reader): false at the text's end
// or on damage, which is noted.
bool read_vars(Q3Game& g, ge::gen3::SpawnCursor& c) {
  std::string why;
  const ge::gen3::SpawnBlock b = ge::gen3::read_spawn_block(c, g.spawn_vars, why);
  if (b == ge::gen3::SpawnBlock::damaged) fault(g, std::move(why));
  return b == ge::gen3::SpawnBlock::read;
}

// A map's text value kept for the match, `\n` a line break.
std::string_view keep_value(Q3Game& g, std::string_view value) {
  return q3_keep(g, ge::gen3::spawn_value(value));
}

using Field = ge::gen3::SpawnField<Q3Ent, Q3Game>;

// A corner of a volume its keys give as a box.
sh::Vec3f volume_corner(std::string_view v) {
  float at[3] = {0, 0, 0};
  ge::gen3::scan_floats(v, at);
  return {at[0], at[1], at[2]};
}

// The keys every entity knows, written into it before its class reads the rest.
constexpr Field kFields[] = {
    {"classname", [](Q3Game& g, Q3Ent& e, std::string_view v) { e.class_name = keep_value(g, v); }},
    {"origin", [](Q3Game&, Q3Ent& e, std::string_view v) { ge::gen3::scan_floats(v, e.s.origin); }},
    {"model", [](Q3Game& g, Q3Ent& e, std::string_view v) { e.model = keep_value(g, v); }},
    {"model2", [](Q3Game& g, Q3Ent& e, std::string_view v) { e.model2 = keep_value(g, v); }},
    {"spawnflags",
     [](Q3Game&, Q3Ent& e, std::string_view v) { e.spawn_flags = ge::gen3::read_int(v); }},
    {"speed", [](Q3Game&, Q3Ent& e, std::string_view v) { e.speed = ge::gen3::read_float(v); }},
    {"target", [](Q3Game& g, Q3Ent& e, std::string_view v) { e.target = keep_value(g, v); }},
    {"targetname",
     [](Q3Game& g, Q3Ent& e, std::string_view v) { e.target_name = keep_value(g, v); }},
    {"message", [](Q3Game& g, Q3Ent& e, std::string_view v) { e.message = keep_value(g, v); }},
    {"team", [](Q3Game& g, Q3Ent& e, std::string_view v) { e.team = keep_value(g, v); }},
    {"wait", [](Q3Game&, Q3Ent& e, std::string_view v) { e.wait = ge::gen3::read_float(v); }},
    {"random", [](Q3Game&, Q3Ent& e, std::string_view v) { e.random = ge::gen3::read_float(v); }},
    {"count", [](Q3Game&, Q3Ent& e, std::string_view v) { e.count = ge::gen3::read_int(v); }},
    {"health", [](Q3Game&, Q3Ent& e, std::string_view v) { e.health = ge::gen3::read_int(v); }},
    {"dmg", [](Q3Game&, Q3Ent& e, std::string_view v) { e.damage = ge::gen3::read_int(v); }},
    {"angles", [](Q3Game&, Q3Ent& e, std::string_view v) { ge::gen3::scan_floats(v, e.s.angles); }},
    {"angle",
     [](Q3Game&, Q3Ent& e, std::string_view v) {
       e.s.angles[0] = 0;
       e.s.angles[1] = ge::gen3::read_float(v);
       e.s.angles[2] = 0;
     }},
    // A volume with no brushes of its own (another game's teleporter, q3_foreign_map.hpp).
    {"volume_mins", [](Q3Game&, Q3Ent& e, std::string_view v) { e.r.mins = volume_corner(v); }},
    {"volume_maxs", [](Q3Game&, Q3Ent& e, std::string_view v) { e.r.maxs = volume_corner(v); }},
    {"targetShaderName",
     [](Q3Game& g, Q3Ent& e, std::string_view v) { e.shader_name = keep_value(g, v); }},
    {"targetShaderNewName",
     [](Q3Game& g, Q3Ent& e, std::string_view v) { e.shader_new_name = keep_value(g, v); }},
};

using Class = ge::gen3::SpawnClass<Q3Game, Q3Ent>;

constexpr Class kClasses[] = {
    {"info_player_start", q3_sp_player_start},
    {"info_player_deathmatch", q3_sp_player_deathmatch},
    {"info_player_intermission", q3_sp_nothing},
    {"info_null", q3_sp_removed},
    {"info_notnull", q3_sp_place},
    {"info_camp", q3_sp_place},
    {"func_plat", q3_sp_plat},
    {"func_button", q3_sp_button},
    {"func_door", q3_sp_door},
    {"func_door_secret", q3_sp_secret_door},  // another game's map's (q3_foreign_map.hpp)
    {"func_static", q3_sp_static},
    {"func_rotating", q3_sp_rotating},
    {"func_bobbing", q3_sp_bobbing},
    {"func_pendulum", q3_sp_pendulum},
    {"func_train", q3_sp_train},
    {"func_group", q3_sp_removed},
    {"func_timer", q3_sp_timer},
    {"trigger_always", q3_sp_trigger_always},
    {"trigger_multiple", q3_sp_trigger_multiple},
    {"trigger_push", q3_sp_trigger_push},
    {"trigger_teleport", q3_sp_trigger_teleport},
    {"trigger_hurt", q3_sp_trigger_hurt},
    {"target_give", q3_sp_target_give},
    {"target_remove_powerups", q3_sp_target_remove_powerups},
    {"target_delay", q3_sp_target_delay},
    {"target_speaker", q3_sp_target_speaker},
    {"target_print", q3_sp_target_print},
    {"target_laser", q3_sp_target_laser},
    {"target_score", q3_sp_target_score},
    {"target_teleporter", q3_sp_target_teleporter},
    {"target_relay", q3_sp_target_relay},
    {"target_kill", q3_sp_target_kill},
    {"target_position", q3_sp_place},
    {"target_location", q3_sp_target_location},
    {"target_push", q3_sp_target_push},
    {"light", q3_sp_removed},
    {"path_corner", q3_sp_path_corner},
    {"misc_teleporter_dest", q3_sp_nothing},
    {"misc_model", q3_sp_removed},
    {"misc_portal_surface", q3_sp_portal_surface},
    {"misc_portal_camera", q3_sp_portal_camera},
    {"shooter_rocket", q3_sp_shooter_rocket},
    {"shooter_grenade", q3_sp_shooter_grenade},
    {"shooter_plasma", q3_sp_shooter_plasma},
    {"team_CTF_redplayer", q3_sp_nothing},
    {"team_CTF_blueplayer", q3_sp_nothing},
    {"team_CTF_redspawn", q3_sp_nothing},
    {"team_CTF_bluespawn", q3_sp_nothing},
    {"team_redobelisk", q3_sp_obelisk},
    {"team_blueobelisk", q3_sp_obelisk},
    {"team_neutralobelisk", q3_sp_obelisk},
    {"item_botroam", q3_sp_nothing},
};

// False when nothing knows the entity's class.
bool spawn_by_class(Q3Game& g, Q3Ent& e) {
  if (!q3_has(e.class_name)) {
    q3_print(g, "A map entity names no class.\n");
    return false;
  }
  if (const int32_t item = gc::q3_find_item(e.class_name, g.set.team_arena)) {
    q3_spawn_item(g, e, item);
    return true;
  }
  if (const Class* c = ge::gen3::find_spawn_class(std::span<const Class>(kClasses), e.class_name)) {
    c->spawn(g, e);
    return true;
  }
  q3_print(g,
           "No rule makes anything of a map entity of class " + std::string(e.class_name) + ".\n");
  return false;
}

// The single-player type reads `notfree` too, and every type the game's own `notq3a`.
constexpr std::string_view kAlwaysDropped[] = {"notq3a"};
constexpr ge::gen3::SpawnDrops kDrops{.single_type = gc::kQ3GameSinglePlayer,
                                      .team_from = gc::kQ3GameTeam,
                                      .single_reads_free = true,
                                      .always = kAlwaysDropped};

constexpr std::string_view kGameTypeNames[gc::kQ3GameTypeCount] = {
    "ffa", "tournament", "single", "team", "ctf", "oneflag", "obelisk", "harvester"};

void spawn_from_vars(Q3Game& g) {
  Q3Ent& e = q3_spawn(g);
  ge::gen3::apply_spawn_fields(std::span<const Field>(kFields), g.spawn_vars, g, e);
  if (ge::gen3::spawn_dropped(g.spawn_vars, g.set.game_type, kDrops)) return q3_free(g, e);

  std::string_view only;
  if (q3_spawn_text(g, "gametype", {}, only) && g.set.game_type >= 0 &&
      g.set.game_type < gc::kQ3GameTypeCount &&
      only.find(kGameTypeNames[g.set.game_type]) == std::string_view::npos)
    return q3_free(g, e);

  for (int k = 0; k < 3; ++k) e.s.pos.base[k] = e.s.origin[k];
  e.r.origin = gc::q3_vec(e.s.origin);
  if (!spawn_by_class(g, e)) q3_free(g, e);
}

void spawn_world(Q3Game& g) {
  std::string_view s;
  q3_spawn_text(g, "classname", "", s);
  if (!ge::gen3::same_text(s, "worldspawn")) {
    fault(g, "its first entity is not the world's (worldspawn)");
    return;
  }
  q3_set_config(g, kQ3CsGameVersion, "baseq3-1");
  q3_set_config(g, kQ3CsLevelStartTime, std::to_string(g.level.start_time));
  q3_spawn_text(g, "music", "", s);
  q3_set_config(g, kQ3CsMusic, std::string(s));
  q3_spawn_text(g, "message", "", s);
  q3_set_config(g, kQ3CsMessage, std::string(s));
  q3_set_config(g, kQ3CsMotd, g.set.motd);

  q3_spawn_text(g, "gravity", "800", s);
  g.level.world_gravity = std::string(s);

  Q3Ent& world = g.ents[gc::kQ3EntityWorld];
  world.s.number = gc::kQ3EntityWorld;
  world.class_name = "worldspawn";

  q3_set_config(g, kQ3CsWarmup, "");
  if (g.set.restarted) {
    g.set.restarted = false;
    g.level.warmup_time = 0;
  } else if (g.set.do_warmup) {
    g.level.warmup_time = -1;
    q3_set_config(g, kQ3CsWarmup, "-1");
    q3_log(g, gc::log_warmup());
  }
}

}  // namespace

bool q3_spawn_text(const Q3Game& g, std::string_view key, std::string_view fallback,
                   std::string_view& out) {
  return ge::gen3::spawn_text(g.spawn_vars, key, fallback, out);
}

bool q3_spawn_float(const Q3Game& g, std::string_view key, std::string_view fallback, float& out) {
  return ge::gen3::spawn_float(g.spawn_vars, key, fallback, out);
}

bool q3_spawn_int(const Q3Game& g, std::string_view key, std::string_view fallback, int32_t& out) {
  return ge::gen3::spawn_int(g.spawn_vars, key, fallback, out);
}

void q3_spawn_entities(Q3Game& g, std::string_view text) {
  ge::gen3::SpawnCursor c{text};
  g.spawning = true;
  g.spawn_vars.clear();
  if (!read_vars(g, c)) {
    fault(g, "it holds no entity");
    return;
  }
  spawn_world(g);
  while (g.fault.empty() && read_vars(g, c)) spawn_from_vars(g);
  g.spawning = false;
}

}  // namespace shooters_edge::server
