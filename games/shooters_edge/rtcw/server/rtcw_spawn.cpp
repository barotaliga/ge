// Return to Castle Wolfenstein's single player spawn (rtcw_spawn.hpp): the fields, the filters,
// the class table and the level's spawn order.
//
// ge:summary Return to Castle Wolfenstein's single player spawn: fields, filters, class table
// ge:keywords rtcw spawn spawn-table classname spawn-fields
// ge:skill shooter classic
// ge:test tests/rtcw_spawn_test.cpp
#include "shooters_edge/rtcw/server/rtcw_spawn.hpp"

#include <cstddef>
#include <iterator>

#include "gen3/text.hpp"
#include "shooters_edge/rtcw/defs/rtcw_mp_items.hpp"
#include "shooters_edge/rtcw/defs/rtcw_sp_items.hpp"

namespace shooters_edge::server {

namespace {

namespace cl = ge::classic;
using ge::gen3::read_float;
using ge::gen3::read_int;
using ge::gen3::same_text;

constexpr std::string_view kClassNames[kRtcwSpawnCount] = {
    "",
    "info_player_start",
    "info_player_deathmatch",
    "info_player_intermission",
    "info_null",
    "info_notnull",
    "info_notnull_big",
    "info_camp",
    "func_plat",
    "func_button",
    "func_explosive",
    "func_door",
    "func_static",
    "func_leaky",
    "func_rotating",
    "func_bobbing",
    "func_pendulum",
    "func_train",
    "func_group",
    "func_train_rotating",
    "func_secret",
    "func_door_rotating",
    "func_train_particles",
    "func_timer",
    "func_tramcar",
    "func_invisible_user",
    "func_bats",
    "trigger_always",
    "trigger_multiple",
    "trigger_push",
    "trigger_teleport",
    "trigger_hurt",
    "trigger_once",
    "trigger_aidoor",
    "trigger_deathCheck",
    "target_give",
    "target_remove_powerups",
    "target_delay",
    "target_speaker",
    "target_print",
    "target_laser",
    "target_score",
    "target_teleporter",
    "target_relay",
    "target_kill",
    "target_position",
    "target_location",
    "target_push",
    "target_script_trigger",
    "target_alarm",
    "target_counter",
    "target_lock",
    "target_effect",
    "target_fog",
    "target_autosave",
    "target_rumble",
    "light",
    "lightJunior",
    "path_corner",
    "misc_teleporter_dest",
    "misc_model",
    "misc_gamemodel",
    "misc_portal_surface",
    "misc_portal_camera",
    "misc_vis_dummy",
    "misc_vis_dummy_multiple",
    "misc_light_surface",
    "misc_grabber_trap",
    "misc_spotlight",
    "misc_mg42",
    "misc_flak",
    "misc_firetrails",
    "misc_tagemitter",
    "shooter_rocket",
    "shooter_grenade",
    "shooter_zombiespit",
    "shooter_mortar",
    "shooter_tesla",
    "alarm_box",
    "shooter_sniper",
    "sniper_brush",
    "team_CTF_redplayer",
    "team_CTF_blueplayer",
    "team_CTF_redspawn",
    "team_CTF_bluespawn",
    "team_WOLF_objective",
    "team_WOLF_checkpoint",
    "ai_soldier",
    "ai_american",
    "ai_zombie",
    "ai_warzombie",
    "ai_venom",
    "ai_loper",
    "ai_boss_helga",
    "ai_boss_heinrich",
    "ai_eliteguard",
    "ai_stimsoldier_dual",
    "ai_stimsoldier_rocket",
    "ai_stimsoldier_tesla",
    "ai_supersoldier",
    "ai_protosoldier",
    "ai_frogman",
    "ai_blackguard",
    "ai_partisan",
    "ai_civilian",
    "ai_marker",
    "ai_effect",
    "ai_trigger",
    "misc_snow256",
    "misc_snow128",
    "misc_snow64",
    "misc_snow32",
    "target_smoke",
    "misc_bubbles8",
    "misc_bubbles16",
    "misc_bubbles32",
    "misc_bubbles64",
    "misc_spawner",
    "props_box_32",
    "props_box_48",
    "props_box_64",
    "props_smokedust",
    "props_dust",
    "props_sparks",
    "props_gunsparks",
    "plane_waypoint",
    "props_me109",
    "props_bench",
    "props_radio",
    "props_chair",
    "props_chair_hiback",
    "props_chair_side",
    "props_chair_chat",
    "props_chair_chatarm",
    "props_damageinflictor",
    "props_locker_tall",
    "props_desklamp",
    "props_flamebarrel",
    "props_crate_64",
    "props_flippy_table",
    "props_crate_32",
    "props_crate_32x64",
    "props_58x112tablew",
    "props_castlebed",
    "props_radioSEVEN",
    "props_snowGenerator",
    "props_FireColumn",
    "props_decoration",
    "props_decorBRUSH",
    "props_statue",
    "props_statueBRUSH",
    "props_skyportal",
    "props_footlocker",
    "props_flamethrower",
    "props_decoration_scale",
    "truck_cam",
    "screen_fade",
    "camera_reset_player",
    "camera_cam",
    "dlight",
    "corona",
    "test_gas",
    "trigger_flagonly",
    "trigger_objective_info",
    "script_model_med",
    "script_mover",
    "script_multiplayer",
};

enum class Kind : uint8_t { kText, kVector, kInt, kFloat, kYaw, kIgnore };

struct Field {
  std::string_view key;
  Kind kind;
  std::string RtcwSpEntity::*text = nullptr;
  float (RtcwSpEntity::*vec)[3] = nullptr;
  int32_t RtcwSpEntity::*whole = nullptr;
  float RtcwSpEntity::*real = nullptr;
};

Field text(std::string_view k, std::string RtcwSpEntity::*m) { return {k, Kind::kText, m}; }
Field vec(std::string_view k, float (RtcwSpEntity::*m)[3]) {
  return {k, Kind::kVector, nullptr, m};
}
Field whole(std::string_view k, int32_t RtcwSpEntity::*m) {
  return {k, Kind::kInt, nullptr, nullptr, m};
}
Field real(std::string_view k, float RtcwSpEntity::*m) {
  return {k, Kind::kFloat, nullptr, nullptr, nullptr, m};
}

// The keys the game knows, in its order (the first that matches sets the field).
const Field kFields[] = {
    text("classname", &RtcwSpEntity::class_name),
    vec("origin", &RtcwSpEntity::origin),
    text("model", &RtcwSpEntity::model),
    text("model2", &RtcwSpEntity::model2),
    whole("spawnflags", &RtcwSpEntity::spawnflags),
    real("speed", &RtcwSpEntity::speed),
    real("closespeed", &RtcwSpEntity::close_speed),
    text("target", &RtcwSpEntity::target),
    text("targetname", &RtcwSpEntity::target_name),
    text("targetdeath", &RtcwSpEntity::target_death),
    text("message", &RtcwSpEntity::message),
    text("popup", &RtcwSpEntity::message),  // a clipboard's page, kept as its message
    text("book", &RtcwSpEntity::message),   // a book's page, the same
    text("team", &RtcwSpEntity::team),
    real("wait", &RtcwSpEntity::wait),
    real("random", &RtcwSpEntity::random),
    whole("count", &RtcwSpEntity::count),
    whole("health", &RtcwSpEntity::health),
    {"light", Kind::kIgnore},
    whole("dmg", &RtcwSpEntity::damage),
    vec("angles", &RtcwSpEntity::angles),
    {"angle", Kind::kYaw, nullptr, &RtcwSpEntity::angles},
    real("duration", &RtcwSpEntity::duration),
    vec("rotate", &RtcwSpEntity::rotate),
    real("degrees", &RtcwSpEntity::degrees),
    real("time", &RtcwSpEntity::speed),
    text("aiattributes", &RtcwSpEntity::ai_attributes),
    text("ainame", &RtcwSpEntity::ai_name),
    whole("aiteam", &RtcwSpEntity::ai_team),
    text("skin", &RtcwSpEntity::ai_skin),
    text("head", &RtcwSpEntity::ai_head),
    vec("_color", &RtcwSpEntity::color),
    vec("color", &RtcwSpEntity::color),
    text("stylestring", &RtcwSpEntity::light_style),
    text("shader", &RtcwSpEntity::shader),
    whole("key", &RtcwSpEntity::key),
    whole("stand", &RtcwSpEntity::stand),
    real("harc", &RtcwSpEntity::arc_h),
    real("varc", &RtcwSpEntity::arc_v),
    real("delay", &RtcwSpEntity::delay),
    whole("radius", &RtcwSpEntity::radius),
    whole("start_size", &RtcwSpEntity::start_size),
    whole("end_size", &RtcwSpEntity::end_size),
    whole("shard", &RtcwSpEntity::count),
    text("spawnitem", &RtcwSpEntity::spawn_item),
    text("track", &RtcwSpEntity::track),
    text("scriptName", &RtcwSpEntity::script_name),
};

// Three numbers out of "x y z", each read as a whole number text (a leading point allowed); a
// missing one is 0.
void read_vector(std::string_view value, float out[3]) {
  size_t at = 0;
  for (int i = 0; i < 3; ++i) {
    while (at < value.size() && static_cast<unsigned char>(value[at]) <= ' ') ++at;
    size_t end = at;
    while (end < value.size() && static_cast<unsigned char>(value[end]) > ' ') ++end;
    out[i] = read_float(value.substr(at, end - at));
    at = end;
  }
}

void set_field(RtcwSpEntity& e, std::string_view key, std::string_view value) {
  for (const Field& f : kFields) {
    if (!same_text(f.key, key)) continue;
    switch (f.kind) {
      case Kind::kText:
        e.*f.text = rtcw_sp_spawn_text(value);
        break;
      case Kind::kVector:
        read_vector(value, e.*f.vec);
        break;
      case Kind::kInt:
        e.*f.whole = read_int(value);
        break;
      case Kind::kFloat:
        e.*f.real = read_float(value);
        break;
      case Kind::kYaw: {
        float* v = e.*f.vec;
        v[0] = 0;
        v[1] = read_float(value);
        v[2] = 0;
        break;
      }
      case Kind::kIgnore:
        break;
    }
    return;
  }
}

}  // namespace

RtcwSpawnClass rtcw_sp_spawn_class(std::string_view name) {
  for (size_t i = 1; i < std::size(kClassNames); ++i) {
    if (kClassNames[i] == name) return static_cast<RtcwSpawnClass>(i);
  }
  return kRtcwSpawnNone;
}

std::string_view rtcw_sp_spawn_class_name(RtcwSpawnClass spawn) {
  return spawn < kRtcwSpawnCount ? kClassNames[spawn] : std::string_view{};
}

std::string rtcw_sp_spawn_text(std::string_view value) {
  std::string out;
  out.reserve(value.size());
  for (size_t i = 0; i < value.size(); ++i) {
    if (value[i] == '\\' && i + 1 < value.size()) {
      ++i;
      out += value[i] == 'n' ? '\n' : '\\';
    } else {
      out += value[i];
    }
  }
  return out;
}

std::string_view rtcw_sp_spawn_value(const RtcwSpawnPairs& pairs, std::string_view key,
                                     std::string_view fallback) {
  for (const auto& [k, v] : pairs) {
    if (same_text(k, key)) return v;
  }
  return fallback;
}

RtcwSpEntity rtcw_sp_read_entity(const RtcwSpawnPairs& pairs) {
  RtcwSpEntity e;
  for (const auto& [k, v] : pairs) set_field(e, k, v);
  e.pairs = pairs;
  return e;
}

bool rtcw_sp_spawn_left_out(const RtcwSpawnPairs& pairs, int32_t game_type) {
  constexpr int32_t kSingle = 2, kTeam = 3;
  auto says = [&](std::string_view key) {
    return read_int(rtcw_sp_spawn_value(pairs, key, "0")) != 0;
  };
  if (game_type == kSingle && says("notsingle")) return true;
  return game_type >= kTeam ? says("notteam") : says("notfree");
}

bool rtcw_sp_spawn_goes(const RtcwSpEntity& e, int32_t game_type) {
  constexpr int32_t kSingle = 2;
  switch (e.spawn) {
    case kRtcwSpawnInfoNull:
    case kRtcwSpawnFuncGroup:
    case kRtcwSpawnLight:
    case kRtcwSpawnLightJunior:
    case kRtcwSpawnMiscModel:
    case kRtcwSpawnMiscLightSurface:
      return true;
    case kRtcwSpawnFuncTrain:
    case kRtcwSpawnFuncTrainRotating:
    case kRtcwSpawnMiscVisDummy:
      return e.target.empty();
    case kRtcwSpawnMiscVisDummyMultiple:
    case kRtcwSpawnPathCorner:
      return e.target_name.empty();
    case kRtcwSpawnAiEffect:
    case kRtcwSpawnAiMarker:
    case kRtcwSpawnAiTrigger:
    case kRtcwSpawnPropsSparks:
      return game_type != kSingle;
    default:
      return false;
  }
}

RtcwSpLevel rtcw_sp_spawn_level(const std::vector<RtcwSpawnPairs>& blocks, int32_t game_type,
                                int32_t first, bool multi) {
  RtcwSpLevel level;
  if (blocks.empty()) {
    level.fault = "the map has no entities";
    return level;
  }
  if (!same_text(rtcw_sp_spawn_value(blocks[0], "classname"), "worldspawn")) {
    level.fault = "the map's first entity is not the world";
    return level;
  }
  level.music = rtcw_sp_spawn_value(blocks[0], "music");
  level.message = rtcw_sp_spawn_value(blocks[0], "message");
  level.gravity = read_float(rtcw_sp_spawn_value(blocks[0], "gravity", "800"));
  constexpr int32_t kCtf = 4, kWolf = 5;
  int32_t next = first;
  const auto items = multi ? cl::rtcw_mp_items() : cl::rtcw_sp_items();
  const bool flags = game_type == kCtf || (multi ? game_type >= kWolf : game_type == kWolf);
  for (size_t b = 1; b < blocks.size(); ++b) {
    if (rtcw_sp_spawn_left_out(blocks[b], game_type)) {
      ++level.dropped;
      continue;
    }
    RtcwSpEntity e = rtcw_sp_read_entity(blocks[b]);
    e.item = multi ? cl::rtcw_mp_find_item(e.class_name) : cl::rtcw_sp_find_item(e.class_name);
    if (e.item != 0) {
      if (items[static_cast<size_t>(e.item)].kind == cl::kRtcwItemTeam && !flags) {
        continue;  // a flag outside the flag-carrying games: left out, without a note
      }
    } else {
      e.spawn = rtcw_sp_spawn_class(e.class_name);
      if (e.spawn == kRtcwSpawnNone) {
        level.notes.push_back(
            (e.class_name.empty() ? std::string("an entity with no class") : e.class_name) +
            " has no spawn function");
        continue;
      }
      if (rtcw_sp_spawn_goes(e, game_type)) {
        ++level.gone;
        continue;
      }
      e.scripted = !e.script_name.empty();
    }
    e.number = next++;
    level.entities.push_back(std::move(e));
  }
  return level;
}

}  // namespace shooters_edge::server
