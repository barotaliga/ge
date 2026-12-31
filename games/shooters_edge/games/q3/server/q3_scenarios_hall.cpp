// The recorded matches of Quake III Arena's rules, the hall (q3_scenarios.hpp): its brushes,
// 1024 square and 384 high about the origin, and its entities: the spawn spots, items, movers,
// triggers and flags the scenarios play over.
//
// ge:summary Quake III Arena's scenario hall: its brushes and its entities as map text
// ge:keywords q3 scenarios hall entities spawn-spots
// ge:skill shooter classic testing
// ge:test tests/shooters_edge_q3_scenarios_test.cpp
#include "shooters_edge/games/q3/server/q3_scenarios_internal.hpp"

namespace shooters_edge::server {

using namespace detail::q3_scenarios;

namespace {

// THE HALL: 1024 square and 384 high about the origin, its floor at 0.

br::WorldBrush box(float x0, float y0, float z0, float x1, float y1, float z1,
                   int32_t contents = gc::kQ3Solid) {
  const float lo[3] = {x0, y0, z0}, hi[3] = {x1, y1, z1};
  return br::box_brush(lo, hi, contents);
}

br::BrushWorld hall() {
  br::BrushWorld w;
  w.models.resize(16);
  auto& m = w.models[0];
  m.push_back(box(-544, -544, -32, 544, 544, 0));
  m.push_back(box(-544, -544, 384, 544, 544, 416));
  m.push_back(box(-544, -544, 0, -512, 544, 384));
  m.push_back(box(512, -544, 0, 544, 544, 384));
  m.push_back(box(-544, -544, 0, 544, -512, 384));
  m.push_back(box(-544, 512, 0, 544, 544, 384));
  m.push_back(box(150, -150, 0, 214, -86, 160));                // a pillar
  m.push_back(box(-512, 384, 0, -384, 512, 96, gc::kQ3Water));  // a pool in the north-west corner
  m.push_back(box(384, 384, 0, 512, 512, 24, gc::kQ3Lava));     // lava in the north-east
  m.push_back(box(384, -512, 0, 512, -384, 24, gc::kQ3Slime));  // slime in the south-east
  // Nothing dropped lies in the south-west corner; a post hangs in a slab's way.
  m.push_back(box(-512, -512, 0, -384, -384, 64, static_cast<int32_t>(gc::kQ3NoDrop)));
  m.push_back(box(-262, 190, 150, -252, 210, 384));
  const int32_t field = gc::kQ3Trigger;
  w.models[1].push_back(box(400, -32, 0, 464, 32, 16, field));    // the pad's field
  w.models[2].push_back(box(-464, -32, 0, -400, 32, 64, field));  // the teleporter's
  w.models[3].push_back(box(-64, 440, 0, 0, 456, 128));           // a door's two leaves
  w.models[4].push_back(box(0, 440, 0, 64, 456, 128));
  w.models[5].push_back(box(-300, 300, 96, -236, 364, 112));       // a lift, at its top
  w.models[6].push_back(box(496, 200, 32, 512, 264, 96));          // a button in the east wall
  w.models[7].push_back(box(-32, -464, 0, 32, -400, 64, field));   // a field that fires
  w.models[8].push_back(box(200, -464, 0, 264, -400, 32, field));  // a field that hurts
  w.models[9].push_back(box(-24, -24, -8, 24, 24, 8));             // a train's car
  w.models[10].push_back(box(-48, -8, -8, 48, 8, 8));              // a turning bar
  w.models[11].push_back(box(-32, -32, -8, 32, 32, 8));            // a bobbing slab
  w.models[12].push_back(box(-8, -8, -64, 8, 8, 0));               // a pendulum
  w.models[13].push_back(box(-360, 100, 0, -340, 160, 64));        // a wall that is an entity
  w.models[14].push_back(box(-500, -200, 0, -484, -136, 96));      // a door opened by a shot
  w.models[15].push_back(box(-512, 200, 32, -496, 264, 96));       // a button pressed by a shot
  return w;
}

constexpr std::string_view kEntities = R"({
"classname" "worldspawn"
"gravity" "1000"
"message" "The Hall"
"music" "music/hall.wav"
}
{
"classname" "info_player_deathmatch"
"origin" "-300 -300 32"
"angle" "45"
}
{
"classname" "info_player_deathmatch"
"origin" "300 300 32"
"angle" "225"
"spawnflags" "1"
}
{
"classname" "info_player_deathmatch"
"origin" "300 -300 32"
"angle" "135"
}
{
"classname" "info_player_deathmatch"
"origin" "-300 250 32"
"angle" "315"
"nobots" "1"
}
{
"classname" "info_player_deathmatch"
"origin" "0 -100 32"
"angle" "90"
"nohumans" "1"
}
{
"classname" "info_player_start"
"origin" "0 150 32"
"angle" "270"
}
{
"classname" "info_player_intermission"
"origin" "0 0 300"
"angles" "30 90 0"
"target" "apex"
}
{
"classname" "team_CTF_redplayer"
"origin" "-350 -150 32"
}
{
"classname" "team_CTF_redplayer"
"origin" "-350 150 32"
}
{
"classname" "team_CTF_redspawn"
"origin" "-250 -250 32"
"angle" "0"
}
{
"classname" "team_CTF_redspawn"
"origin" "-250 200 32"
"angle" "0"
}
{
"classname" "team_CTF_blueplayer"
"origin" "350 -150 32"
"angle" "180"
}
{
"classname" "team_CTF_blueplayer"
"origin" "350 150 32"
"angle" "180"
}
{
"classname" "team_CTF_bluespawn"
"origin" "250 -250 32"
"angle" "180"
}
{
"classname" "team_CTF_bluespawn"
"origin" "250 250 32"
"angle" "180"
}
{
"classname" "team_CTF_redflag"
"origin" "-300 0 24"
}
{
"classname" "team_CTF_blueflag"
"origin" "300 0 24"
}
{
"classname" "weapon_gauntlet"
"origin" "-350 -380 24"
}
{
"classname" "weapon_machinegun"
"origin" "-300 -380 24"
}
{
"classname" "weapon_shotgun"
"origin" "-250 -380 24"
}
{
"classname" "weapon_grenadelauncher"
"origin" "-200 -380 24"
}
{
"classname" "weapon_rocketlauncher"
"origin" "-150 -380 24"
}
{
"classname" "weapon_lightning"
"origin" "-100 -380 24"
}
{
"classname" "weapon_railgun"
"origin" "-50 -380 24"
"count" "3"
}
{
"classname" "weapon_plasmagun"
"origin" "50 -380 24"
"wait" "2"
"random" "1"
}
{
"classname" "weapon_bfg"
"origin" "100 -380 24"
}
{
"classname" "weapon_grapplinghook"
"origin" "150 -380 24"
}
{
"classname" "ammo_shells"
"origin" "-350 -330 24"
}
{
"classname" "ammo_bullets"
"origin" "-300 -330 24"
}
{
"classname" "ammo_grenades"
"origin" "-250 -330 24"
}
{
"classname" "ammo_cells"
"origin" "-200 -330 24"
"count" "7"
}
{
"classname" "ammo_lightning"
"origin" "-150 -330 24"
}
{
"classname" "ammo_rockets"
"origin" "-100 -330 24"
}
{
"classname" "ammo_slugs"
"origin" "-50 -330 24"
"team" "pick"
}
{
"classname" "ammo_bfg"
"origin" "50 -330 24"
"team" "pick"
}
{
"classname" "item_armor_shard"
"origin" "-200 380 24"
}
{
"classname" "item_armor_combat"
"origin" "-150 380 24"
}
{
"classname" "item_armor_body"
"origin" "-100 380 24"
"notteam" "1"
}
{
"classname" "item_health_small"
"origin" "100 380 24"
}
{
"classname" "item_health"
"origin" "150 380 24"
"notfree" "1"
}
{
"classname" "item_health_large"
"origin" "200 380 24"
}
{
"classname" "item_health_mega"
"origin" "250 380 24"
"targetname" "gift"
}
{
"classname" "item_health_mega"
"origin" "300 380 100"
"spawnflags" "1"
}
{
"classname" "item_quad"
"origin" "100 330 24"
}
{
"classname" "item_enviro"
"origin" "150 330 24"
"wait" "-1"
}
{
"classname" "item_haste"
"origin" "200 330 24"
"noglobalsound" "1"
}
{
"classname" "item_invis"
"origin" "250 330 24"
"gametype" "ffa tournament"
}
{
"classname" "item_regen"
"origin" "300 330 24"
}
{
"classname" "item_flight"
"origin" "350 330 24"
}
{
"classname" "holdable_teleporter"
"origin" "-100 330 24"
}
{
"classname" "holdable_medkit"
"origin" "-150 330 24"
}
{
"classname" "trigger_push"
"model" "*1"
"target" "apex"
}
{
"classname" "target_position"
"targetname" "apex"
"origin" "300 0 256"
}
{
"classname" "trigger_teleport"
"model" "*2"
"target" "arrival"
}
{
"classname" "misc_teleporter_dest"
"targetname" "arrival"
"origin" "0 0 48"
"angle" "90"
}
{
"classname" "func_door"
"model" "*3"
"team" "gate"
"angle" "180"
"speed" "200"
"wait" "1.5"
"dmg" "4"
}
{
"classname" "func_door"
"model" "*4"
"team" "gate"
"angle" "0"
"speed" "200"
"wait" "1.5"
}
{
"classname" "func_door"
"model" "*14"
"angle" "-2"
"health" "5"
"lip" "16"
"spawnflags" "4"
}
{
"classname" "func_plat"
"model" "*5"
"height" "96"
"speed" "150"
"dmg" "3"
}
{
"classname" "func_button"
"model" "*6"
"angle" "0"
"wait" "1"
"target" "relay1"
}
{
"classname" "target_relay"
"targetname" "relay1"
"targetShaderName" "textures/hall/lamp_off"
"targetShaderNewName" "textures/hall/lamp_on"
"target" "chain"
}
{
"classname" "target_delay"
"targetname" "chain"
"wait" "0.5"
"random" "0.2"
"target" "boom"
}
{
"classname" "target_speaker"
"targetname" "chain"
"origin" "480 232 64"
"noise" "sound/hall/click.wav"
}
{
"classname" "target_speaker"
"origin" "0 0 200"
"noise" "sound/hall/hum.wav"
"spawnflags" "1"
"wait" "4"
"random" "1"
}
{
"classname" "target_print"
"targetname" "chain"
"message" "The button is in"
"spawnflags" "4"
}
{
"classname" "target_print"
"targetname" "boom"
"message" "Fire in the hall"
}
{
"classname" "target_give"
"targetname" "chain"
"target" "gift"
}
{
"classname" "target_score"
"targetname" "chain"
"count" "2"
}
{
"classname" "shooter_rocket"
"targetname" "boom"
"origin" "0 0 350"
"target" "apex"
"random" "1"
}
{
"classname" "shooter_grenade"
"targetname" "boom"
"origin" "-100 0 350"
"angle" "90"
}
{
"classname" "shooter_plasma"
"targetname" "boom"
"origin" "100 0 350"
"angles" "60 270 0"
}
{
"classname" "target_laser"
"targetname" "boom"
"origin" "-400 -200 200"
"target" "apex"
"dmg" "3"
}
{
"classname" "trigger_multiple"
"model" "*7"
"targetname" "tock"
"target" "choice"
"wait" "2"
"random" "0.5"
}
{
"classname" "target_relay"
"targetname" "choice"
"target" "prize"
"spawnflags" "4"
}
{
"classname" "target_remove_powerups"
"targetname" "prize"
}
{
"classname" "target_teleporter"
"targetname" "prize"
"target" "arrival"
}
{
"classname" "target_kill"
"targetname" "prize"
}
{
"classname" "trigger_hurt"
"model" "*8"
"targetname" "boom"
"dmg" "15"
"spawnflags" "2"
}
{
"classname" "trigger_always"
"target" "starter"
}
{
"classname" "func_timer"
"targetname" "starter"
"wait" "3"
"random" "1"
"target" "tick"
}
{
"classname" "target_delay"
"targetname" "tick"
"wait" "1"
"target" "tock"
}
{
"classname" "target_push"
"targetname" "tock"
"origin" "0 200 16"
"target" "apex"
}
{
"classname" "target_location"
"origin" "-300 0 64"
"message" "Red Base"
"count" "1"
}
{
"classname" "target_location"
"origin" "300 0 64"
"message" "Blue Base"
"count" "4"
}
{
"classname" "target_location"
"origin" "0 0 64"
"message" "The Middle"
}
{
"classname" "misc_portal_surface"
"origin" "0 500 100"
"target" "cam"
}
{
"classname" "misc_portal_camera"
"targetname" "cam"
"origin" "200 200 200"
"target" "apex"
"spawnflags" "1"
}
{
"classname" "misc_portal_surface"
"origin" "0 -500 100"
}
{
"classname" "func_train"
"model" "*9"
"target" "c1"
"speed" "80"
"dmg" "5"
}
{
"classname" "path_corner"
"targetname" "c1"
"target" "c2"
"origin" "-300 -250 300"
}
{
"classname" "path_corner"
"targetname" "c2"
"target" "c3"
"origin" "300 -250 300"
"wait" "1"
}
{
"classname" "path_corner"
"targetname" "c3"
"target" "c4"
"origin" "300 250 300"
"speed" "160"
}
{
"classname" "path_corner"
"targetname" "c4"
"target" "c1"
"origin" "-300 250 300"
}
{
"classname" "func_rotating"
"model" "*10"
"noise" "sound/hall/whirr.wav"
"origin" "0 -200 150"
"speed" "90"
"dmg" "2"
}
{
"classname" "func_bobbing"
"model" "*11"
"origin" "-200 200 100"
"height" "48"
"speed" "3"
"phase" "0.25"
"spawnflags" "1"
}
{
"classname" "func_pendulum"
"model" "*12"
"origin" "200 200 300"
"speed" "25"
"team" "swing"
}
{
"classname" "func_static"
"model" "*13"
"light" "200"
"color" "1 0.5 0.25"
"model2" "models/hall/sign.md3"
}
{
"classname" "info_null"
"origin" "0 0 0"
}
{
"classname" "info_notnull"
"targetname" "spot"
"origin" "10 10 10"
}
{
"classname" "info_camp"
"origin" "20 20 20"
}
{
"classname" "light"
"origin" "0 0 380"
"light" "300"
}
{
"classname" "misc_model"
"origin" "0 0 0"
"model" "models/hall/crate.md3"
}
{
"classname" "func_group"
}
{
"classname" "item_botroam"
"origin" "0 0 32"
}
// What follows is here for its faults and its corners: things a map gets wrong, and keys
// few maps use.
/* A block of
   words between entities. */
{
"classname" "target_print"
"targetname" "chain"
"message" "Reds\nonly\xtoo"
"spawnflags" "1"
}
{
"classname" "target_print"
"targetname" "chain"
"message" "Blues only"
"spawnflags" "2"
}
{
"classname" "target_speaker"
"targetname" "chain"
"origin" "480 232 80"
"noise" "sound/hall/alarm.wav"
"spawnflags" "2"
}
{
"classname" "target_speaker"
"targetname" "prize"
"origin" "0 -432 64"
"noise" "sound/hall/zap.wav"
"spawnflags" "8"
}
{
"classname" "target_speaker"
"targetname" "chain"
"origin" "480 232 96"
"noise" "*falling1.wav"
}
{
"classname" "target_speaker"
"targetname" "chain"
"origin" "480 232 112"
"noise" "sound/hall/horn.wav"
"spawnflags" "4"
}
{
"classname" "trigger_multiple"
"model" "*7"
"wait" "1"
"random" "2"
"target" "spot"
}
{
"classname" "target_push"
"targetname" "prize"
"origin" "0 -432 16"
"target" "apex"
"spawnflags" "1"
}
{
"classname" "trigger_teleport"
"model" "*2"
"spawnflags" "1"
}
{
"classname" "target_laser"
"origin" "480 -480 300"
"target" "nowhere"
"angle" "-2"
"spawnflags" "1"
}
{
"classname" "misc_portal_surface"
"origin" "500 0 100"
"target" "nocam"
}
{
"classname" "misc_portal_surface"
"origin" "-500 0 100"
"target" "cam2"
}
{
"classname" "misc_portal_camera"
"targetname" "cam2"
"origin" "-200 200 200"
"angles" "10 45 0"
"roll" "20"
}
{
"classname" "shooter_plasma"
"targetname" "boom"
"origin" "0 100 350"
"angle" "-2"
}
{
"classname" "shooter_grenade"
"targetname" "boom"
"origin" "0 -100 350"
"angle" "-1"
"target" "nothing_named_so"
}
{
"classname" "item_health"
"origin" "530 0 24"
}
{
"classname" "func_train"
"model" "*9"
"speed" "10"
}
{
"classname" "func_train"
"model" "*9"
"target" "nowhere"
"spawnflags" "4"
}
{
"classname" "path_corner"
"origin" "0 0 200"
"target" "c1"
}
{
"classname" "target_relay"
"targetname" "chain"
"target" "chain_end"
}
{
"classname" "target_delay"
"targetname" "chain_end"
"delay" "1"
"target" "spot"
}
{
"classname" "func_timer"
"wait" "5"
"random" "6"
"target" "spot"
"spawnflags" "1"
}
{
"classname" "target_kill"
"targetname" "tock"
}
{
"classname" "target_score"
"targetname" "prize"
}
{
"classname" "hall_thing_nobody_knows"
"origin" "0 0 32"
}
{
"classname" "func_button"
"model" "*15"
"angle" "180"
"health" "5"
"target" "tock"
}
{
"classname" "trigger_multiple"
"model" "*8"
"wait" "-1"
"target" "bonus"
}
{
"classname" "item_health_mega"
"origin" "100 -432 24"
"targetname" "bonus"
}
{
"classname" "target_laser"
"origin" "-480 -480 200"
"angle" "45"
}
{
"classname" "func_bobbing"
"model" "*11"
"origin" "350 -250 62"
"height" "50"
"speed" "4"
"team" "swing"
"targetname" "sway"
}
)";

// THE PLANS.

}  // namespace

// THE HALL.

std::unique_ptr<Q3ScenarioHall> q3_scenario_hall(std::string* error) {
  auto out = std::make_unique<Q3ScenarioHall>();
  std::vector<uint8_t> bytes;
  std::string why;
  if (!br::write_brush_world(hall(), &bytes, &why) || !br::read_bsp(bytes, &out->map, &why)) {
    if (error) *error = why;
    return nullptr;
  }
  out->tracer = std::make_unique<br::BrushTracer>(out->map);
  return out;
}

std::string_view q3_scenario_entities() { return kEntities; }

bool q3_scenario_hall_file(std::vector<uint8_t>& out, std::string* error) {
  br::BrushWorld world = hall();
  std::vector<br::Entity> entities;
  if (!br::parse_entities(kEntities, &entities, error)) return false;
  for (br::Entity& e : entities) {
    if (e.get("classname") != "worldspawn") world.entities.push_back(std::move(e));
  }
  return br::write_brush_world(world, &out, error, br::Family::v46);
}

}  // namespace shooters_edge::server
