// Quake III Arena's team modes on a hall: a flag taken, carried home and counted; the one flag;
// the base game knows no one flag; an obelisk hurt by the other side; a harvest cube gathered.
//
// ge:summary Test: Quake III Arena's team modes: capture the flag, one flag, overload, harvester
// ge:keywords test q3 ctf one-flag obelisk overload harvester team-arena
// ge:skill shooter classic testing

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <string_view>
#include <vector>
#include "bsp/read.hpp"
#include "bsp/trace.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "shooter/hit_rules.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"
#include "shooters_edge/games/q3/net/q3_brush_collide.hpp"
#include "shooters_edge/games/q3/server/q3_game.hpp"
#include "shooters_edge/games/q3/server/q3_rules.hpp"

namespace {

namespace br = ge::bsp;

namespace gc = ge::classic;

namespace sh = ge::shooter;

namespace sv = shooters_edge::server;

// A wire record as its 32-bit words (every field of one is a word), for a whole comparison.
template <class T>
std::vector<uint32_t> words(const T& record) {
  std::vector<uint32_t> out(sizeof(T) / sizeof(uint32_t));
  std::memcpy(out.data(), &record, sizeof(T));
  return out;
}

br::WorldBrush box(float x0, float y0, float z0, float x1, float y1, float z1,
                   int32_t contents = gc::kQ3Solid) {
  const float lo[3] = {x0, y0, z0}, hi[3] = {x1, y1, z1};
  return br::box_brush(lo, hi, contents);
}

// A hall 1024 square and 384 high about the origin, its floor at 0. Model 1 is a pad's field by
// the east wall, model 2 a teleporter's by the west wall, model 3 a door across a niche north.
br::BrushWorld hall() {
  br::BrushWorld w;
  w.models.resize(4);
  auto& m = w.models[0];
  m.push_back(box(-544, -544, -32, 544, 544, 0));
  m.push_back(box(-544, -544, 384, 544, 544, 416));
  m.push_back(box(-544, -544, 0, -512, 544, 384));
  m.push_back(box(512, -544, 0, 544, 544, 384));
  m.push_back(box(-544, -544, 0, 544, -512, 384));
  m.push_back(box(-544, 512, 0, 544, 544, 384));
  w.models[1].push_back(box(400, -32, 0, 464, 32, 16, gc::kQ3Trigger));
  w.models[2].push_back(box(-464, -32, 0, -400, 32, 64, gc::kQ3Trigger));
  w.models[3].push_back(box(-64, 440, 0, 64, 456, 128));
  return w;
}

struct Hall {
  br::Map map;
  std::unique_ptr<br::BrushTracer> tracer;
  Hall() {
    std::vector<uint8_t> bytes;
    std::string error;
    CHECK_MSG(br::write_brush_world(hall(), &bytes, &error), error);
    CHECK_MSG(br::read_bsp(bytes, &map, &error), error);
    tracer = std::make_unique<br::BrushTracer>(map);
  }
};

constexpr std::string_view kArena = R"({
"classname" "worldspawn"
"message" "The Hall"
}
{
"classname" "info_player_deathmatch"
"origin" "-200 -200 32"
"angle" "45"
}
{
"classname" "info_player_deathmatch"
"origin" "200 200 32"
"angle" "225"
}
{
"classname" "info_player_deathmatch"
"origin" "200 -200 32"
"angle" "135"
}
{
"classname" "info_player_intermission"
"origin" "0 0 300"
"angles" "60 90 0"
}
{
"classname" "weapon_rocketlauncher"
"origin" "0 -300 24"
}
{
"classname" "item_health_large"
"origin" "0 300 24"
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
"angle" "-1"
"wait" "2"
}
)";

std::vector<std::string_view> words(std::string_view line) {
  std::vector<std::string_view> out;
  size_t at = 0;
  while (at < line.size()) {
    const size_t end = std::min(line.find(' ', at), line.size());
    if (end > at) out.push_back(line.substr(at, end - at));
    at = end + 1;
  }
  return out;
}

struct Match {
  Hall hall;
  std::unique_ptr<sv::Q3Game> game = std::make_unique<sv::Q3Game>();
  sv::Q3Game& g = *game;
  int32_t time = 0;
  gc::Q3Command held[gc::kQ3MaxClients] = {};

  void start(std::string_view entities = kArena, uint32_t seed = 7) {
    sv::q3_game_start(g, entities, sv::q3_brush_collide(*hall.tracer), time, seed, false);
    CHECK_MSG(g.fault.empty(), g.fault);
  }
  int join(int n, const std::string& name, const std::string& more = "") {
    g.user_info[n] = "\\name\\" + name + "\\ip\\10.0.0." + std::to_string(n + 1) + ":27960" + more;
    const std::string refused = sv::q3_client_connect(g, n, true, false);
    CHECK_MSG(refused.empty(), refused);
    sv::q3_client_begin(g, n);
    return n;
  }
  // One server frame of 50 ms: every player's held command first, then the level's.
  void frame(int count = 1) {
    for (int i = 0; i < count; ++i) {
      time += 50;
      for (int n = 0; n < gc::kQ3MaxClients; ++n) {
        if (g.clients[n].pers.connected != sv::Q3Connected::yes) continue;
        held[n].server_time = time;
        sv::q3_client_command_arrived(g, n, held[n]);
      }
      sv::q3_game_frame(g, time);
      CHECK_MSG(g.fault.empty(), g.fault);
    }
  }
  void type(int n, std::string_view line) {
    const std::vector<std::string_view> w = words(line);
    sv::q3_client_typed(g, n, w);
  }
  bool console(std::string_view line) {
    const std::vector<std::string_view> w = words(line);
    return sv::q3_console_typed(g, w);
  }
  // Stands a player somewhere, looking along `yaw` and `pitch` (degrees).
  void place(int n, sh::Vec3f at, float yaw, float pitch = 0) {
    sv::Q3Ent& e = g.ents[n];
    sv::q3_unlink(g.space, e);
    gc::Q3PlayerState& ps = g.clients[n].ps;
    gc::q3_put(ps.origin, at);
    ps.velocity[0] = ps.velocity[1] = ps.velocity[2] = 0;
    e.r.origin = at;
    sv::q3_link(g.space, e);
    held[n].angles[0] = gc::q3_angle_to_short(pitch) - ps.delta_angles[0];
    held[n].angles[1] = gc::q3_angle_to_short(yaw) - ps.delta_angles[1];
  }
  sh::Vec3f at(int n) const { return gc::q3_vec(g.clients[n].ps.origin); }
  // Whether a client (or everyone) was sent a command starting with `head` since `from`.
  bool sent(int client, std::string_view head, size_t from = 0) const {
    for (size_t i = from; i < g.out.size(); ++i)
      if ((g.out[i].client == client || g.out[i].client == -1) && g.out[i].text.starts_with(head))
        return true;
    return false;
  }
};

constexpr std::string_view kFlags = R"({
"classname" "worldspawn"
}
{
"classname" "info_player_deathmatch"
"origin" "0 0 32"
}
{
"classname" "team_CTF_redplayer"
"origin" "-300 -200 32"
}
{
"classname" "team_CTF_redspawn"
"origin" "-300 200 32"
}
{
"classname" "team_CTF_blueplayer"
"origin" "300 -200 32"
}
{
"classname" "team_CTF_bluespawn"
"origin" "300 200 32"
}
{
"classname" "team_CTF_redflag"
"origin" "-400 0 24"
}
{
"classname" "team_CTF_blueflag"
"origin" "400 0 24"
}
{
"classname" "target_location"
"origin" "-400 0 64"
"message" "Red Base"
"count" "1"
}
{
"classname" "target_location"
"origin" "400 0 64"
"message" "Blue Base"
"count" "4"
}
)";

// The same map with the one flag between the bases.
std::string one_flag_map() {
  return std::string(kFlags) + R"({
"classname" "team_CTF_neutralflag"
"origin" "0 0 24"
}
)";
}

// Team Arena's goal games: each side's obelisk beside its flag, the middle one between.
std::string obelisk_map() {
  return std::string(kFlags) + R"({
"classname" "team_redobelisk"
"origin" "-400 200 0"
}
{
"classname" "team_blueobelisk"
"origin" "400 200 0"
}
{
"classname" "team_neutralobelisk"
"origin" "0 -300 0"
}
)";
}

// The goal standing at a side's marker: its slot, -1 when there is none.
int goal_of(const Match& m, int32_t team) {
  for (int n = 0; n < gc::kQ3MaxEntities; ++n) {
    const sv::Q3Ent& e = m.g.ents[n];
    if (e.in_use && e.activator >= 0 && e.spawn_flags == team &&
        (e.die == sv::Q3Die::obelisk || e.touch == sv::Q3Touch::obelisk))
      return n;
  }
  return -1;
}

}  // namespace

TEST(a_flag_is_taken_carried_home_and_counted) {
  Match m;
  m.g.set.game_type = gc::kQ3GameCaptureTheFlag;
  m.start(kFlags);
  CHECK(m.g.config[sv::kQ3CsFlagStatus] == "00");
  m.join(0, "Anna");
  m.join(1, "Bo");
  m.type(0, "team red");
  m.type(1, "team blue");
  m.frame(4);
  CHECK(m.g.clients[0].sess.team == gc::kQ3TeamRed && m.g.clients[1].sess.team == gc::kQ3TeamBlue);
  CHECK(m.at(0).x < 0 && m.at(1).x > 0);  // each on his own side's start
  CHECK(m.at(0).y < 0);                   // the first start is the side's "player" one
  // Anna takes the blue flag.
  m.place(0, {400, 0, 24}, 180);
  m.frame(2);
  CHECK(m.g.clients[0].ps.powerups[gc::kQ3PowerBlueFlag] != 0);
  CHECK(m.g.config[sv::kQ3CsFlagStatus] == "01");
  CHECK(m.sent(-1, "print \"Anna^7 got the BLUE flag!\n\""));
  // Bo cannot pick his own flag up at its base, and touching the red one takes it.
  m.place(1, {-400, 0, 24}, 0);
  m.frame(2);
  CHECK(m.g.clients[1].ps.powerups[gc::kQ3PowerRedFlag] != 0);
  CHECK(m.g.config[sv::kQ3CsFlagStatus] == "11");
  // Anna at her base with her own flag away: no capture.
  m.place(0, {-400, 0, 24}, 0);
  m.place(1, {0, 300, 24}, 0);
  m.frame(2);
  CHECK(m.g.level.team_scores[gc::kQ3TeamRed] == 0);
  // Bo drops the red flag by dying; Anna brings it back by touching it, then captures.
  sh::Vec3f up{0, 0, 1};
  sv::q3_damage(
      m.g, m.g.ents[1],
      {.damage = 500, .means = gc::kQ3MeansRailgun, .inflictor = 0, .attacker = 0, .dir = &up});
  m.frame(2);
  CHECK(m.g.config[sv::kQ3CsFlagStatus] == "21");
  m.place(0, {0, 300, 24}, 0);
  m.frame(6);
  CHECK(m.g.config[sv::kQ3CsFlagStatus] == "01");
  CHECK(m.g.clients[0].pers.team_notes.flag_recovery == 1);
  m.place(0, {-400, 0, 24}, 0);
  m.frame(2);
  CHECK(m.g.level.team_scores[gc::kQ3TeamRed] == 1);
  CHECK(m.g.clients[0].ps.persistant[gc::kQ3PersCaptures] == 1);
  CHECK(m.g.clients[0].ps.powerups[gc::kQ3PowerBlueFlag] == 0);
  CHECK(m.g.config[sv::kQ3CsFlagStatus] == "00");
  CHECK(m.g.config[sv::kQ3CsScores1] == "1" && m.g.config[sv::kQ3CsScores2] == "0");
  // The places are told to the team once a second.
  m.frame(25);
  std::string place;
  CHECK(sv::q3_team_place_text(m.g, m.g.ents[0], place));
  CHECK(place == "^1Red Base^7");
  CHECK(m.sent(0, "tinfo 1 "));
}

TEST(the_one_flag_is_taken_dropped_taken_again_and_scored_at_the_other_base) {
  Match m;
  m.g.set.game_type = gc::kQ3GameOneFlag;
  m.g.set.team_arena = true;
  m.g.set.blue_team = "Intruders";
  m.start(one_flag_map());
  CHECK(m.g.config[sv::kQ3CsFlagStatus] == "0");
  // The team textures wear each side's team picture from the level's start.
  CHECK(m.g.config[sv::kQ3CsShaderState].starts_with(
      "textures/ctf2/redteam01=team_icon/Stroggs_red:"));
  CHECK(m.g.config[sv::kQ3CsShaderState].find(
            "textures/ctf2/blueteam02=team_icon/Intruders_blue:") != std::string::npos);
  m.join(0, "Anna");
  m.join(1, "Bo");
  m.type(0, "team red");
  m.type(1, "team blue");
  m.frame(4);
  // The other side's flag at its base is nothing to touch without the one flag.
  m.place(0, {400, 0, 24}, 180);
  m.frame(2);
  CHECK(m.g.clients[0].ps.powerups[gc::kQ3PowerBlueFlag] == 0);
  CHECK(m.g.level.team_scores[gc::kQ3TeamRed] == 0);
  // Anna takes the one flag: the state says red holds it.
  m.place(0, {0, 0, 24}, 0);
  m.frame(2);
  CHECK(m.g.clients[0].ps.powerups[gc::kQ3PowerNeutralFlag] != 0);
  CHECK(m.g.config[sv::kQ3CsFlagStatus] == "2");
  CHECK(m.sent(-1, "print \"Anna^7 got the flag!\n\""));
  // She dies with it: it lies where she fell, and Bo takes it from there.
  m.place(0, {0, 300, 24}, 0);
  m.frame(2);
  sh::Vec3f up{0, 0, 1};
  sv::q3_damage(
      m.g, m.g.ents[0],
      {.damage = 500, .means = gc::kQ3MeansRailgun, .inflictor = 1, .attacker = 1, .dir = &up});
  m.frame(2);
  CHECK(m.g.config[sv::kQ3CsFlagStatus] == "4");
  m.place(1, {0, 300, 24}, 0);
  m.frame(6);
  CHECK(m.g.clients[1].ps.powerups[gc::kQ3PowerNeutralFlag] != 0);
  CHECK(m.g.config[sv::kQ3CsFlagStatus] == "3");
  // His own flag does nothing; the red flag scores.
  m.place(1, {400, 0, 24}, 180);
  m.frame(2);
  CHECK(m.g.level.team_scores[gc::kQ3TeamBlue] == 0);
  m.place(1, {-400, 0, 24}, 0);
  m.frame(2);
  CHECK(m.g.level.team_scores[gc::kQ3TeamBlue] == 1);
  CHECK(m.g.clients[1].ps.persistant[gc::kQ3PersCaptures] == 1);
  CHECK(m.g.clients[1].ps.powerups[gc::kQ3PowerNeutralFlag] == 0);
  CHECK(m.sent(-1, "print \"Bo^7 captured the flag!\n\""));
  CHECK(m.g.config[sv::kQ3CsFlagStatus] == "0");
  CHECK(m.g.config[sv::kQ3CsScores1] == "0" && m.g.config[sv::kQ3CsScores2] == "1");
}

TEST(the_base_game_knows_no_one_flag) {
  Match m;
  m.g.set.game_type = gc::kQ3GameOneFlag;
  m.start(one_flag_map());
  // Its class is no item of the base game's table: nothing lies at the middle.
  for (const sv::Q3Ent& e : m.g.ents)
    CHECK(!e.in_use || e.class_name != std::string_view("team_CTF_neutralflag") || e.item == 0);
  CHECK(gc::q3_find_item("team_CTF_neutralflag") == 0);
  CHECK(gc::q3_find_item("team_CTF_neutralflag", true) == 46);
  CHECK(gc::q3_items().size() == 36 && gc::q3_items(true).size() == 52);
}

TEST(an_obelisk_is_hurt_only_by_the_other_side_grows_back_falls_and_stands_again) {
  Match m;
  m.g.set.game_type = gc::kQ3GameObelisk;
  m.g.set.team_arena = true;
  m.start(obelisk_map());
  m.join(0, "Anna");
  m.join(1, "Bo");
  m.type(0, "team red");
  m.type(1, "team blue");
  m.frame(4);
  const int blue = goal_of(m, gc::kQ3TeamBlue);
  CHECK(blue >= 0 && goal_of(m, gc::kQ3TeamFree) < 0);  // no middle goal in Overload
  sv::Q3Ent& goal = m.g.ents[blue];
  const sv::Q3Ent& marker = m.g.ents[goal.activator];
  CHECK(goal.health == 2500 && goal.r.origin.z < 1.0f && marker.s.model2 == 255);
  // Its own side's hit leaves it whole.
  sv::q3_damage(m.g, goal, {.damage = 100, .means = gc::kQ3MeansRailgun, .attacker = 1});
  CHECK(goal.health == 2500);
  // The other side's hurts it and earns a tenth as points.
  const int32_t before = m.g.clients[0].ps.persistant[gc::kQ3PersScore];
  sv::q3_damage(m.g, goal, {.damage = 100, .means = gc::kQ3MeansRailgun, .attacker = 0});
  CHECK(goal.health == 2400 && marker.s.frame == 1 && marker.s.model2 == 2400 * 255 / 2500);
  CHECK(m.g.clients[0].ps.persistant[gc::kQ3PersScore] == before + 10);
  m.frame(21);  // a second: it grows back 15
  CHECK(goal.health == 2415 && marker.s.frame == 0);
  // Destroyed: a point to red, a capture's points to Anna, down for ten seconds.
  sv::q3_damage(m.g, goal, {.damage = 5000, .means = gc::kQ3MeansRailgun, .attacker = 0});
  CHECK(m.g.level.team_scores[gc::kQ3TeamRed] == 1 && !goal.take_damage && marker.s.frame == 2);
  CHECK(m.g.clients[0].ps.persistant[gc::kQ3PersCaptures] == 1);
  CHECK(m.g.clients[0].ps.persistant[gc::kQ3PersScore] >= before + 10 + 100);
  m.frame(205);
  CHECK(goal.take_damage && goal.health == 2500 && marker.s.frame == 0);
}

TEST(a_harvest_cube_rises_from_the_middle_is_gathered_and_brought_in) {
  Match m;
  m.g.set.game_type = gc::kQ3GameHarvester;
  m.g.set.team_arena = true;
  m.start(obelisk_map());
  m.join(0, "Anna");
  m.join(1, "Bo");
  m.type(0, "team red");
  m.type(1, "team blue");
  m.frame(4);
  CHECK(goal_of(m, gc::kQ3TeamFree) == m.g.level.middle_obelisk && m.g.level.middle_obelisk >= 0);
  m.place(0, {0, 300, 24}, 0);
  m.place(1, {-200, -100, 24}, 0);
  m.frame(2);
  // Bo kills Anna: a red cube comes up out of the middle and lies there.
  sh::Vec3f up{0, 0, 1};
  sv::q3_damage(
      m.g, m.g.ents[0],
      {.damage = 500, .means = gc::kQ3MeansRailgun, .inflictor = 1, .attacker = 1, .dir = &up});
  m.frame(40);
  const int32_t cube = sv::q3_find_class(m.g, -1, "item_redcube");
  CHECK(cube >= 0 && m.g.ents[cube].spawn_flags == gc::kQ3TeamRed);
  // Bo gathers it and brings it into red's obelisk.
  m.place(1, m.g.ents[cube].r.origin + sh::Vec3f{0, 0, 10}, 0);
  m.frame(2);
  CHECK(m.g.clients[1].ps.generic1 == 1 && !m.g.ents[cube].in_use);
  m.place(1, {-400, 200, 24}, 0);
  m.frame(2);
  CHECK(m.g.clients[1].ps.generic1 == 0);
  CHECK(m.g.level.team_scores[gc::kQ3TeamBlue] == 1);
  CHECK(m.g.clients[1].ps.persistant[gc::kQ3PersCaptures] == 1);
  CHECK(m.sent(-1, "print \"Bo^7 brought in 1 skulls.\n\""));
}
