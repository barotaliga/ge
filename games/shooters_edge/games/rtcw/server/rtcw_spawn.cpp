// Return to Castle Wolfenstein's single player spawn (rtcw_spawn.hpp): the fields, the
// filters and the class table handed to the kit's reader (gen3/spawn_text.hpp), and the level's
// spawn order.
//
// ge:summary Return to Castle Wolfenstein's single player spawn: fields, filters, class table
// ge:keywords rtcw spawn spawn-table classname spawn-fields
// ge:skill shooter classic
// ge:test tests/rtcw_spawn_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_spawn.hpp"

#include <array>
#include <cstddef>
#include <span>
#include <utility>

#include "gen3/spawn_text.hpp"
#include "gen3/text.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_release.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"

namespace shooters_edge::server {

namespace {

namespace cl = ge::classic;
namespace g3 = ge::gen3;
using g3::read_float;
using g3::read_int;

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

// The kit's field rule needs nothing of the game but the entity.
struct Untold {};
using Field = g3::SpawnField<RtcwSpEntity, Untold>;

template <std::string RtcwSpEntity::*kTo>
constexpr Field text(std::string_view key) {
  return {key, [](Untold&, RtcwSpEntity& e, std::string_view v) { e.*kTo = g3::spawn_value(v); }};
}
template <float (RtcwSpEntity::*kTo)[3]>
constexpr Field vec(std::string_view key) {
  return {key, [](Untold&, RtcwSpEntity& e, std::string_view v) { read_vector(v, e.*kTo); }};
}
template <int32_t RtcwSpEntity::*kTo>
constexpr Field whole(std::string_view key) {
  return {key, [](Untold&, RtcwSpEntity& e, std::string_view v) { e.*kTo = read_int(v); }};
}
template <float RtcwSpEntity::*kTo>
constexpr Field real(std::string_view key) {
  return {key, [](Untold&, RtcwSpEntity& e, std::string_view v) { e.*kTo = read_float(v); }};
}

// The keys the game knows, in its order (the first that matches sets the field).
constexpr Field kFields[] = {
    text<&RtcwSpEntity::class_name>("classname"),
    vec<&RtcwSpEntity::origin>("origin"),
    text<&RtcwSpEntity::model>("model"),
    text<&RtcwSpEntity::model2>("model2"),
    whole<&RtcwSpEntity::spawnflags>("spawnflags"),
    real<&RtcwSpEntity::speed>("speed"),
    real<&RtcwSpEntity::close_speed>("closespeed"),
    text<&RtcwSpEntity::target>("target"),
    text<&RtcwSpEntity::target_name>("targetname"),
    text<&RtcwSpEntity::target_death>("targetdeath"),
    text<&RtcwSpEntity::message>("message"),
    text<&RtcwSpEntity::message>("popup"),  // a clipboard's page, kept as its message
    text<&RtcwSpEntity::message>("book"),   // a book's page, the same
    text<&RtcwSpEntity::team>("team"),
    real<&RtcwSpEntity::wait>("wait"),
    real<&RtcwSpEntity::random>("random"),
    whole<&RtcwSpEntity::count>("count"),
    whole<&RtcwSpEntity::health>("health"),
    whole<&RtcwSpEntity::damage>("dmg"),
    vec<&RtcwSpEntity::angles>("angles"),
    {"angle",
     [](Untold&, RtcwSpEntity& e, std::string_view v) {
       e.angles[0] = 0;
       e.angles[1] = read_float(v);
       e.angles[2] = 0;
     }},
    real<&RtcwSpEntity::duration>("duration"),
    vec<&RtcwSpEntity::rotate>("rotate"),
    real<&RtcwSpEntity::degrees>("degrees"),
    real<&RtcwSpEntity::speed>("time"),
    text<&RtcwSpEntity::ai_attributes>("aiattributes"),
    text<&RtcwSpEntity::ai_name>("ainame"),
    whole<&RtcwSpEntity::ai_team>("aiteam"),
    text<&RtcwSpEntity::ai_skin>("skin"),
    text<&RtcwSpEntity::ai_head>("head"),
    vec<&RtcwSpEntity::color>("_color"),
    vec<&RtcwSpEntity::color>("color"),
    text<&RtcwSpEntity::light_style>("stylestring"),
    text<&RtcwSpEntity::shader>("shader"),
    whole<&RtcwSpEntity::key>("key"),
    whole<&RtcwSpEntity::stand>("stand"),
    real<&RtcwSpEntity::arc_h>("harc"),
    real<&RtcwSpEntity::arc_v>("varc"),
    real<&RtcwSpEntity::delay>("delay"),
    whole<&RtcwSpEntity::radius>("radius"),
    whole<&RtcwSpEntity::start_size>("start_size"),
    whole<&RtcwSpEntity::end_size>("end_size"),
    whole<&RtcwSpEntity::count>("shard"),
    text<&RtcwSpEntity::spawn_item>("spawnitem"),
    text<&RtcwSpEntity::track>("track"),
    text<&RtcwSpEntity::script_name>("scriptName"),
};

// The class table as the kit looks through it: finding a class names it on the entity, and what
// the class then does is its own.
using Class = g3::SpawnClass<const int32_t, RtcwSpEntity>;
constexpr auto kClasses = []<size_t... kAt>(std::index_sequence<kAt...>) {
  return std::array<Class, sizeof...(kAt)>{Class{
      kClassNames[kAt + 1],
      [](const int32_t&, RtcwSpEntity& e) { e.spawn = static_cast<RtcwSpawnClass>(kAt + 1); }}...};
}(std::make_index_sequence<kRtcwSpawnCount - 1>{});

// A block holds half the text the kit allows; the campaign's type reads `notfree` too.
constexpr g3::SpawnLimits kLimits{.chars = 2048};
constexpr g3::SpawnDrops kDrops{
    .single_type = cl::kRtcwGameSingle, .single_reads_free = true, .always = {}};

// The class named exactly `name` told to `e`: false when there is none.
bool name_class(RtcwSpEntity& e, std::string_view name) {
  const Class* c = g3::find_spawn_class(std::span<const Class>(kClasses), name);
  if (c != nullptr) c->spawn(0, e);
  return c != nullptr;
}

}  // namespace

bool rtcw_read_blocks(std::string_view text, std::vector<RtcwSpawnPairs>& blocks,
                      std::string& fault) {
  blocks.clear();
  g3::SpawnCursor at{text};
  for (;;) {
    RtcwSpawnPairs block;
    switch (g3::read_spawn_block(at, block, fault, kLimits)) {
      case g3::SpawnBlock::read:
        blocks.push_back(std::move(block));
        break;
      case g3::SpawnBlock::ended:
        return true;
      case g3::SpawnBlock::damaged:
        return false;
    }
  }
}

RtcwSpawnClass rtcw_sp_spawn_class(std::string_view name) {
  RtcwSpEntity e;
  name_class(e, name);
  return e.spawn;
}

std::string_view rtcw_sp_spawn_class_name(RtcwSpawnClass spawn) {
  return spawn < kRtcwSpawnCount ? kClassNames[spawn] : std::string_view{};
}

std::string_view rtcw_sp_spawn_value(const RtcwSpawnPairs& pairs, std::string_view key,
                                     std::string_view fallback) {
  std::string_view value;
  g3::spawn_text(pairs, key, fallback, value);
  return value;
}

RtcwSpEntity rtcw_sp_read_entity(const RtcwSpawnPairs& pairs) {
  RtcwSpEntity e;
  Untold none;
  g3::apply_spawn_fields(std::span<const Field>(kFields), pairs, none, e);
  e.pairs = pairs;
  return e;
}

bool rtcw_sp_spawn_left_out(const RtcwSpawnPairs& pairs, int32_t game_type) {
  return g3::spawn_dropped(pairs, game_type, kDrops);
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
  if (!g3::same_text(rtcw_sp_spawn_value(blocks[0], "classname"), "worldspawn")) {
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
      if (!name_class(e, e.class_name)) {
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
