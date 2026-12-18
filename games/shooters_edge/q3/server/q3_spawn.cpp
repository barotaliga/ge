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

#include "gen3/text.hpp"
#include "shooters_edge/q3/defs/q3_items.hpp"
#include "shooters_edge/q3/server/q3_rules.hpp"

namespace shooters_edge::server {

namespace {

constexpr size_t kTokenChars = 1024;
constexpr size_t kSpawnVars = 64;
constexpr size_t kSpawnVarChars = 4096;

struct Cursor {
  std::string_view text;
  size_t pos = 0;
  bool ended = false;  // the text ran out while looking for a token
};

// The next token: a quoted text, or a run of bytes above a space. Bytes up to a space (and those
// with the high bit, read as negative) separate; `//` to the line's end and `/* */` are skipped.
// False when the text ran out before one.
bool next_token(Cursor& c, std::string& token) {
  using ge::gen3::text_detail::at;
  token.clear();
  if (c.ended) return false;
  size_t i = c.pos;
  int ch = 0;
  for (;;) {
    while ((ch = at(c.text, i)) <= ' ') {
      if (!ch) {
        c.ended = true;
        return false;
      }
      ++i;
    }
    if (ch == '/' && at(c.text, i + 1) == '/') {
      i += 2;
      while (at(c.text, i) && at(c.text, i) != '\n') ++i;
    } else if (ch == '/' && at(c.text, i + 1) == '*') {
      i += 2;
      while (at(c.text, i) && (at(c.text, i) != '*' || at(c.text, i + 1) != '/')) ++i;
      if (at(c.text, i)) i += 2;
    } else {
      break;
    }
  }
  if (ch == '"') {
    ++i;
    for (;;) {
      ch = at(c.text, i++);
      if (ch == '"' || !ch) break;
      if (token.size() < kTokenChars) token += static_cast<char>(ch);
    }
    c.pos = i < c.text.size() ? i : c.text.size();
    return true;
  }
  do {
    if (token.size() < kTokenChars) token += static_cast<char>(ch);
    ++i;
    ch = at(c.text, i);
  } while (ch > 32);
  if (token.size() == kTokenChars) token.clear();
  c.pos = i;
  return true;
}

void fault(Q3Game& g, std::string text) {
  if (g.fault.empty()) g.fault = "the map's entity text is damaged: " + std::move(text);
}

// One block's keys and values into `g.spawn_vars`: false at the text's end.
bool read_vars(Q3Game& g, Cursor& c) {
  g.spawn_vars.clear();
  size_t chars = 0;
  std::string key, value;
  if (!next_token(c, key)) return false;
  if (key.empty() || key[0] != '{') {
    fault(g, "found '" + key + "' where an entity should open with {");
    return false;
  }
  for (;;) {
    if (!next_token(c, key)) {
      fault(g, "the text ends inside an entity");
      return false;
    }
    if (!key.empty() && key[0] == '}') break;
    if (!next_token(c, value)) {
      fault(g, "the text ends inside an entity");
      return false;
    }
    if (!value.empty() && value[0] == '}') {
      fault(g, "the key '" + key + "' has no value");
      return false;
    }
    chars += key.size() + value.size() + 2;
    if (g.spawn_vars.size() == kSpawnVars || chars > kSpawnVarChars) {
      fault(g, "an entity has more keys than the 64, or more text than the 4096 bytes, one may");
      return false;
    }
    g.spawn_vars.emplace_back(key, value);
  }
  return true;
}

// A map's text value kept for the match, `\n` a line break.
std::string_view keep_value(Q3Game& g, std::string_view value) {
  std::string out;
  for (size_t i = 0; i < value.size(); ++i) {
    if (value[i] == '\\') {
      ++i;
      out += i < value.size() && value[i] == 'n' ? '\n' : '\\';
    } else {
      out += value[i];
    }
  }
  return q3_keep(g, out);
}

void set_field(Q3Game& g, Q3Ent& e, std::string_view key, std::string_view value) {
  const auto is = [&](std::string_view name) { return ge::gen3::same_text(key, name); };
  if (is("classname")) {
    e.class_name = keep_value(g, value);
  } else if (is("origin")) {
    ge::gen3::scan_floats(value, e.s.origin);
  } else if (is("model")) {
    e.model = keep_value(g, value);
  } else if (is("model2")) {
    e.model2 = keep_value(g, value);
  } else if (is("spawnflags")) {
    e.spawn_flags = ge::gen3::read_int(value);
  } else if (is("speed")) {
    e.speed = ge::gen3::read_float(value);
  } else if (is("target")) {
    e.target = keep_value(g, value);
  } else if (is("targetname")) {
    e.target_name = keep_value(g, value);
  } else if (is("message")) {
    e.message = keep_value(g, value);
  } else if (is("team")) {
    e.team = keep_value(g, value);
  } else if (is("wait")) {
    e.wait = ge::gen3::read_float(value);
  } else if (is("random")) {
    e.random = ge::gen3::read_float(value);
  } else if (is("count")) {
    e.count = ge::gen3::read_int(value);
  } else if (is("health")) {
    e.health = ge::gen3::read_int(value);
  } else if (is("dmg")) {
    e.damage = ge::gen3::read_int(value);
  } else if (is("angles")) {
    ge::gen3::scan_floats(value, e.s.angles);
  } else if (is("angle")) {
    e.s.angles[0] = 0;
    e.s.angles[1] = ge::gen3::read_float(value);
    e.s.angles[2] = 0;
  } else if (is("targetShaderName")) {
    e.shader_name = keep_value(g, value);
  } else if (is("targetShaderNewName")) {
    e.shader_new_name = keep_value(g, value);
  }
}

struct Class {
  std::string_view name;
  void (*spawn)(Q3Game&, Q3Ent&);
};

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
  for (const Class& c : kClasses)
    if (c.name == e.class_name) {
      c.spawn(g, e);
      return true;
    }
  q3_print(g,
           "No rule makes anything of a map entity of class " + std::string(e.class_name) + ".\n");
  return false;
}

constexpr std::string_view kGameTypeNames[gc::kQ3GameTypeCount] = {
    "ffa", "tournament", "single", "team", "ctf", "oneflag", "obelisk", "harvester"};

void spawn_from_vars(Q3Game& g) {
  Q3Ent& e = q3_spawn(g);
  for (const auto& [key, value] : g.spawn_vars) set_field(g, e, key, value);

  int32_t flag = 0;
  if (g.set.game_type == gc::kQ3GameSinglePlayer) {
    q3_spawn_int(g, "notsingle", "0", flag);
    if (flag) return q3_free(g, e);
  }
  q3_spawn_int(g, g.set.game_type >= gc::kQ3GameTeam ? "notteam" : "notfree", "0", flag);
  if (flag) return q3_free(g, e);
  q3_spawn_int(g, "notq3a", "0", flag);
  if (flag) return q3_free(g, e);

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
    q3_log(g, "Warmup:");
  }
}

}  // namespace

bool q3_spawn_text(const Q3Game& g, std::string_view key, std::string_view fallback,
                   std::string_view& out) {
  for (const auto& [k, v] : g.spawn_vars)
    if (ge::gen3::same_text(key, k)) {
      out = v;
      return true;
    }
  out = fallback;
  return false;
}

bool q3_spawn_float(const Q3Game& g, std::string_view key, std::string_view fallback, float& out) {
  std::string_view s;
  const bool present = q3_spawn_text(g, key, fallback, s);
  out = ge::gen3::read_float(s);
  return present;
}

bool q3_spawn_int(const Q3Game& g, std::string_view key, std::string_view fallback, int32_t& out) {
  std::string_view s;
  const bool present = q3_spawn_text(g, key, fallback, s);
  out = ge::gen3::read_int(s);
  return present;
}

void q3_spawn_entities(Q3Game& g, std::string_view text) {
  Cursor c{text};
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
