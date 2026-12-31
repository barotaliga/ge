// Quake III Arena's rules on a hall: a match starts and players come in; a rocket kills, scores
// and leaves a corpse; blasts and shots land by the hit set they name; a weapon picked up comes
// back; pads, teleporters and doors; votes and who hears what; an address filtered out.
//
// ge:summary Test: Quake III Arena's rules on a hall: spawns, kills, hit sets, items, pads, votes
// ge:keywords test q3 rules hall spawn kill rocket hit-set item-respawn jump-pad teleporter door
// ge:keywords vote filter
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

}  // namespace

TEST(a_match_starts_and_players_come_in_on_its_starts) {
  Match m;
  m.start();
  CHECK(m.g.config[sv::kQ3CsMessage] == "The Hall");
  m.join(0, "Anna");
  m.join(1, "Bo");
  m.frame(10);
  for (int n = 0; n < 2; ++n) {
    const sv::Q3Client& c = m.g.clients[n];
    CHECK(c.pers.connected == sv::Q3Connected::yes);
    CHECK(c.sess.team == gc::kQ3TeamFree);
    CHECK(m.g.ents[n].in_use && m.g.ents[n].r.linked);
    CHECK(c.ps.stats[gc::kQ3StatHealth] > 100);  // a spawn's 25 over, counting down
    CHECK(c.ps.weapon == gc::kQ3Machinegun);
    CHECK(c.ps.ground_entity == gc::kQ3EntityWorld);
    CHECK(m.at(n).z > 20 && m.at(n).z < 30);  // standing: the box's feet 24 below the origin
    CHECK(!m.g.config[sv::kQ3CsPlayers + n].empty());
  }
  CHECK(m.g.clients[0].pers.name == "Anna");
  CHECK(m.at(0).x != m.at(1).x);  // not in each other
  CHECK(m.sent(-1, "print \"Anna^7 entered the game\n\""));
  CHECK(m.g.level.playing_clients == 2);
}

TEST(a_rocket_kills_scores_and_leaves_a_corpse_and_the_dead_comes_back) {
  Match m;
  m.g.set.cheats = true;
  m.start();
  m.join(0, "Anna");
  m.join(1, "Bo");
  m.frame(4);
  m.type(0, "give all");
  CHECK((m.g.clients[0].ps.stats[gc::kQ3StatWeapons] >> gc::kQ3RocketLauncher) & 1);
  m.place(0, {-200, 0, 24}, 0);
  m.place(1, {200, 0, 24}, 180);
  m.held[0].weapon = gc::kQ3RocketLauncher;
  m.frame(20);  // the switch
  CHECK(m.g.clients[0].ps.weapon == gc::kQ3RocketLauncher);
  m.held[0].buttons = gc::kQ3ButtonAttack;
  int rockets_seen = 0;
  for (int i = 0; i < 60 && m.g.ents[1].health > 0; ++i) {
    m.frame();
    for (int n = gc::kQ3MaxClients; n < m.g.level.entity_count; ++n)
      if (m.g.ents[n].in_use && m.g.ents[n].class_name == "rocket") ++rockets_seen;
  }
  m.held[0].buttons = 0;
  CHECK(rockets_seen > 0);
  CHECK(m.g.ents[1].health <= 0);
  CHECK(m.g.clients[0].ps.persistant[gc::kQ3PersScore] == 1);
  CHECK(m.g.clients[1].ps.persistant[gc::kQ3PersKilled] == 1);
  CHECK(m.g.clients[1].ps.move_type == gc::kQ3MoveDead);
  CHECK(m.g.clients[0].accuracy_hits >= 2 && m.g.clients[0].accuracy_shots >= 2);
  CHECK(m.g.log.find(": Anna killed Bo by MOD_ROCKET") != std::string::npos);
  CHECK(m.g.log.find("ClientBegin: 1\n") != std::string::npos);
  // The winner leads, the dead trails.
  CHECK((m.g.clients[0].ps.persistant[gc::kQ3PersRank] & ~sv::kQ3RankTied) == 0);
  CHECK((m.g.clients[1].ps.persistant[gc::kQ3PersRank] & ~sv::kQ3RankTied) == 1);
  // He comes back at a press once the wait is over, and his corpse stays where he fell.
  m.frame(40);
  CHECK(m.g.ents[1].health <= 0);
  m.held[1].buttons = gc::kQ3ButtonAttack;
  m.frame(2);
  m.held[1].buttons = 0;
  CHECK(m.g.ents[1].health > 100);
  CHECK(m.g.clients[1].ps.move_type == gc::kQ3MoveNormal);
  int corpses = 0;
  for (int i = 0; i < sv::kQ3BodyQueue; ++i) {
    const sv::Q3Ent& body = m.g.ents[m.g.level.body_queue[i]];
    if (body.r.linked && (body.r.contents & gc::kQ3Corpse)) ++corpses;
  }
  CHECK(corpses == 1);
}

TEST(a_blast_lands_by_the_hit_set_it_names) {
  // The same blast of 100 over 120 units, 80 units to a player's side, under each game's set:
  // the points that arrive and the speed he is thrown at are that game's.
  const auto thrown = [](const sh::HitRules& hits, int32_t& lost) {
    Match m;
    m.start();
    m.join(0, "Anna");
    m.join(1, "Bo");
    m.frame(4);
    m.place(1, {80, 0, 24}, 0);
    sv::Q3Client& bo = m.g.clients[1];
    bo.ps.stats[gc::kQ3StatArmor] = 0;
    const int32_t before = m.g.ents[1].health;
    CHECK(sv::q3_radius_damage(m.g, {.origin = {0, 0, 24},
                                     .damage = 100,
                                     .radius = 120,
                                     .attacker = 0,
                                     .means = gc::kQ3MeansRocketSplash,
                                     .hits = &hits}));
    lost = before - m.g.ents[1].health;
    return gc::q3_vec(bo.ps.velocity);
  };
  int32_t q1 = 0, q2 = 0, q3 = 0;
  const sh::Vec3f by_q1 = thrown(sh::kQ1Hits, q1);
  const sh::Vec3f by_q2 = thrown(sh::kQ2Hits, q2);
  const sh::Vec3f by_q3 = thrown(sh::kQ3Hits, q3);
  CHECK(q3 == 46 && q1 == 59 && q2 == 59);  // 64 units to the box of 120; half of 80.1 off
  // Quake III Arena's own: 5 a point, from 24 units under the blast.
  const float along_q3 = sh::length(by_q3);
  CHECK(along_q3 > 229.9f && along_q3 < 230.1f && by_q3.z > 0);
  // The other two push level from the blast, 8 and 2.5 a point.
  CHECK(by_q1.z == 0 && by_q1.x > 471.9f && by_q1.x < 472.1f);
  CHECK(by_q2.z == 0 && by_q2.x > 147.4f && by_q2.x < 147.6f);
}

TEST(a_shots_line_meets_a_player_by_the_hit_set_it_names) {
  Match m;
  m.start();
  m.join(0, "Anna");
  m.join(1, "Bo");
  m.frame(4);
  m.place(0, {-300, 300, 24}, 0);
  m.place(1, {80, 0, 24}, 0);
  m.frame();
  const sh::Vec3f bo = m.g.ents[1].r.origin;
  const auto line = [&](const sh::HitRules& hits, float beside, float over) {
    const sh::Vec3f from{bo.x - 200, bo.y + beside, bo.z + over};
    const sh::Vec3f to{bo.x + 200, bo.y + beside, bo.z + over};
    return sv::q3_shot_trace(m.g, hits, from, to, 0);
  };
  // Straight at him: each set stops its own skin short of its own box's side.
  CHECK(line(sh::kQ3Hits, 0, 6).entity == 1 && line(sh::kQ3Hits, 0, 6).end.x == bo.x - 15.125f);
  for (const sh::HitRules* set : {&sh::kQ1Hits, &sh::kQ2Hits}) {
    const gc::Q3Trace met = line(*set, 0, 6);
    CHECK(met.entity == 1 && met.end.x == bo.x - 16.03125f);
    CHECK(met.normal == (sh::Vec3f{-1, 0, 0}) && (met.contents & gc::kQ3Body));
  }
  // Half a unit outside the game's own box is half a unit inside Quake's and Quake II's.
  CHECK(line(sh::kQ3Hits, 15.5f, 6).entity != 1);
  CHECK(line(sh::kQ1Hits, 15.5f, 6).entity == 1 && line(sh::kQ2Hits, 15.5f, 6).entity == 1);
  // The set's own box and stop are the game's own trace's: over a fan of lines the two agree on
  // who is met and where.
  int met_count = 0;
  for (int across = -36; across <= 36; ++across)
    for (int up = -7; up <= 9; ++up) {
      const float beside = float(across) * 0.5f, over = float(up) * 4.0f + 0.3f;
      const gc::Q3Trace own = line(sh::kQ3Hits, beside, over);
      const sh::Vec3f from{bo.x - 200, bo.y + beside, bo.z + over};
      const sh::Vec3f to{bo.x + 200, bo.y + beside, bo.z + over};
      const sh::ShotMeet set = sh::shot_meets(
          sh::kQ3Hits, from, to, sh::shot_box(sh::kQ3Hits, bo, false, m.g.ents[1].r.maxs.z));
      CHECK(set.hit() == (own.entity == 1));
      if (!set.hit()) continue;
      ++met_count;
      CHECK(std::fabs(set.fraction - own.fraction) < 1e-6f);
    }
  CHECK(met_count > 200);
  // Everyone is back in the space after a set's line, and a line past everyone meets what the
  // game's own trace does: the hall's east wall.
  CHECK(m.g.ents[0].r.linked && m.g.ents[1].r.linked);
  const sh::Vec3f from{bo.x - 200, bo.y + 100, bo.z}, far{bo.x + 2000, bo.y + 100, bo.z};
  const gc::Q3Trace wall = sv::q3_shot_trace(m.g, sh::kQ1Hits, from, far, 0);
  const gc::Q3Trace own_wall = sv::q3_shot_trace(m.g, sh::kQ3Hits, from, far, 0);
  CHECK(wall.entity == gc::kQ3EntityWorld && wall.fraction == own_wall.fraction);
}

TEST(a_weapon_is_picked_up_and_comes_back) {
  Match m;
  m.start();
  m.join(0, "Anna");
  m.frame(4);
  int item = -1;
  for (int n = gc::kQ3MaxClients; n < m.g.level.entity_count; ++n)
    if (m.g.ents[n].in_use && m.g.ents[n].class_name == "weapon_rocketlauncher") item = n;
  CHECK(item >= 0);
  const sv::Q3Ent& rl = m.g.ents[item];
  CHECK(rl.r.linked && rl.r.contents == gc::kQ3Trigger);
  CHECK(rl.s.ground_entity == gc::kQ3EntityWorld);  // settled on the floor
  CHECK(!((m.g.clients[0].ps.stats[gc::kQ3StatWeapons] >> gc::kQ3RocketLauncher) & 1));
  m.place(0, {0, -300, 24}, 0);
  m.frame(2);
  CHECK((m.g.clients[0].ps.stats[gc::kQ3StatWeapons] >> gc::kQ3RocketLauncher) & 1);
  CHECK(m.g.clients[0].ps.ammo[gc::kQ3RocketLauncher] == 10);
  CHECK(m.g.log.find("Item: 0 weapon_rocketlauncher\n") != std::string::npos);
  CHECK(rl.r.contents == 0 && (rl.r.sv_flags & sv::kQ3SvNoClient));
  m.place(0, {-200, -200, 24}, 0);
  m.frame(90);  // 4.5 s
  CHECK(rl.r.contents == 0);
  m.frame(20);  // past the 5 s a weapon takes
  CHECK(rl.r.contents == gc::kQ3Trigger && !(rl.r.sv_flags & sv::kQ3SvNoClient));
}

TEST(a_pad_throws_a_teleporter_moves_and_a_door_opens_and_shuts) {
  Match m;
  m.start();
  m.join(0, "Anna");
  m.frame(4);
  // The pad: thrown up toward its target.
  m.place(0, {432, 0, 24}, 180);
  m.frame(2);
  CHECK(m.g.clients[0].ps.velocity[2] > 300);
  CHECK(m.g.clients[0].ps.velocity[0] < -50);
  float top = 0;
  for (int i = 0; i < 40; ++i) {
    m.frame();
    top = std::max(top, m.at(0).z);
  }
  CHECK(top > 240 && top < 300);  // the target is at 256, the origin 24 over the feet
  // The teleporter: at its target, facing its way, thrown forward.
  m.place(0, {-432, 0, 24}, 180);
  m.frame(1);
  CHECK(std::abs(m.at(0).x) < 40 && m.at(0).y >= 0 && m.at(0).y < 60);
  CHECK(m.g.clients[0].ps.velocity[1] > 100);
  CHECK(std::abs(m.g.clients[0].ps.view_angles[1] - 90) < 1);
  // The door: opens for whoever comes near, shuts when left alone.
  int door = -1;
  for (int n = gc::kQ3MaxClients; n < m.g.level.entity_count; ++n)
    if (m.g.ents[n].in_use && m.g.ents[n].class_name == "func_door") door = n;
  CHECK(door >= 0);
  CHECK(m.g.ents[door].mover_at == sv::Q3MoverAt::first);
  m.frame(20);
  m.place(0, {0, 400, 24}, 90);
  m.frame(4);
  CHECK(m.g.ents[door].mover_at != sv::Q3MoverAt::first);
  CHECK(!m.g.portals.empty() && m.g.portals.back().open);
  m.frame(30);
  CHECK(m.g.ents[door].mover_at == sv::Q3MoverAt::second);  // held open while he stands there
  m.place(0, {0, -200, 24}, 90);
  m.frame(80);
  CHECK(m.g.ents[door].mover_at == sv::Q3MoverAt::first);
  CHECK(!m.g.portals.back().open);
}

// Another game's secret door (Quake's dm6 has one for its middle platform): still for whoever comes
// near, shot it goes down by its height, rests, goes along by its length, waits and comes home; one
// with a name is not shot open.
TEST(a_secret_door_that_is_shot_goes_aside_along_and_home_again) {
  const auto level = [](std::string_view more) {
    return std::string(R"({
"classname" "worldspawn"
}
{
"classname" "info_player_deathmatch"
"origin" "-200 -200 32"
}
{
"classname" "func_door_secret"
"model" "*3"
"angle" "180"
"wait" "2"
"spawnflags" "4"
)") + std::string(more) +
           "}\n";
  };
  for (const bool named : {false, true}) {
    const std::string text = level(named ? "\"targetname\" \"way\"\n" : "");
    Match m;
    m.start(text);
    m.join(0, "Anna");
    m.frame(4);
    int door = -1;
    for (int n = gc::kQ3MaxClients; n < m.g.level.entity_count; ++n)
      if (m.g.ents[n].in_use && m.g.ents[n].class_name == "func_door_secret") door = n;
    CHECK(door >= 0);
    m.place(0, {0, 300, 24}, 90);
    m.frame(30);
    CHECK(sh::length(m.g.ents[door].r.origin) == 0);  // near it is not enough
    m.held[0].buttons = gc::kQ3ButtonAttack;
    m.frame(4);
    m.held[0].buttons = 0;
    m.place(0, {-300, -300, 24}, 90);
    if (named) {
      m.frame(80);
      CHECK(sh::length(m.g.ents[door].r.origin) == 0);
      continue;
    }
    // 128 wide and high: down at 50 a second in 2.56 s, a second's rest, along as long.
    m.frame(55);
    const sh::Vec3f aside = m.g.ents[door].r.origin;
    CHECK(std::abs(aside.z + 128) < 3 && std::abs(aside.x) < 1);
    m.frame(80);
    const sh::Vec3f along = m.g.ents[door].r.origin;
    CHECK(std::abs(along.x + 128) < 3 && std::abs(along.z + 128) < 3 && std::abs(along.y) < 1);
    m.frame(200);
    CHECK(sh::length(m.g.ents[door].r.origin) < 0.01f);
    CHECK(m.g.ents[door].mover_at == sv::Q3MoverAt::first);
    // And it may be shot again.
    m.place(0, {0, 300, 24}, 90);
    m.held[0].buttons = gc::kQ3ButtonAttack;
    m.frame(10);
    CHECK(m.g.ents[door].r.origin.z < -1);
  }
}

// Another game's train may ride a run-in before the loop its track closes on (Quake II's jail3), so
// the track never comes back to its first corner. Laying it out ends all the same.
TEST(a_train_s_track_may_have_a_run_in_to_its_loop) {
  Match m;
  m.start(R"({
"classname" "worldspawn"
}
{
"classname" "info_player_deathmatch"
"origin" "-200 -200 32"
}
{
"classname" "func_train"
"model" "*3"
"target" "run_in"
"speed" "400"
}
{
"classname" "path_corner"
"targetname" "run_in"
"target" "a"
"origin" "0 0 200"
}
{
"classname" "path_corner"
"targetname" "a"
"target" "b"
"origin" "100 0 200"
}
{
"classname" "path_corner"
"targetname" "b"
"target" "a"
"origin" "100 100 200"
}
)");
  int train = -1;
  for (int n = gc::kQ3MaxClients; n < m.g.level.entity_count; ++n)
    if (m.g.ents[n].in_use && m.g.ents[n].class_name == "func_train") train = n;
  CHECK(train >= 0);
  m.frame(20);  // a second: past the run-in and round the loop
  bool at_b = false, at_a = false, back = false;
  for (int i = 0; i < 40; ++i) {
    m.frame();
    const sh::Vec3f at = m.g.ents[train].r.origin;
    at_b |= at.y > 90;
    at_a |= at_b && at.y < 10;
    back |= at.x < 90;
  }
  CHECK(at_b && at_a && !back);
}

TEST(a_vote_passes_and_what_is_said_reaches_who_should_hear_it) {
  Match m;
  m.start();
  m.join(0, "Anna");
  m.join(1, "Bo");
  m.join(2, "Cy");
  m.frame(4);
  m.type(0, "callvote map_restart");
  CHECK(m.g.config[sv::kQ3CsVoteString].starts_with("map_restart"));
  CHECK(m.g.config[sv::kQ3CsVoteYes] == "1" && m.g.config[sv::kQ3CsVoteNo] == "0");
  m.type(0, "vote yes");
  CHECK(m.sent(0, "print \"Vote already cast.\n\""));
  m.type(1, "vote yes");
  m.frame(2);
  CHECK(m.sent(-1, "print \"Vote passed.\n\""));
  CHECK(m.g.console.empty());
  m.frame(70);  // run three seconds on
  CHECK(m.g.console.size() == 1 && m.g.console[0].starts_with("map_restart"));

  size_t from = m.g.out.size();
  m.type(0, "say hello there");
  int heard = 0;
  for (size_t i = from; i < m.g.out.size(); ++i)
    if (m.g.out[i].text.starts_with("chat \"") &&
        m.g.out[i].text.find("hello there") != std::string::npos)
      ++heard;
  CHECK(heard == 3);
  CHECK(m.g.log.find("say: Anna: hello there") != std::string::npos);
  from = m.g.out.size();
  m.type(0, "tell 1 psst");
  bool to_bo = false, to_cy = false;
  for (size_t i = from; i < m.g.out.size(); ++i) {
    if (m.g.out[i].text.find("psst") == std::string::npos) continue;
    to_bo |= m.g.out[i].client == 1;
    to_cy |= m.g.out[i].client == 2 || m.g.out[i].client == -1;
  }
  CHECK(to_bo && !to_cy);
  from = m.g.out.size();
  m.type(0, "dance");
  CHECK(m.sent(0, "print \"unknown cmd dance\n\"", from));
}

TEST(an_address_filtered_out_is_refused) {
  Match m;
  m.start();
  CHECK(m.console("addip 10.0.0.9"));
  CHECK(m.g.set.ban_ips == "10.0.0.9 ");
  m.g.user_info[3] = "\\name\\Dee\\ip\\10.0.0.9:27960";
  CHECK(sv::q3_client_connect(m.g, 3, true, false) == "You are banned from this server.");
  m.g.user_info[3] = "\\name\\Dee\\ip\\10.0.0.8:27960";
  CHECK(sv::q3_client_connect(m.g, 3, true, false).empty());
  CHECK(m.console("addip 10.0.*.8"));
  CHECK(sv::q3_address_banned(m.g, "10.0.7.8:1"));
  CHECK(m.console("removeip 10.0.0.9"));
  CHECK(!sv::q3_address_banned(m.g, "10.0.0.9:27960"));
  CHECK(m.g.set.ban_ips == "10.0.*.8 ");
  // The filters turned round: only whom they fit comes in.
  m.g.set.filter_ban = false;
  CHECK(sv::q3_address_banned(m.g, "10.0.0.9:27960"));
  CHECK(!sv::q3_address_banned(m.g, "10.0.3.8:27960"));
  // A wrong password.
  m.g.set.filter_ban = true;
  m.g.set.password = "sesame";
  m.g.user_info[4] = "\\name\\Eve\\ip\\10.0.0.5:27960\\password\\guess";
  CHECK(sv::q3_client_connect(m.g, 4, true, false) == "Invalid password");
  CHECK(!m.console("no_such_word"));
}

// sv_talkdebt 3: a line costs a second and a voice line two, by the match's clock; past three the
// speaker alone is told to wait. Unset, nothing is refused.
TEST(a_player_who_talks_too_much_waits) {
  Match m;
  m.start();
  m.join(0, "Anna");
  m.join(1, "Bo");
  m.frame(2);
  for (int i = 0; i < 6; ++i) m.type(0, "say free");
  CHECK(!m.sent(0, "print \"You are talking too much."));
  m.g.set.talk.limit_s = 3;
  size_t from = m.g.out.size();
  m.type(0, "say one");
  m.type(0, "vsay yes");
  CHECK(m.sent(1, "chat \"", from));
  from = m.g.out.size();
  m.type(0, "say two");
  CHECK(!m.sent(1, "chat \"", from));
  CHECK(m.sent(0, "print \"You are talking too much. Wait 1 second.", from));
  m.frame(21);
  from = m.g.out.size();
  m.type(0, "say later");
  CHECK(m.sent(1, "chat \"", from));
}
