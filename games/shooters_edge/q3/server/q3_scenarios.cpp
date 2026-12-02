// The recorded matches of Quake III Arena's rules (q3_scenarios.hpp): the hall, its entities, the
// scripted players, each scenario's plan, the run that plays the server's part, the hash.
//
// ge:summary Quake III Arena's rules' recorded matches: the hall, the plans, the run, the hash
// ge:keywords q3 q3-game scenarios hall plan scripted-players fight walk-to wander restart
// ge:keywords next-map kick recording fold
// ge:skill shooter classic testing
// ge:test tests/shooters_edge_q3_scenarios_test.cpp
#include "shooters_edge/q3/server/q3_scenarios.hpp"

#include <algorithm>
#include <cstdio>
#include <span>

#include "brush/read.hpp"
#include "brush/write.hpp"
#include "core/libm/libm.hpp"
#include "shooters_edge/q3/server/q3_brush_collide.hpp"
#include "shooters_edge/q3/server/q3_rules.hpp"
#include "shooters_edge/q3/server/q3_text.hpp"

namespace shooters_edge::server {

namespace {

namespace br = ge::brush;

Q3HostAction act(Q3HostAction::Kind kind, int32_t client = 0, std::string text = {}) {
  Q3HostAction a;
  a.kind = kind;
  a.client = client;
  a.text = std::move(text);
  return a;
}
Q3HostAction frame_at(int32_t time) {
  Q3HostAction a;
  a.time = time;
  return a;
}
Q3HostAction start_at(int32_t time, uint32_t seed, bool restart) {
  Q3HostAction a = act(Q3HostAction::start);
  a.time = time;
  a.seed = seed;
  a.flag = restart;
  return a;
}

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
  m.push_back(box(150, -150, 0, 214, -86, 160));                 // a pillar
  m.push_back(box(-512, 384, 0, -384, 512, 96, gc::kQ3Water));   // a pool in the north-west corner
  m.push_back(box(384, 384, 0, 512, 512, 24, gc::kQ3Lava));      // lava in the north-east
  m.push_back(box(384, -512, 0, 512, -384, 24, gc::kQ3Slime));   // slime in the south-east
  // Nothing dropped lies in the south-west corner; a post hangs in a slab's way.
  m.push_back(box(-512, -512, 0, -384, -384, 64, static_cast<int32_t>(gc::kQ3NoDrop)));
  m.push_back(box(-262, 190, 150, -252, 210, 384));
  const int32_t field = gc::kQ3Trigger;
  w.models[1].push_back(box(400, -32, 0, 464, 32, 16, field));     // the pad's field
  w.models[2].push_back(box(-464, -32, 0, -400, 32, 64, field));   // the teleporter's
  w.models[3].push_back(box(-64, 440, 0, 0, 456, 128));            // a door's two leaves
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

// A scenario's timed lines. `client` -1: the server's console. A line starting with "+" is the
// stage's own: "+join Name\more\info" ("+local": from the server's own machine), "+info
// \whole\info", "+leave", "+walk x y z frames", "+hold weapon buttons frames" (0 and -1: as
// his plan has them), "+peace frames" (nobody fires unless a hold has him).
struct Row {
  int frame;
  int client;
  const char* line;
};

void run_rows(Q3Stage& s, std::span<const Row> rows) {
  for (const Row& r : rows) {
    if (r.frame != s.frame) continue;
    const std::string_view line = r.line;
    if (line.starts_with("+join ") || line.starts_with("+local ")) {
      const std::string_view rest = line.substr(line.find(' ') + 1);
      const size_t cut = rest.find('\\');
      s.join(r.client, rest.substr(0, cut), cut == rest.npos ? std::string_view{} : rest.substr(cut),
             line[1] == 'l');
    } else if (line.starts_with("+hold ")) {
      const std::vector<std::string_view> w = q3_split_words(line);
      s.hold_weapon[r.client] = q3_read_int(w[1]);
      s.hold_buttons[r.client] = q3_read_int(w[2]);
      s.hold_until[r.client] = s.frame + q3_read_int(w[3]);
    } else if (line.starts_with("+peace ")) {
      s.peace_until = s.frame + q3_read_int(line.substr(7));
    } else if (line.starts_with("+info ")) {
      s.retell(r.client, line.substr(6));
    } else if (line == "+leave") {
      s.leave(r.client);
    } else if (line.starts_with("+walk ")) {
      const std::vector<std::string_view> w = q3_split_words(line);
      s.errand[r.client] = sh::Vec3f{q3_read_float(w[1]), q3_read_float(w[2]), q3_read_float(w[3])};
      s.errand_until[r.client] = s.frame + q3_read_int(w[4]);
    } else if (r.client < 0) {
      s.console(line);
    } else {
      s.type(r.client, line);
    }
  }
}

// What a player's hand is made to hold, over whatever his plan set.
void hold(Q3Stage& s) {
  for (int n = 0; n < gc::kQ3MaxClients; ++n) {
    if (s.frame < s.peace_until) s.held[n].buttons &= ~gc::kQ3ButtonAttack;
    if (s.frame >= s.hold_until[n]) continue;
    if (s.hold_weapon[n]) s.held[n].weapon = static_cast<uint8_t>(s.hold_weapon[n]);
    if (s.hold_buttons[n] >= 0) s.held[n].buttons = s.hold_buttons[n];
  }
}

// Everyone in the match does his errand while he has one (a watcher flies it), and fights
// otherwise.
void play(Q3Stage& s, std::span<const Row> rows) {
  run_rows(s, rows);
  for (int n = 0; n < gc::kQ3MaxClients; ++n) {
    if (!s.in(n)) continue;
    const bool watching = s.game->clients[n].sess.team == gc::kQ3TeamSpectator;
    if (s.frame < s.errand_until[n] && (watching || s.alive(n)))
      s.walk_to(n, s.errand[n]);
    else
      s.fight(n);
  }
  hold(s);
}

constexpr Row kFreeForAll[] = {
    {1, 0, "+join Anna"},
    {1, 1, "+join Bo\\handicap\\70\\cg_predictItems\\1"},
    {3, 2, "+join ^1Cy^4an  the   ^2Red\\model\\visor/blue\\headmodel\\visor"},
    {10, 3, "+join Dee\\team\\s"},
    {12, 0, "give all"},
    {12, 1, "give all"},
    {14, 2, "give all"},
    {40, 4, "+join Eve"},
    {60, 3, "follow 0"},
    {100, 3, "follownext"},
    {140, 3, "followprev"},
    {150, 0, "say well met"},
    {180, 3, "team f"},
    {200, 0, "setviewpos 432 0 24 180"},
    {230, 4, "give all"},
    {260, 1, "setviewpos -432 0 24 0"},
    {300, 1,
     "+info \\name\\  Bo   the    2nd \\ip\\10.0.0.2:27960\\handicap\\50\\teamoverlay\\1"
     "\\cg_predictItems\\1"},
    {310, 4, "kill"},
    {320, 2, "setviewpos 0 400 24 90"},
    {380, 0, "setviewpos -268 332 40 0"},
    {440, 1, "setviewpos 470 232 24 0"},
    {500, 2, "setviewpos 0 -432 24 0"},
    {560, 4, "setviewpos 232 -432 24 0"},
    {620, 0, "setviewpos -448 448 60 0"},
    {680, 1, "setviewpos 448 448 30 0"},
    {700, 2, "setviewpos -370 -380 24 0"},
    {700, 2, "+walk 200 -380 24 160"},
    {760, 3, "setviewpos -370 -330 24 0"},
    {760, 3, "+walk 100 -330 24 140"},
    {820, 4, "setviewpos -220 380 24 0"},
    {820, 4, "+walk 320 380 24 160"},
    {900, 0, "setviewpos 80 330 24 0"},
    {900, 0, "+walk 370 330 24 120"},
    {960, 1, "setviewpos -80 330 24 180"},
    {960, 1, "+walk -170 330 24 60"},
    {1000, 4, "+leave"},
    {1040, 2, "setviewpos 448 -448 30 0"},
    {1100, 4, "+join Eve again"},
    {1150, 0, "setviewpos -470 -168 24 180"},
    {1200, 1, "kill"},
    {1260, 2, "setviewpos 470 232 24 0"},
    {1300, 3, "team s"},
    {1340, 3, "follow Anna"},
    {1400, 0, "setviewpos 432 0 24 180"},
};
void plan_free_for_all(Q3Stage& s) { play(s, kFreeForAll); }

constexpr Row kLimit[] = {
    {1, 0, "+join Anna"},  {1, 1, "+join Bo"},    {2, 2, "+join Cy"},    {6, 0, "give all"},
    {6, 1, "give all"},    {6, 2, "give all"},    {300, 0, "give all"},  {300, 1, "give all"},
    {300, 2, "give all"},  {700, 0, "give all"},  {700, 1, "give all"},  {700, 2, "give all"},
    {1100, 0, "give all"}, {1100, 1, "give all"}, {1100, 2, "give all"},
};
void plan_limit(Q3Stage& s) {
  play(s, kLimit);
  // The leader crows now and then.
  if (s.frame % 90 == 0 && s.in(0)) s.type(0, "vtaunt");
}

constexpr Row kDuel[] = {
    {1, 0, "+join Anna"},        {2, 1, "+join Bo"},       {20, 2, "+join Cy"},
    {30, 0, "give all"},         {30, 1, "give all"},      {200, 3, "+join Dee"},
    {260, 0, "give all"},        {260, 1, "give all"},     {400, 2, "follow1"},
    {210, 3, "+hold 0 0 60"},    {212, 3, "team follow2"}, {250, 2, "+hold 0 0 40"},
    {252, 2, "team follow1"},
    {419, 3, "+hold 0 0 60"},    {420, 3, "team follow2"},    {500, 0, "give all"},     {500, 1, "give all"},
    {700, 3, "team scoreboard"}, {760, 3, "team s"},       {800, 0, "give all"},
    {800, 1, "give all"},        {800, 2, "give all"},     {1100, 0, "give all"},
    {1100, 1, "give all"},       {1100, 2, "give all"},    {1100, 3, "give all"},
    {1500, 0, "give all"},       {1500, 1, "give all"},    {1500, 2, "give all"},
    {1500, 3, "give all"},       {1700, 1, "team s"},      {1900, 1, "team f"},
    {600, 2, "team follow1"},    {640, 3, "team follow2"}, {2000, 0, "+leave"},
    {2060, 0, "+join Anna"},     {2100, 1, "+leave"},
};
void plan_duel(Q3Stage& s) {
  play(s, kDuel);
  // Once, the one behind walks out of a match under way, and comes back to wait his turn.
  constexpr std::string_view kNames[] = {"Anna", "Bo", "Cy", "Dee"};
  const Q3Level& level = s.game->level;
  const bool under_way = !level.warmup_time && !level.intermission_time &&
                         level.playing_clients == 2 && s.frame > 1150;
  if (under_way && s.once(1)) {
    s.kept = level.sorted_clients[1];
    s.kept_frame = s.frame + 50;
    for (int n = 0; n < gc::kQ3MaxClients; ++n)
      if (s.in(n) && !s.alive(n)) s.type(n, "follow " + std::to_string(s.kept));
    s.leave(s.kept);
  }
  if (s.kept >= 0 && s.frame == s.kept_frame) s.join(s.kept, kNames[s.kept]);
}

constexpr Row kTeams[] = {
    {1, 0, "+join Anna"},
    {1, 1, "+join Bo"},
    {2, 2, "+join Cy"},
    {2, 3, "+join Dee\\teamoverlay\\1"},
    {4, 0, "team red"},
    {5, 1, "team b"},
    {8, 0, "give all"},
    {8, 1, "give all"},
    {8, 2, "give all"},
    {8, 3, "give all"},
    {30, 4, "+join Eve\\teamoverlay\\1"},
    {60, 0, "say_team hold the middle"},
    {70, 1, "tell 0 good luck"},
    {80, 2, "vsay_team defend"},
    {90, 3, "teamtask 3"},
    {120, 0, "callteamvote leader Anna"},
    {130, 2, "teamvote yes"},
    {140, 3, "teamvote no"},
    {200, 1, "team red"},
    {300, 1, "team blue"},
    {360, 0, "gc 1 2"},
    {420, 2, "vtell 0 thanks"},
    {480, 3, "vosay cheers"},
    {540, 4, "team s"},
    {600, 4, "team"},
    {640, 4, "team auto"},
    {700, 0, "give all"},
    {700, 1, "give all"},
    {700, 2, "give all"},
    {700, 3, "give all"},
    {900, -1, "forceteam 2 spectator"},
    {940, -1, "forceteam Cy red"},
    {150, 1, "vtaunt"},
    {450, 0, "vtaunt"},
    {650, 2, "vtaunt"},
    {850, 3, "vtaunt"},
    {1000, 0, "callteamvote leader 9"},
    {1001, 0, "callteamvote leader 77"},
    {1002, 0, "callteamvote leader Zed"},
    {1003, 0, "callteamvote kick Bo"},
    {1004, 0, "callteamvote leader Anna"},
    {1005, 2, "callteamvote leader Cy"},
    {1006, 2, "teamvote yes"},
    {1010, 0, "callteamvote leader Cy"},
    {1011, 2, "teamvote no"},
    {1020, 0, "levelshot"},
    {1050, 1, "team red"},
    {1051, 3, "team red"},
    {1052, 4, "team red"},
    {1160, 1, "team blue"},
    {1161, 3, "team blue"},
    {1162, 4, "team blue"},
    {1163, 0, "team blue"},
    {1164, 2, "team blue"},
};
void plan_teams(Q3Stage& s) { play(s, kTeams); }

constexpr Row kFlags[] = {
    {1, 0, "+join Anna\\teamoverlay\\1"},
    {1, 1, "+join Bo\\teamoverlay\\1"},
    {2, 2, "+join Cy"},
    {2, 3, "+join Dee"},
    {4, 0, "team red"},
    {4, 1, "team blue"},
    {5, 2, "team red"},
    {5, 3, "team blue"},
    {10, 0, "give all"},
    {10, 1, "give all"},
    {10, 2, "give all"},
    {10, 3, "give all"},
    {900, 0, "give all"},
    {900, 1, "give all"},
    {900, 2, "give all"},
    {900, 3, "give all"},
    {1800, 2, "team blue"},
    {1900, 2, "team red"},
};
// The first of each side goes for the other side's flag and brings it home; the rest fight.
void plan_flags(Q3Stage& s) {
  run_rows(s, kFlags);
  const sh::Vec3f red_base{-300, 0, 24}, blue_base{300, 0, 24};
  // Once, a side walks out while a later match counts down, and comes back when it may.
  constexpr int kBlues[] = {1, 3};
  if (s.game->level.warmup_time > 0 && s.frame > 100 && s.once(8)) {
    for (const int n : kBlues) s.type(n, "team s");
    s.kept_frame = s.frame + 110;
  }
  if (s.frame == s.kept_frame)
    for (const int n : kBlues) s.type(n, "team blue");
  for (int n = 0; n < gc::kQ3MaxClients; ++n) {
    if (!s.in(n)) continue;
    const Q3Client& c = s.game->clients[n];
    const bool red = c.sess.team == gc::kQ3TeamRed;
    if (n > 1 || !s.alive(n) || (!red && c.sess.team != gc::kQ3TeamBlue)) {
      s.fight(n);
      continue;
    }
    if (s.frame < s.errand_until[n]) {
      s.walk_to(n, s.errand[n]);
      continue;
    }
    // The one who died in the lava keeps to his base while his flag lies there.
    if (n == s.kept && s.frame < s.peace_until) {
      s.walk_to(n, red ? red_base : blue_base);
      continue;
    }
    const bool carries = q3_carried_flag(c.ps) != 0;
    // Once each, in a match under way: a carrier uses a teleporter he is given; one gives up,
    // his flag going home without him; and one walks into the lava, everyone standing by while
    // his flag lies there its time.
    const Q3Level& level = s.game->level;
    const bool staged = carries && !level.warmup_time && !level.intermission_time;
    if (staged && s.once(1)) {
      s.type(n, "give Personal Teleporter");
      s.hold_weapon[n] = 0;
      s.hold_buttons[n] = gc::kQ3ButtonUseHoldable;
      s.hold_until[n] = s.frame + 6;
    } else if (staged && s.frame > 600 && s.once(2)) {
      s.type(n, "kill");
    } else if (staged && s.frame > 1000 && s.once(4)) {
      s.type(n, "setviewpos 448 448 24 0");
      for (int m = 0; m < gc::kQ3MaxClients; ++m) {
        const bool reds = s.game->clients[m].sess.team == gc::kQ3TeamRed;
        s.errand[m] = m == n ? sh::Vec3f{448, 448, 24} : reds ? red_base : blue_base;
        s.errand_until[m] = s.frame + (m == n ? 100 : 700);
      }
      s.peace_until = s.frame + 700;
      s.kept = n;
    }
    s.walk_to(n, carries == red ? red_base : blue_base);
  }
  hold(s);
}

constexpr Row kWords[] = {
    {1, 0, "+local Anna"},
    {1, 1, "+join \\password\\guess"},
    {2, 1, "+join \\password\\sesame"},
    {3, 2, "+join ^^^1^2   Cy^7^7\\password\\sesame"},
    {4, 3, "+join 0123456789012345678901234567890123456789\\password\\sesame"},
    {6, 0, "give all"},
    {7, 0, "god"},
    {8, 0, "noclip"},
    {9, 0, "notarget"},
    {10, 0, "where"},
    {11, 0, "score"},
    {13, 0, "setviewpos 1 2"},
    {14, 0, "stats"},
    {15, 0, "dance all night"},
    {20, 0, "callvote"},
    {21, 0, "callvote teleport me"},
    {22, 0, "callvote kick Cy;quit"},
    {23, 0, "callvote g_gametype 9"},
    {24, 0, "callvote timelimit 5"},
    {25, 1, "callvote fraglimit 9"},
    {26, 1, "vote y"},
    {27, 2, "vote no"},
    {28, 3, "vote 1"},
    {29, 0, "vote yes"},
    {100, 1, "callvote fraglimit 9"},
    {101, 0, "vote yes"},
    {102, 2, "vote yes"},
    {120, 1, "callvote timelimit 7"},
    {121, 0, "vote no"},
    {122, 2, "vote no"},
    {180, 2, "callvote map hall2"},
    {181, 0, "vote no"},
    {182, 1, "vote no"},
    {183, 3, "vote no"},
    {250, 3, "callvote nextmap"},
    {260, 0, "callvote clientkick 3"},
    {300, 0, "say"},
    {301, 0, "say \"quoted words here\""},
    {302, 0, "tell 9 nobody"},
    {303, 0, "tell x nobody"},
    {304, 0, "tell 1"},
    {305, 0, "tell 1 a b  c"},
    {306, 1, "vsay hello"},
    {307, 1, "vtaunt"},
    {308, 1, "vtell 0 hi"},
    {309, 1, "votell 0 hi"},
    {310, 1, "vosay_team hi"},
    {311, 2, "gc 0 1"},
    {312, 2, "gc 9 9"},
    {313, 2, "teamtask 2"},
    {314, 2, "callteamvote leader 0"},
    {315, 2, "teamvote yes"},
    {320, 2, "follow"},
    {321, 2, "follow 2"},
    {322, 2, "follow nobody"},
    {323, 2, "follow 0"},
    {324, 2, "follow 99"},
    {325, 2, "follow 7"},
    {326, 2, "follow \x1b" "qanna"},
    {330, 2, "follownext"},
    {331, 2, "followprev"},
    {340, 2, "team"},
    {341, 2, "team free"},
    {342, 2, "team q"},
    {890, 2, "team scoreboard"},
    {892, 2, "+info \\name\\Cy\\ip\\10.0.0.3:27960\\password\\sesame\\rate\\9000"},
    {400, -1, "addip 10.0.0.9"},
    {401, -1, "addip 10.0.*.2"},
    {402, -1, "addip nonsense"},
    {403, -1, "listip"},
    {404, -1, "removeip 10.0.0.9"},
    {405, -1, "removeip 1.2.3.4"},
    {406, -1, "entitylist"},
    {407, -1, "forceteam"},
    {408, -1, "forceteam 77 red"},
    {409, -1, "forceteam Anna s"},
    {410, -1, "forceteam 0 f"},
    {411, -1, "say the server speaks"},
    {412, -1, "status of things"},
    {420, 4, "+join Eve\\password\\sesame"},
    {430, -1, "removeip 10.0.*.2"},
    {440, 4, "+join Eve\\password\\sesame"},
    {500, 4, "kill"},
    {600, 0, "give health"},
    {601, 0, "give weapons"},
    {602, 0, "give ammo"},
    {603, 0, "give armor"},
    {604, 0, "give excellent"},
    {605, 0, "give impressive"},
    {606, 0, "give gauntletaward"},
    {607, 0, "give defend"},
    {608, 0, "give assist"},
    {609, 0, "give Quad Damage"},
    {610, 0, "give no such thing"},
    {611, 0, "give Railgun"},
    {700, 1, "+info \\name\\\\ip\\10.0.0.2:27960\\password\\sesame"},
    {710, 1, "+info \\name\\Bo\\ip\\10.0.0.2:27960\\password\\sesame\\handicap\\5\\cg_predictItems\\1"},
    {720, 1, "+info \\name\\Bo\\ip\\10.0.0.2:27960\\handicap\\500"},
    {800, 3, "+leave"},
    {880, 2, "callvote g_gametype 3"},
    {881, 0, "callvote nextmap"},
    {882, 0, "vote no"},
    {1100, 0, "levelshot"},
};
// Everyone drifts; nobody is told to do anything from frame 900 on, so the idle are put out.
void plan_words(Q3Stage& s) {
  run_rows(s, kWords);
  for (int n = 0; n < gc::kQ3MaxClients; ++n) {
    if (!s.in(n)) continue;
    if (s.frame < 900 || n == 0)
      s.wander(n);
    else
      s.held[n] = {};
  }
  hold(s);
}

constexpr Row kTricks[] = {
    {1, 0, "+local Anna"},
    {1, 1, "+join Bo"},
    {2, 2, "+join Cy"},
    {2, 3, "+join Dee"},
    {6, 0, "give all"},
    {6, 1, "give all"},
    {6, 2, "give all"},
    {6, 3, "give all"},
    {50, 2, "+info \\name\\Cy;x\\ip\\10.0.0.3:27960"},
    // The hook thrown and held.
    {8, 0, "give Grappling Hook"},
    {30, 1, "vsay hello there"},
    {60, 0, "+hold 10 1 90"},
    {160, 0, "+hold 10 1 60"},
    // A fist against one who stands still, and the hook thrown at them and let go.
    {170, -1, "+peace 230"},
    {250, 0, "give Grappling Hook"},
    {250, 0, "god"},
    {330, 0, "god"},
    {236, 3, "+walk 400 400 24 110"},
    {250, 0, "setviewpos -80 -300 24 0"},
    {250, 0, "+walk -80 -300 24 100"},
    {252, 0, "+hold 10 1 60"},
    {312, 0, "+hold 10 0 10"},
    {240, 1, "setviewpos 0 -300 24 0"},
    {240, 2, "setviewpos 44 -300 24 180"},
    {240, 1, "+walk 44 -300 24 160"},
    {240, 1, "+hold 1 1 160"},
    {240, 2, "+walk 44 -300 24 160"},
    {240, 2, "+hold 0 0 160"},
    // Nobody fires while one stays under water until it kills.
    {400, -1, "+peace 490"},
    {420, 3, "setviewpos -448 448 30 0"},
    {420, 3, "+walk -448 448 24 470"},
    {420, 3, "+hold 0 0 470"},
    // What is carried is used.
    {440, 0, "give Personal Teleporter"},
    {442, 0, "+hold 0 4 4"},
    {470, 0, "give Medkit"},
    {472, 0, "+hold 0 4 4"},
    // A long way down.
    {500, 1, "setviewpos 0 300 350 0"},
    {500, 1, "+hold 0 0 40"},
    // One rides the lift up and stays; another stands under it when it comes down.
    {560, 0, "setviewpos -268 332 140 0"},
    {560, 0, "+walk -268 332 140 70"},
    {560, 0, "+hold 0 0 70"},
    {610, 1, "setviewpos -268 332 24 0"},
    {610, 1, "+walk -268 332 24 140"},
    {610, 1, "+hold 0 0 140"},
    // One under a slab that comes down; one rides a slab into a post.
    {700, 2, "setviewpos 350 -250 24 0"},
    {700, 2, "+walk 350 -250 24 120"},
    {700, 2, "+hold 0 0 120"},
    {760, 0, "setviewpos -200 200 140 180"},
    {760, 0, "+walk -257 200 140 120"},
    {760, 0, "+hold 0 0 120"},
    // One dies beside the corner where nothing may lie, what he held thrown into it; then one
    // dies in it.
    {826, 2, "give all"},
    {828, 1, "setviewpos -448 -448 24 0"},
    {828, 1, "+walk -448 -448 24 40"},
    {828, 1, "+hold 0 0 40"},
    {828, 2, "setviewpos -340 -448 24 180"},
    {828, 2, "+walk -340 -448 24 30"},
    {828, 2, "+hold 5 0 30"},
    {850, 2, "kill"},
    {856, 1, "kill"},
    // One stands in the doorway while the others fight on.
    {895, 2, "setviewpos 0 448 24 270"},
    {895, 2, "+walk 0 448 24 95"},
    {895, 2, "+hold 0 0 95"},
    // A watcher flies at the shut door, and into the teleporter.
    {999, 3, "+hold 0 0 132"},
    {1000, 3, "team s"},
    {1010, 3, "setviewpos 0 380 40 90"},
    {1010, 3, "+walk 0 480 40 60"},
    {1080, 3, "setviewpos -480 0 24 0"},
    {1080, 3, "+walk -432 0 24 40"},
    {1130, 3, "team f"},
    {1140, -1, "say the server speaks to all"},
    {1141, -1, "status please"},
    {1142, -1, "addip"},
    {1143, -1, "removeip"},
    // Votes that pass: a player put out, the match started again, the next map.
    {1200, 0, "callvote kick Dee"},
    {1201, 1, "vote yes"},
    {1202, 2, "vote yes"},
    {1300, 3, "+join Dee"},
    {1320, 1, "callvote map_restart"},
    {1321, 0, "vote yes"},
    {1322, 2, "vote yes"},
    {1323, 3, "vote yes"},
    {1500, 2, "callvote nextmap"},
    {1501, 0, "vote yes"},
    {1502, 1, "vote yes"},
    {1503, 3, "vote yes"},
};
void plan_tricks(Q3Stage& s) { play(s, kTricks); }

Q3Settings with(void (*change)(Q3Settings&)) {
  Q3Settings set;
  set.cheats = true;
  set.map_name = "hall";
  change(set);
  return set;
}

}  // namespace

// THE STAGE.

bool Q3Stage::alive(int n) const {
  const Q3Client& c = game->clients[n];
  return in(n) && c.sess.team != gc::kQ3TeamSpectator && c.ps.stats[gc::kQ3StatHealth] > 0;
}

void Q3Stage::join(int n, std::string_view name, std::string_view more, bool local) {
  const std::string from = local ? "localhost" : "10.0.0." + std::to_string(n + 1) + ":27960";
  info[n] = "\\name\\" + std::string(name) + "\\ip\\" + from + std::string(more);
  held[n] = {};
  held[n].weapon = gc::kQ3Machinegun;
  Q3HostAction ask = act(Q3HostAction::connect, n, info[n]);
  ask.flag = true;
  queue->push_back(std::move(ask));
  queue->push_back(act(Q3HostAction::begin, n));
}

void Q3Stage::retell(int n, std::string_view info_text) {
  info[n] = std::string(info_text);
  queue->push_back(act(Q3HostAction::user_info, n, info[n]));
}

void Q3Stage::leave(int n) { queue->push_back(act(Q3HostAction::disconnect, n)); }

void Q3Stage::type(int n, std::string_view line) {
  queue->push_back(act(Q3HostAction::typed, n, std::string(line)));
}

void Q3Stage::console(std::string_view line) {
  queue->push_back(act(Q3HostAction::console, 0, std::string(line)));
}

int Q3Stage::nearest_foe(int n) const {
  const bool sides = game->set.game_type >= gc::kQ3GameTeam;
  const int32_t mine = game->clients[n].sess.team;
  int best = -1;
  float nearest = 0;
  for (int i = 0; i < game->level.max_clients; ++i) {
    if (i == n || !alive(i) || (sides && game->clients[i].sess.team == mine)) continue;
    const float far = sh::length(at(i) - at(n));
    if (best >= 0 && far >= nearest) continue;
    best = i;
    nearest = far;
  }
  return best;
}

void Q3Stage::look_at(int n, sh::Vec3f point, float noise) {
  const gc::Q3PlayerState& ps = game->clients[n].ps;
  sh::Vec3f eye = at(n);
  eye.z += static_cast<float>(ps.view_height);
  sh::Vec3f angles = gc::q3_to_angles(point - eye);
  angles.x += rng.spread() * noise * 0.5f;
  angles.y += rng.spread() * noise;
  held[n].angles[0] = (gc::q3_angle_to_short(angles.x) - ps.delta_angles[0]) & 65535;
  held[n].angles[1] = (gc::q3_angle_to_short(angles.y) - ps.delta_angles[1]) & 65535;
}

namespace {

// A held command's buttons and moves cleared, its view and weapon kept.
void rest(gc::Q3Command& cmd) {
  cmd.buttons = 0;
  cmd.forward_move = cmd.right_move = cmd.up_move = 0;
}

}  // namespace

void Q3Stage::wander(int n) {
  gc::Q3Command& cmd = held[n];
  cmd.up_move = 0;
  if ((frame + n * 7) % 20 != 0) return;
  constexpr int8_t kPush[] = {127, 127, 0, -127};
  cmd.forward_move = kPush[rng.next() % 4];
  cmd.right_move = kPush[1 + rng.next() % 3];
  const int32_t leap = rng.next() % 12;
  cmd.up_move = leap == 0 ? 127 : leap == 1 ? -127 : 0;
  cmd.angles[0] = gc::q3_angle_to_short(rng.spread() * 30);
  cmd.angles[1] = rng.next() * 2;
  const int32_t press = rng.next() % 20;
  cmd.buttons = press < 6    ? gc::kQ3ButtonAttack
                : press == 6 ? gc::kQ3ButtonGesture
                : press == 7 ? gc::kQ3ButtonUseHoldable
                : press == 8 ? gc::kQ3ButtonWalking
                             : 0;
  if (rng.next() % 4 == 0) cmd.weapon = static_cast<uint8_t>(1 + rng.next() % 9);
}

void Q3Stage::fight(int n) {
  const Q3Client& c = game->clients[n];
  gc::Q3Command& cmd = held[n];
  if (c.sess.team == gc::kQ3TeamSpectator) return wander(n);
  rest(cmd);
  if (c.ps.stats[gc::kQ3StatHealth] <= 0 || game->level.intermission_time) {
    // The dead press to come back; between maps a press says ready.
    if (frame & 1) cmd.buttons = gc::kQ3ButtonAttack;
    return;
  }
  if ((frame + n * 37) % 120 == 0) cmd.weapon = static_cast<uint8_t>(1 + rng.next() % 9);
  const int foe = nearest_foe(n);
  if (foe < 0) return wander(n);
  look_at(n, at(foe), 5);
  const float far = sh::length(at(foe) - at(n));
  cmd.forward_move = far > 220 ? 127 : far < 120 ? -127 : 0;
  cmd.right_move = ((frame / 30 + n) & 1) ? 127 : -127;
  if (rng.next() % 24 == 0) cmd.up_move = 127;
  if (rng.next() % 5) cmd.buttons |= gc::kQ3ButtonAttack;
}

void Q3Stage::walk_to(int n, sh::Vec3f point) {
  gc::Q3Command& cmd = held[n];
  rest(cmd);
  const sh::Vec3f way = point - at(n);
  const double push = way.x * way.x + way.y * way.y < 64 ? 0.0 : 127.0;  // there: he stands
  const int foe = nearest_foe(n);
  if (foe < 0) {
    look_at(n, point, 0);
    cmd.forward_move = static_cast<int8_t>(push);
    return;
  }
  // Looking at the foe, the push is split between forward and sideways by the angle between
  // the two headings.
  look_at(n, at(foe), 5);
  const float turn = gc::q3_yaw_of(way) - gc::q3_yaw_of(at(foe) - at(n));
  const double radians = static_cast<double>(turn) * 3.14159265358979323846 / 180.0;
  cmd.forward_move = static_cast<int8_t>(push * ge::core::libm::cos(radians));
  cmd.right_move = static_cast<int8_t>(-push * ge::core::libm::sin(radians));
  if (rng.next() % 3) cmd.buttons |= gc::kQ3ButtonAttack;
}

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

const std::vector<Q3Scenario>& q3_scenarios() {
  static const std::vector<Q3Scenario> all = {
      {"free-for-all", with([](Q3Settings& s) { s.frag_limit = 0; }), 11, 1500, plan_free_for_all},
      {"limit", with([](Q3Settings& s) {
         s.frag_limit = 3;
         s.force_respawn = 2;
         s.quad_factor = 4;
         s.weapon_respawn = 2;
         s.dm_flags = kQ3DfNoFalling;
         s.pmove_fixed = true;
         s.cheats = false;
       }),
       23, 1700, plan_limit},
      {"duel", with([](Q3Settings& s) {
         s.game_type = gc::kQ3GameTournament;
         s.frag_limit = 2;
         s.do_warmup = true;
         s.warmup = 4;
       }),
       37, 2200, plan_duel},
      {"teams", with([](Q3Settings& s) {
         s.game_type = gc::kQ3GameTeam;
         s.friendly_fire = true;
         s.time_limit = 1;
         s.frag_limit = 0;
         s.team_force_balance = 1;
         s.smooth_clients = false;
       }),
       41, 1500, plan_teams},
      {"flags", with([](Q3Settings& s) {
         s.game_type = gc::kQ3GameCaptureTheFlag;
         s.capture_limit = 3;
         s.team_auto_join = true;
         s.speed = 400;
         s.gravity = 600;
         s.knockback = 1500;
         s.do_warmup = true;
         s.warmup = 3;
       }),
       53, 2400, plan_flags},
      {"words", with([](Q3Settings& s) {
         s.frag_limit = 0;
         s.password = "sesame";
         s.max_game_clients = 3;
         s.inactivity = 6;
         s.motd = "mind the lava";
       }),
       67, 1500, plan_words},
      {"tricks", with([](Q3Settings& s) {
         s.frag_limit = 0;
         s.dedicated = true;
         s.synchronous_clients = true;
         s.blood = false;
         s.force_respawn = 3;
         s.next_map = "hall";
       }),
       79, 1700, plan_tricks},
  };
  return all;
}

// THE RUN.

std::vector<std::string_view> q3_split_words(std::string_view line) {
  std::vector<std::string_view> out;
  size_t at = 0;
  while (at < line.size()) {
    if (line[at] == ' ') {
      ++at;
      continue;
    }
    if (line[at] == '"') {
      const size_t close = std::min(line.find('"', at + 1), line.size());
      out.push_back(line.substr(at + 1, close - at - 1));
      at = close + 1;
      continue;
    }
    const size_t stop = std::min(line.find_first_of(" \"", at), line.size());
    out.push_back(line.substr(at, stop - at));
    at = stop;
  }
  return out;
}

Q3ScenarioRun::Q3ScenarioRun(const Q3Scenario& scenario, const Q3Collide& map)
    : scenario_(scenario), map_(map), game_(std::make_unique<Q3Game>()) {
  game_->set = scenario.set;
  stage_.game = game_.get();
  stage_.queue = &queue_;
  stage_.rng.seed = static_cast<int32_t>(scenario.seed * 2654435761u);
  queue_.push_back(start_at(0, scenario.seed, false));
}

// A step's commands and its frame, after whatever the plan asks for.
void Q3ScenarioRun::plan_frame() {
  ++stage_.frame;
  stage_.time += 50;
  scenario_.plan(stage_);
  for (int n = 0; n < gc::kQ3MaxClients; ++n) {
    // One to three commands a frame, by the player's number.
    const int commands = 1 + n % 3;
    for (int i = 1; i <= commands; ++i) {
      gc::Q3Command cmd = stage_.held[n];
      cmd.server_time = stage_.time - 50 + 50 * i / commands;
      Q3HostAction move = act(Q3HostAction::command, n);
      move.cmd = cmd;
      queue_.push_back(std::move(move));
    }
  }
  queue_.push_back(frame_at(stage_.time));
}

// Whether the match is in a state to be done `a`: nothing is asked of a client that is not there.
bool Q3ScenarioRun::wanted(const Q3HostAction& a) const {
  const Q3Connected state = game_->clients[a.client].pers.connected;
  switch (a.kind) {
    case Q3HostAction::begin:
    case Q3HostAction::disconnect:
      return state != Q3Connected::no;
    case Q3HostAction::user_info:
    case Q3HostAction::command:
    case Q3HostAction::typed:
      return state == Q3Connected::yes;
    case Q3HostAction::connect:
      return state == Q3Connected::no || !a.flag;
    default:
      return true;
  }
}

void Q3ScenarioRun::apply(const Q3HostAction& a) {
  Q3Game& g = *game_;
  switch (a.kind) {
    case Q3HostAction::start:
      q3_game_start(g, kEntities, map_, a.time, a.seed, a.flag);
      break;
    case Q3HostAction::end:
      q3_game_end(g);
      break;
    case Q3HostAction::connect:
      g.user_info[a.client] = a.text;
      refusal_ = q3_client_connect(g, a.client, a.flag, false);
      break;
    case Q3HostAction::begin:
      q3_client_begin(g, a.client);
      break;
    case Q3HostAction::user_info:
      g.user_info[a.client] = a.text;
      q3_client_userinfo_changed(g, a.client);
      break;
    case Q3HostAction::command:
      q3_client_command_arrived(g, a.client, a.cmd);
      break;
    case Q3HostAction::typed: {
      const std::vector<std::string_view> words = q3_split_words(a.text);
      q3_client_typed(g, a.client, words);
      break;
    }
    case Q3HostAction::console: {
      const std::vector<std::string_view> words = q3_split_words(a.text);
      q3_console_typed(g, words);
      break;
    }
    case Q3HostAction::frame:
      q3_game_frame(g, a.time);
      break;
    case Q3HostAction::disconnect:
      q3_client_disconnect(g, a.client);
      break;
  }
}

// The server's part of a restart (`restart`) or of the next map: the match ended and started
// again, three frames run, everyone who was there connected and begun again, a frame more.
void Q3ScenarioRun::queue_restart(bool restart) {
  std::deque<Q3HostAction> todo;
  ++starts_;
  int32_t time = stage_.time;
  Q3HostAction stop = act(Q3HostAction::end);
  stop.flag = restart;
  todo.push_back(std::move(stop));
  todo.push_back(start_at(time, scenario_.seed + starts_, restart));
  for (int i = 0; i < 3; ++i, time += 100) todo.push_back(frame_at(time));
  for (int n = 0; n < gc::kQ3MaxClients; ++n) {
    if (game_->clients[n].pers.connected == Q3Connected::no) continue;
    todo.push_back(act(Q3HostAction::connect, n, game_->user_info[n]));
    todo.push_back(act(Q3HostAction::begin, n));
  }
  todo.push_back(frame_at(time));
  stage_.time = time;
  // Whatever was still to come of the frame the request fell in is dropped: its clients are
  // connecting anew.
  queue_ = std::move(todo);
}

// What the rules asked of the server's console since the last look.
void Q3ScenarioRun::react() {
  const std::vector<std::string>& lines = game_->console;
  while (console_seen_ < lines.size()) {
    const std::vector<std::string_view> words = q3_split_words(lines[console_seen_++]);
    if (words.empty()) continue;
    if (words[0] == "map_restart") return queue_restart(true);
    if (words[0] == "vstr" && words.size() > 1 && words[1] == "nextmap")
      return queue_restart(false);
    if (words[0] == "clientkick" && words.size() > 1) {
      const int32_t n = q3_read_int(words[1]);
      if (n >= 0 && n < gc::kQ3MaxClients)
        queue_.push_front(act(Q3HostAction::disconnect, n));
    }
  }
}

bool Q3ScenarioRun::next(Q3HostAction& done) {
  for (;;) {
    if (!game_->fault.empty()) return false;
    if (queue_.empty()) {
      if (stage_.frame >= scenario_.frames) return false;
      plan_frame();
    }
    done = std::move(queue_.front());
    queue_.pop_front();
    if (!wanted(done)) continue;
    apply(done);
    react();
    return true;
  }
}

// THE HASH.

namespace {

uint64_t fold(uint64_t hash, const void* data, size_t size) {
  const auto* bytes = static_cast<const uint8_t*>(data);
  for (size_t i = 0; i < size; ++i) hash = (hash ^ bytes[i]) * 0x100000001b3ull;
  return hash;
}
uint64_t fold(uint64_t hash, std::string_view text) {
  const uint32_t size = static_cast<uint32_t>(text.size());
  return fold(fold(hash, &size, sizeof size), text.data(), text.size());
}
uint64_t fold(uint64_t hash, int32_t word) { return fold(hash, &word, sizeof word); }
uint64_t fold(uint64_t hash, sh::Vec3f v) {
  const float parts[3] = {v.x, v.y, v.z};
  return fold(hash, parts, sizeof parts);
}

}  // namespace

uint64_t q3_game_fold(uint64_t hash, const Q3Game& g, Q3Seen& seen) {
  hash = fold(hash, g.level.entity_count);
  for (int32_t n = 0; n < g.level.entity_count; ++n) {
    const Q3Ent& e = g.ents[n];
    hash = fold(hash, static_cast<int32_t>(e.in_use));
    if (!e.in_use) continue;
    hash = fold(hash, &e.s, sizeof e.s);
    const Q3Shared& r = e.r;
    for (const int32_t word : {static_cast<int32_t>(r.linked), r.sv_flags, r.single_client,
                               static_cast<int32_t>(r.brush_model), r.contents, r.owner})
      hash = fold(hash, word);
    for (const sh::Vec3f v : {r.mins, r.maxs, r.absmin, r.absmax, r.origin, r.angles})
      hash = fold(hash, v);
  }
  for (int32_t n = 0; n < g.level.max_clients; ++n)
    hash = fold(hash, &g.clients[n].ps, sizeof g.clients[n].ps);
  for (const std::string& text : g.config) hash = fold(hash, text);
  for (; seen.out < g.out.size(); ++seen.out)
    hash = fold(fold(hash, g.out[seen.out].client), g.out[seen.out].text);
  for (; seen.console < g.console.size(); ++seen.console)
    hash = fold(hash, g.console[seen.console]);
  for (; seen.drops < g.drops.size(); ++seen.drops)
    hash = fold(fold(hash, g.drops[seen.drops].client), g.drops[seen.drops].text);
  for (; seen.portals < g.portals.size(); ++seen.portals)
    hash = fold(fold(hash, g.portals[seen.portals].entity),
                static_cast<int32_t>(g.portals[seen.portals].open));
  hash = fold(hash, std::string_view(g.log).substr(seen.log));
  seen.log = g.log.size();
  return hash;
}

std::vector<std::string> q3_game_recording(const Q3Collide& map, int every,
                                           std::vector<Q3Played>* played) {
  std::vector<std::string> lines;
  for (const Q3Scenario& scenario : q3_scenarios()) {
    Q3ScenarioRun run(scenario, map);
    Q3Played how;
    Q3Seen seen;
    uint64_t hash = 0xcbf29ce484222325ull;
    int frames = 0;
    const auto line = [&] {
      const Q3Game& g = run.game();
      char buf[256];
      std::snprintf(buf, sizeof buf, "%s %04x %016llx %x %x %x %x %x", scenario.name,
                    static_cast<unsigned>(frames), static_cast<unsigned long long>(hash),
                    static_cast<unsigned>(g.level.time), static_cast<unsigned>(g.level.entity_count),
                    static_cast<unsigned>(g.level.playing_clients),
                    static_cast<unsigned>(g.out.size()), static_cast<unsigned>(g.log.size()));
      lines.emplace_back(buf);
    };
    Q3HostAction done;
    bool lined = false;
    while (run.next(done)) {
      hash = q3_game_fold(hash, run.game(), seen);
      lined = false;
      if (done.kind == Q3HostAction::start) ++(done.flag ? how.restarts : how.starts);
      if (done.kind != Q3HostAction::frame) continue;
      if (++frames % every == 0) {
        line();
        lined = true;
      }
    }
    if (!lined) line();
    const Q3Game& g = run.game();
    if (!g.fault.empty()) lines.push_back(std::string(scenario.name) + " fault");
    if (!played) continue;
    how.log = g.log;
    how.fault = g.fault;
    how.drops = static_cast<int>(g.drops.size());
    how.red = g.level.team_scores[gc::kQ3TeamRed];
    how.blue = g.level.team_scores[gc::kQ3TeamBlue];
    played->push_back(std::move(how));
  }
  return lines;
}

}  // namespace shooters_edge::server
