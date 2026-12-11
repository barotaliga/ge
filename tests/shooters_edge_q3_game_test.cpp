// Quake III Arena's rules in C++ (q3/server/q3_game.hpp) played on a hall of brushes: a match
// starts and players come in on its starts; a rocket kills and scores, the corpse stays and the
// dead comes back; a weapon is picked up and comes back; a pad throws and a teleporter moves; a
// vote passes; what is said reaches who should hear it; an address is kept out; a flag is taken,
// carried home and counted; a match ends at its limit; and the same calls give the same match.
//
// ge:summary Test: Quake III Arena's rules on a hall: spawns, kills, items, pads, votes, flags
// ge:keywords test q3 q3-game q3-rules match spawn rocket kill score item pickup jump-pad
// ge:keywords teleporter vote say ban capture-the-flag intermission deterministic
// ge:skill shooter classic testing
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "brush/read.hpp"
#include "brush/trace.hpp"
#include "brush/write.hpp"
#include "check.hpp"
#include "shooter/hit_rules.hpp"
#include "shooters_edge/q3/defs/q3_items.hpp"
#include "shooters_edge/q3/server/q3_brush_collide.hpp"
#include "shooters_edge/q3/server/q3_game.hpp"
#include "shooters_edge/q3/server/q3_rules.hpp"

namespace {

namespace br = ge::brush;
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

// The same map with the one flag between the bases.
std::string one_flag_map() {
  return std::string(kFlags) + R"({
"classname" "team_CTF_neutralflag"
"origin" "0 0 24"
}
)";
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

// The entities of a class in use.
std::vector<int32_t> of_class(const sv::Q3Game& g, std::string_view name) {
  std::vector<int32_t> out;
  for (int32_t n = gc::kQ3MaxClients; n < g.level.entity_count; ++n)
    if (g.ents[n].in_use && g.ents[n].class_name == name) out.push_back(n);
  return out;
}

// Anna holds `weapon` and fires it once.
void fire_once(Match& m, int32_t weapon) {
  m.held[0].weapon = static_cast<uint8_t>(weapon);
  m.frame(20);
  CHECK(m.g.clients[0].ps.weapon == weapon);
  m.held[0].buttons = gc::kQ3ButtonAttack;
  m.frame();
  m.held[0].buttons = 0;
}

TEST(the_nailgun_throws_a_spread_and_the_chaingun_fires_fast) {
  Match m;
  m.g.set.cheats = true;
  m.g.set.team_arena = true;
  m.start();
  m.join(0, "Anna");
  m.join(1, "Bo");
  m.frame(4);
  m.type(0, "give all");
  m.place(0, {-200, 0, 24}, 0);
  m.place(1, {-100, 0, 24}, 180);
  const int32_t health = m.g.ents[1].health;
  fire_once(m, gc::kQ3Nailgun);
  CHECK(m.g.clients[0].accuracy_shots == gc::kQ3NailCount);
  CHECK(!of_class(m.g, "nail").empty() || m.g.ents[1].health < health);
  m.frame(4);
  CHECK(m.g.ents[1].health < health - 20);  // more than one nail found him
  CHECK(m.g.log.find("by MOD_NAIL") != std::string::npos || m.g.ents[1].health > 0);
  // The chaingun waits 30 ms between shots: a held trigger fires every frame of 50.
  m.held[0].weapon = gc::kQ3Chaingun;
  m.frame(40);  // the nailgun's second, then the switch
  const int32_t shots = m.g.clients[0].accuracy_shots;
  m.held[0].buttons = gc::kQ3ButtonAttack;
  m.frame(10);
  m.held[0].buttons = 0;
  CHECK(m.g.clients[0].accuracy_shots - shots == 10);
}

TEST(a_mine_sticks_arms_and_bursts_on_whom_it_finds_but_spares_its_owner) {
  Match m;
  m.g.set.cheats = true;
  m.g.set.team_arena = true;
  m.start();
  m.join(0, "Anna");
  m.join(1, "Bo");
  m.frame(4);
  m.type(0, "give all");
  m.place(0, {-450, 0, 24}, 0);
  m.place(1, {300, 300, 24}, 0);
  fire_once(m, gc::kQ3ProxLauncher);
  m.frame(10);
  std::vector<int32_t> mines = of_class(m.g, "prox mine");
  CHECK(mines.size() == 1);
  sv::Q3Ent& mine = m.g.ents[mines[0]];
  CHECK(mine.think == sv::Q3Think::mine_arm && mine.s.pos.kind == gc::kQ3TrStationary);
  CHECK(!mine.take_damage);
  m.frame(40);  // armed: it ticks and watches
  CHECK(mine.take_damage && mine.s.loop_sound != 0 &&
        of_class(m.g, "proxmine_trigger").size() == 1);
  // Its owner walks over it: it goes off and leaves him whole.
  const sh::Vec3f under = mine.r.origin;
  m.place(0, under + sh::Vec3f{40, 0, 24}, 0);
  m.frame();
  CHECK(of_class(m.g, "proxmine_trigger").empty() && mine.s.loop_sound == 0);
  const int32_t anna = m.g.ents[0].health;
  m.place(1, under + sh::Vec3f{-40, 0, 24}, 0);
  const int32_t bo = m.g.ents[1].health;
  m.frame(20);
  CHECK(of_class(m.g, "prox mine").empty());
  CHECK(m.g.ents[0].health >= anna - 1);  // a second's count-down at most
  CHECK(m.g.ents[1].health < bo - 30);
  // One fired into a player sticks to him unseen, ticks, and bursts on him ten seconds later.
  m.place(0, {-300, 0, 24}, 0, 10);
  m.place(1, {-200, 0, 24}, 180);
  m.frame(40);
  m.type(1, "give health");
  m.held[0].buttons = gc::kQ3ButtonAttack;
  m.frame();
  m.held[0].buttons = 0;
  m.frame(4);
  CHECK(m.g.clients[1].ps.entity_flags & gc::kQ3EfTicking);
  mines = of_class(m.g, "prox mine");
  CHECK(mines.size() == 1 && m.g.ents[mines[0]].think == sv::Q3Think::mine_on_player);
  m.frame(210);
  CHECK(of_class(m.g, "prox mine").empty() && !(m.g.clients[1].ps.entity_flags & gc::kQ3EfTicking));
  CHECK(m.g.log.find("Anna killed Bo by MOD_PROXIMITY_MINE") != std::string::npos ||
        m.g.ents[1].health < 100);
}

std::string powers_map() {
  return std::string(kArena) + R"({
"classname" "item_guard"
"origin" "0 -400 24"
}
{
"classname" "item_scout"
"origin" "-400 -400 24"
}
{
"classname" "item_ammoregen"
"origin" "400 -400 24"
}
)";
}

TEST(a_persistent_power_is_held_one_at_a_time_and_stands_again_when_its_holder_dies) {
  Match m;
  m.g.set.team_arena = true;
  m.start(powers_map());
  m.join(0, "Anna");
  m.join(1, "Bo");
  m.frame(4);
  const int32_t guard = sv::q3_find_class(m.g, -1, "item_guard");
  const int32_t scout = sv::q3_find_class(m.g, -1, "item_scout");
  CHECK(guard >= 0 && scout >= 0);
  // The guard: health, its most and armour all doubled.
  m.place(0, m.g.ents[guard].r.origin, 0);
  m.frame(2);
  const gc::Q3PlayerState& anna = m.g.clients[0].ps;
  CHECK(gc::q3_persistent_of(anna.stats[gc::kQ3StatPersistent]) == gc::kQ3PowerGuard);
  CHECK(anna.stats[gc::kQ3StatMaxHealth] == 200 && anna.stats[gc::kQ3StatArmor] == 200);
  CHECK(m.g.ents[0].health >= 199 && m.g.ents[guard].r.contents == 0);
  CHECK(anna.powerups[gc::kQ3PowerGuard] == m.g.level.time);
  // One at a time: the scout stays where it is.
  m.place(0, m.g.ents[scout].r.origin, 0);
  m.frame(2);
  CHECK(m.g.ents[scout].r.contents == gc::kQ3Trigger);
  // Bo takes it: no armour, half again as fast.
  m.place(0, {200, 200, 24}, 0);
  m.place(1, m.g.ents[scout].r.origin, 0);
  m.frame(2);
  const gc::Q3PlayerState& bo = m.g.clients[1].ps;
  CHECK(gc::q3_persistent_of(bo.stats[gc::kQ3StatPersistent]) == gc::kQ3PowerScout);
  CHECK(bo.stats[gc::kQ3StatArmor] == 0 && bo.speed == 480);
  // Anna dies: her guard stands at its place again, and she is plain again when she is back.
  sh::Vec3f up{0, 0, 1};
  sv::q3_damage(
      m.g, m.g.ents[0],
      {.damage = 1000, .means = gc::kQ3MeansRailgun, .inflictor = 1, .attacker = 1, .dir = &up});
  CHECK(anna.stats[gc::kQ3StatPersistent] == 0 && m.g.ents[guard].r.contents == gc::kQ3Trigger);
}

TEST(the_ammo_regen_grows_rounds_back_and_quickens_the_weapon) {
  Match m;
  m.g.set.team_arena = true;
  m.start(powers_map());
  m.join(0, "Anna");
  m.frame(4);
  const int32_t regen = sv::q3_find_class(m.g, -1, "item_ammoregen");
  m.place(0, m.g.ents[regen].r.origin, 0);
  m.frame(2);
  gc::Q3PlayerState& anna = m.g.clients[0].ps;
  CHECK(gc::q3_persistent_of(anna.stats[gc::kQ3StatPersistent]) == gc::kQ3PowerAmmoRegen);
  anna.ammo[gc::kQ3RocketLauncher] = 0;
  anna.ammo[gc::kQ3Machinegun] = 48;
  m.frame(40);  // two seconds: a rocket every 1.75 s, four bullets a second up to 50
  CHECK(anna.ammo[gc::kQ3RocketLauncher] == 1 && anna.ammo[gc::kQ3Machinegun] == 50);
}

// Gives player `n` the pack's held item `held` and has him use it.
void use_held(Match& m, int n, int32_t held) {
  gc::Q3PlayerState& ps = m.g.clients[n].ps;
  if (held >= 0) ps.stats[gc::kQ3StatHoldable] = gc::q3_find_item(gc::kQ3ItemHoldable, held, true);
  if (held == gc::kQ3HoldKamikaze) ps.entity_flags |= gc::kQ3EfKamikaze;
  m.held[n].buttons = gc::kQ3ButtonUseHoldable;
  m.frame();
  m.held[n].buttons = 0;
  m.frame();
}

std::string kamikaze_map() {
  return std::string(kArena) + R"({
"classname" "holdable_kamikaze"
"origin" "-400 -400 24"
}
)";
}

TEST(the_kamikaze_kills_its_holder_and_everyone_near_and_a_dead_holder_goes_off_later) {
  Match m;
  m.g.set.team_arena = true;
  m.start(kamikaze_map());
  m.join(0, "Anna");
  m.join(1, "Bo");
  m.join(2, "Cy");
  m.frame(4);
  // Taken, it shows on its holder.
  const int32_t item = sv::q3_find_class(m.g, -1, "holdable_kamikaze");
  m.place(0, m.g.ents[item].r.origin, 0);
  m.frame(2);
  CHECK(m.g.clients[0].ps.entity_flags & gc::kQ3EfKamikaze);
  m.place(0, {-200, 0, 24}, 0);
  m.place(1, {-100, 0, 24}, 0);
  m.place(2, {480, 480, 24}, 0);
  use_held(m, 0, -1);
  CHECK(m.g.ents[0].health <= 0 && m.g.log.find("by MOD_KAMIKAZE") != std::string::npos);
  CHECK(of_class(m.g, "kamikaze").size() == 1);
  const int32_t cy = m.g.ents[2].health;
  // The shock wave knocks Bo away first; the burning sphere, growing faster than he flies,
  // catches him. Cy, far off, only feels the shock wave.
  m.frame(40);
  CHECK(m.g.ents[1].health <= 0 &&
        m.g.log.find("Anna killed Bo by MOD_KAMIKAZE") != std::string::npos);
  CHECK(m.g.ents[2].health > 0 && m.g.ents[2].health <= cy - 25);
  CHECK(of_class(m.g, "kamikaze").empty());
  // Cy dies holding one: five seconds later it goes off from where he lies, his blast.
  m.place(2, {0, 0, 24}, 0);
  m.g.clients[2].ps.stats[gc::kQ3StatHoldable] =
      gc::q3_find_item(gc::kQ3ItemHoldable, gc::kQ3HoldKamikaze, true);
  m.g.clients[2].ps.entity_flags |= gc::kQ3EfKamikaze;
  m.frame();
  sh::Vec3f up{0, 0, 1};
  sv::q3_damage(m.g, m.g.ents[2],
                {.damage = m.g.ents[2].health + 10, .means = gc::kQ3MeansRailgun, .dir = &up});
  CHECK(of_class(m.g, "kamikaze timer").size() == 1);
  m.frame(40);  // he comes back: the timer waits on his body now
  m.held[2].buttons = gc::kQ3ButtonAttack;
  m.frame(2);
  m.held[2].buttons = 0;
  CHECK(m.g.ents[2].health > 0);
  const std::vector<int32_t> timer = of_class(m.g, "kamikaze timer");
  CHECK(timer.size() == 1 && m.g.ents[timer[0]].activator != 2);
  m.frame(62);
  const std::vector<int32_t> blast = of_class(m.g, "kamikaze");
  CHECK(of_class(m.g, "kamikaze timer").empty() && blast.size() == 1);
  CHECK(!blast.empty() && m.g.ents[blast[0]].activator == 2);
}

TEST(a_portal_drops_its_way_out_then_its_way_in_and_kills_once_the_way_out_is_broken) {
  Match m;
  m.g.set.team_arena = true;
  m.start();
  m.join(0, "Anna");
  m.join(1, "Bo");
  m.frame(4);
  m.place(0, {-300, 300, 24}, 0);
  use_held(m, 0, gc::kQ3HoldPortal);
  const std::vector<int32_t> out = of_class(m.g, "hi_portal destination");
  CHECK(out.size() == 1);
  CHECK(m.g.clients[0].ps.stats[gc::kQ3StatHoldable] ==
        gc::q3_find_item(gc::kQ3ItemHoldable, gc::kQ3HoldPortal, true));
  m.place(0, {300, -300, 24}, 0);
  use_held(m, 0, -1);
  const std::vector<int32_t> in = of_class(m.g, "hi_portal source");
  CHECK(in.size() == 1 && m.g.clients[0].ps.stats[gc::kQ3StatHoldable] == 0);
  m.place(0, {0, 0, 24}, 0);
  m.frame(25);  // open after a second
  CHECK(m.g.ents[in[0]].touch == sv::Q3Touch::portal);
  m.place(1, m.g.ents[in[0]].r.origin, 0);
  m.frame();
  CHECK(sh::length(m.at(1) - m.g.ents[out[0]].r.origin) < 40);
  // The way out broken, the way in kills.
  sv::q3_damage(m.g, m.g.ents[out[0]],
                {.damage = 300, .means = gc::kQ3MeansRailgun, .attacker = 0});
  CHECK(of_class(m.g, "hi_portal destination").empty());
  m.place(1, m.g.ents[in[0]].r.origin, 0);
  m.frame();
  CHECK(m.g.ents[1].health <= 0 && m.g.log.find("by MOD_TELEFRAG") != std::string::npos);
}

TEST(the_sphere_holds_its_holder_still_and_unharmed_but_a_mine_on_him_bursts_it) {
  Match m;
  m.g.set.cheats = true;
  m.g.set.team_arena = true;
  m.start();
  m.join(0, "Anna");
  m.join(1, "Bo");
  m.frame(4);
  m.type(1, "give all");
  m.place(0, {-200, 0, 24}, 180);
  m.place(1, {-300, 0, 24}, 0, 10);
  use_held(m, 0, gc::kQ3HoldInvulnerability);
  const gc::Q3PlayerState& anna = m.g.clients[0].ps;
  CHECK(anna.powerups[gc::kQ3PowerInvulnerability] == m.g.level.time);
  // Nothing moves her, nothing hurts her; the hit ripples the sphere.
  m.held[0].forward_move = 127;
  m.frame(4);
  m.held[0].forward_move = 0;
  CHECK(sh::length(m.at(0) - sh::Vec3f{-200, 0, 24}) < 1);
  const int32_t health = m.g.ents[0].health;
  sh::Vec3f way{1, 0, 0};
  const sh::Vec3f from{-260, 0, 40};
  sv::q3_damage(
      m.g, m.g.ents[0],
      {.damage = 100, .means = gc::kQ3MeansRailgun, .attacker = 1, .dir = &way, .point = &from});
  CHECK(m.g.ents[0].health == health);
  bool rippled = false;
  for (int32_t n = gc::kQ3MaxClients; n < m.g.level.entity_count; ++n)
    rippled |= m.g.ents[n].in_use &&
               m.g.ents[n].s.type ==
                   gc::kQ3KindEvents + static_cast<int32_t>(gc::kQ3EvInvulnerabilityImpact);
  CHECK(rippled);
  // A rail at her glances off the sphere: a trail to where it met it and one on from there (up,
  // shot from above her middle), and she is still unharmed.
  const auto events_of = [&m](int32_t event) {
    std::vector<const sv::Q3Ent*> found;
    for (int32_t n = gc::kQ3MaxClients; n < m.g.level.entity_count; ++n)
      if (m.g.ents[n].in_use && m.g.ents[n].s.type == gc::kQ3KindEvents + event)
        found.push_back(&m.g.ents[n]);
    return found;
  };
  m.held[1].weapon = gc::kQ3Railgun;
  m.frame(20);
  const int32_t before_rail = m.g.ents[0].health;  // more than 100 counts down by itself
  m.held[1].buttons = gc::kQ3ButtonAttack;
  m.frame();
  m.held[1].buttons = 0;
  const std::vector<const sv::Q3Ent*> trails = events_of(gc::kQ3EvRailTrail);
  CHECK(trails.size() == 2);
  if (trails.size() == 2) {
    const sh::Vec3f second_from = gc::q3_vec(trails[1]->s.origin2);
    CHECK(sh::length(second_from - m.at(0)) < 48);    // it starts at the sphere
    CHECK(trails[1]->s.pos.base[2] > second_from.z);  // and goes up
  }
  CHECK(m.g.ents[0].health >= before_rail - 1);
  m.frame(40);  // the railgun ready again
  // A mine stuck on her bursts in two seconds, through the sphere, and ends it.
  m.held[1].weapon = gc::kQ3ProxLauncher;
  m.frame(20);
  m.held[1].buttons = gc::kQ3ButtonAttack;
  m.frame();
  m.held[1].buttons = 0;
  m.frame(4);
  CHECK(anna.entity_flags & gc::kQ3EfTicking);
  m.frame(40);
  CHECK(m.g.ents[0].health <= 0 &&
        m.g.log.find("Bo killed Anna by MOD_JUICED") != std::string::npos);
  CHECK(m.g.clients[0].invulnerable_until == 0 && of_class(m.g, "prox mine").empty());
}

// A mine stuck on a door rides up with it, its watched room too.
TEST(a_mine_stuck_on_a_door_rides_with_it) {
  Match m;
  m.g.set.team_arena = true;
  m.start();
  m.join(0, "Anna");
  m.frame(4);
  int door = -1;
  for (int n = gc::kQ3MaxClients; n < m.g.level.entity_count; ++n)
    if (m.g.ents[n].in_use && m.g.ents[n].class_name == "func_door") door = n;
  CHECK(door >= 0);
  if (door < 0) return;
  const sv::Q3Ent& d = m.g.ents[door];
  // Thrown, then stuck on the door's near face, facing the way it came from.
  const sh::Vec3f face{(d.r.absmin.x + d.r.absmax.x) / 2, d.r.absmin.y - 1,
                       (d.r.absmin.z + d.r.absmax.z) / 2};
  sv::q3_fire_mine(m.g, m.g.ents[0], face - sh::Vec3f{0, 40, 0}, {0, 1, 0}, 1);
  int mine = -1;
  for (int n = gc::kQ3MaxClients; n < m.g.level.entity_count; ++n)
    if (m.g.ents[n].in_use && m.g.ents[n].s.weapon == gc::kQ3ProxLauncher) mine = n;
  CHECK(mine >= 0);
  if (mine < 0) return;
  gc::Q3Trace hit{};
  hit.end = face;
  hit.normal = {0, -1, 0};
  hit.entity = door;
  sv::q3_mine_land(m.g, m.g.ents[mine], hit, m.g.ents[door]);
  m.frame(50);  // armed: its room watched
  const sv::Q3Ent& stuck = m.g.ents[mine];
  CHECK(stuck.activator >= 0);
  const float mine_z = stuck.s.pos.base[2], door_z = d.r.origin.z;
  m.place(0, {0, -400, 24}, 90);  // far from the mine's room
  m.frame(2);
  sv::q3_use(m.g, m.g.ents[door], 0);  // the door opens upward
  m.frame(30);
  const float rose = d.r.origin.z - door_z;
  CHECK(rose > 8);
  CHECK(stuck.in_use && std::abs(stuck.s.pos.base[2] - mine_z - rose) < 0.01f);
  if (stuck.activator >= 0)
    CHECK(std::abs(m.g.ents[stuck.activator].r.origin.z - stuck.s.pos.base[2]) < 0.01f);
}

TEST(a_match_ends_at_its_limit_and_asks_for_the_next) {
  Match m;
  m.g.set.cheats = true;
  m.g.set.frag_limit = 1;
  m.start();
  m.join(0, "Anna");
  m.join(1, "Bo");
  m.frame(4);
  m.type(1, "kill");  // a point lost is no frag
  m.frame(60);
  CHECK(m.g.level.intermission_time == 0);
  m.held[1].buttons = gc::kQ3ButtonAttack;
  m.frame(2);
  m.held[1].buttons = 0;
  sh::Vec3f up{0, 0, 1};
  sv::q3_damage(m.g, m.g.ents[1],
                {.damage = 500, .means = 0, .inflictor = 0, .attacker = 0, .dir = &up});
  m.frame(2);
  CHECK(m.sent(-1, "print \"Anna^7 hit the fraglimit.\n\""));
  m.frame(30);
  CHECK(m.g.level.intermission_time != 0);
  CHECK(m.g.config[sv::kQ3CsIntermission] == "1");
  CHECK(m.g.clients[0].ps.move_type == gc::kQ3MoveIntermission);
  CHECK(m.at(0).z == 300 && m.at(1).z == 300);
  CHECK(m.sent(0, "scores 2 "));
  // Both ready after the ten seconds: the server is asked for the next map.
  m.frame(220);
  m.held[0].buttons = m.held[1].buttons = gc::kQ3ButtonAttack;
  m.frame(2);
  m.held[0].buttons = m.held[1].buttons = 0;
  m.frame(4);
  CHECK(!m.g.console.empty() && m.g.console.back() == "vstr nextmap");
}

// A rule changed while a match is on is told to everyone by its name; a level's start tells
// nothing of the rules it started by.
TEST(a_rule_changed_in_a_match_is_told_to_everyone) {
  Match m;
  m.g.set.frag_limit = 30;
  m.start();
  m.join(0, "Anna");
  m.frame(4);
  CHECK(!m.sent(-1, "print \"Server: "));
  size_t from = m.g.out.size();
  m.g.set.frag_limit = 15;
  m.g.set.gravity = 400.5f;
  m.g.set.friendly_fire = true;
  m.frame();
  CHECK(m.sent(-1, "print \"Server: fraglimit changed to 15\n\"", from));
  CHECK(m.sent(-1, "print \"Server: g_gravity changed to 400.5\n\"", from));
  CHECK(m.sent(-1, "print \"Server: g_friendlyFire changed to 1\n\"", from));
  from = m.g.out.size();
  m.frame(3);  // told once
  CHECK(!m.sent(-1, "print \"Server: ", from));
  m.g.set.speed = 400;
  m.frame();
  CHECK(m.sent(-1, "print \"Server: g_speed changed to 400\n\"", from));
}

TEST(the_same_calls_give_the_same_match) {
  auto play = [](uint32_t seed) {
    auto m = std::make_unique<Match>();
    m->g.set.cheats = true;
    m->start(kArena, seed);
    m->join(0, "Anna");
    m->join(1, "Bo");
    m->frame(4);
    m->type(0, "give all");
    m->held[0].weapon = gc::kQ3Shotgun;
    m->held[0].forward_move = 127;
    m->held[1].right_move = 127;
    m->held[1].buttons = gc::kQ3ButtonAttack;
    m->frame(40);
    m->held[0].buttons = gc::kQ3ButtonAttack;
    m->held[0].up_move = 127;
    m->frame(160);
    return m;
  };
  const auto a = play(7), b = play(7), c = play(8);
  auto same = [](const Match& x, const Match& y) {
    for (int n = 0; n < gc::kQ3MaxEntities; ++n)
      if (words(x.g.ents[n].s) != words(y.g.ents[n].s)) return false;
    for (int n = 0; n < 2; ++n)
      if (words(x.g.clients[n].ps) != words(y.g.clients[n].ps)) return false;
    return x.g.out.size() == y.g.out.size() && x.g.log == y.g.log;
  };
  CHECK(same(*a, *b));
  CHECK(!same(*a, *c));
}
