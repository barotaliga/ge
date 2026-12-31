// Tests: Quake II's gibs (games/shooters_edge/games/q2/server/q2_gibs.hpp) on its runner in a
// floored hall: a player thrown apart leaves 4 small meats flying up and his head thrown and
// landing, spinning and coming to rest on the floor, his row his head, every piece gone within 20
// s; a tank's metal bounces before it rests; each monster names its set; the pieces' rows carry the
// gib bit; god mode wears the white shell; a piece listed mid-level leaves the players drawn as
// themselves.
//
// ge:summary Tests: Quake II's gibs thrown, spun, landed and gone; god mode's shell
// ge:keywords test q2 gibs meat head skull metal bounce god-mode shell
// ge:skill shooter testing
// ge:test tests/shooters_edge_q2_gibs_test.cpp
#include <memory>
#include <string>
#include <vector>

#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "shooters_edge/games/q2/defs/q2_move.hpp"
#include "shooters_edge/games/q2/server/q2_fight.hpp"
#include "shooters_edge/games/q2/server/q2_fight_internal.hpp"
#include "shooters_edge/games/q2/server/q2_gibs.hpp"
#include "shooters_edge/games/q2/server/q2_items.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"

namespace {

namespace br = ge::bsp;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;

std::shared_ptr<const br::Map> hall() {
  br::BrushWorld w;
  w.models.resize(1);
  const float floor_lo[3] = {-1024, -512, -16}, floor_hi[3] = {1024, 512, 0};
  const float roof_lo[3] = {-1024, -512, 1024}, roof_hi[3] = {1024, 512, 1040};
  w.models[0].push_back(br::box_brush(floor_lo, floor_hi, sh::kSqSolid, "world/floor"));
  w.models[0].push_back(br::box_brush(roof_lo, roof_hi, sh::kSqSolid, "world/roof"));
  br::Entity start;
  start.pairs = {{"classname", "info_player_start"}, {"origin", "-300 0 24"}, {"angle", "0"}};
  w.entities.push_back(start);
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(br::write_brush_world(w, &bytes, &error), error);
  auto map = std::make_shared<br::Map>();
  CHECK_MSG(br::read_bsp(bytes, map.get(), &error), error);
  return map;
}

struct Arena {
  sv::RulesRunner r;
  uint32_t sequence = 0;
  sv::Q2Server& s() const { return *sv::q2_of(r); }
};

std::unique_ptr<Arena> arena() {
  auto a = std::make_unique<Arena>();
  a->r = sv::q2_runner(sv::make_q2_server({}));
  a->r.console("deathmatch 1");
  sv::MapSpec map;
  map.name = "hall";
  map.brushes = hall();
  std::string error;
  CHECK_MSG(a->r.start(map, error), error);
  a->r.connect(0, "Ana", false, false);
  int32_t& x = sv::q2_of(a->r)->players[0].move.origin[0];
  x = static_cast<int16_t>(x - 64 * 8);  // off the start, so Ben's arrival does not telefrag her
  a->r.connect(1, "Ben", false, false);
  return a;
}

void run(Arena& a, int ticks) {
  for (int i = 0; i < ticks; i++) {
    sh::Packet packets[2];
    for (int c = 0; c < 2; c++) {
      packets[c].client = c;
      packets[c].sequence = ++a.sequence;
      sh::MoveCmd cmd;
      cmd.msec = 13;
      packets[c].cmds[0] = packets[c].cmds[1] = packets[c].cmds[2] = cmd;
    }
    a.r.frame(packets, 2);
  }
}

int live(const sv::Q2Server& s) {
  int n = 0;
  for (const sv::Q2Gib& g : s.gibs) n += g.live ? 1 : 0;
  return n;
}

TEST(a_player_thrown_apart_leaves_four_meats_and_his_head) {
  auto a = arena();
  run(*a, 80);
  sv::Q2Server& s = a->s();
  sv::Q2Player& ben = s.players[1];
  ben.health = -60;
  const float feet = float(ben.move.origin[2]) * 0.125f;
  sv::fight_kill(s, 1, 0, 0);
  CHECK(ben.gibbed);
  // He is his head: raised 32 units and thrown up by the blow.
  CHECK_MSG(float(ben.move.origin[2]) * 0.125f == feet + 32, std::to_string(ben.move.origin[2]));
  CHECK(ben.move.velocity[2] > 0);
  CHECK(live(s) == 4);
  for (const sv::Q2Gib& g : s.gibs) {
    if (!g.live) continue;
    CHECK(g.model == s.gib_models[0]);  // the small meat
    CHECK(g.velocity.z >= 200 && g.velocity.z <= 500);
    CHECK(g.velocity.x >= -300 && g.velocity.x <= 300);
    CHECK(g.spin.x >= 0 && g.spin.x <= 600 && g.spin.y >= 0 && g.spin.z >= 0);
    CHECK(!g.metal);
  }
  run(*a, 10);
  const sv::WorldEntity& row = a->r->world.entities[2];
  CHECK(row.modelindex == s.gib_models[ben.skull ? 6 : 5]);
  CHECK(row.skin == (ben.skull ? 0 : 1));
  // The pieces' rows carry the gib bit.
  int rows = 0;
  for (const sv::WorldEntity& e : a->r->world.entities)
    if (!e.free && e.effects == 2) rows++;
  CHECK(rows == 4);
  run(*a, 77 * 4);  // 4 s (a host tick is 13 ms): down on the floor, still
  for (const sv::Q2Gib& g : s.gibs) {
    if (!g.live) continue;
    CHECK(g.resting);
    CHECK_MSG(g.origin.z >= -0.5f && g.origin.z < 1, std::to_string(g.origin.z));
    CHECK(g.spin.x == 0 && g.velocity.z == 0);
  }
  // The head came down and lies on the floor (the gib's box: its origin at its bottom).
  CHECK(ben.move.type == ge::classic::Q2Type::gib);
  CHECK_MSG(ben.move.origin[2] >= 0 && ben.move.origin[2] <= 8, std::to_string(ben.move.origin[2]));
  CHECK(ben.move.velocity[2] == 0);
  run(*a, 77 * 18);  // past 20 s: all gone
  CHECK(live(s) == 0);
}

TEST(a_piece_listed_mid_level_leaves_players_drawn_as_themselves) {
  auto a = arena();
  run(*a, 20);
  sv::Q2Server& s = a->s();
  const size_t listed = s.models.size();
  sv::gibs_part_model(s, 2);  // a spawner's head, listed after the player's model
  CHECK(s.models.size() == listed + 1);
  run(*a, 2);
  const sv::WorldEntity& ana = a->r->world.entities[1];
  CHECK(ana.modelindex == s.player_model);
  CHECK(s.models[size_t(ana.modelindex)] == sv::kQ2PlayerModel);
}

TEST(metal_bounces_before_it_rests) {
  auto a = arena();
  run(*a, 40);
  sv::Q2Server& s = a->s();
  sv::gibs_throw(s, {{-24, -24, 0}, {24, 24, 64}, {}, 100, sv::SqGibSet::tank});
  CHECK(live(s) == 7);  // a meat, 4 metal, a chest and the gear
  int metal = 0;
  for (const sv::Q2Gib& g : s.gibs) metal += g.live && g.metal ? 1 : 0;
  CHECK(metal == 6);
  // Watch a metal piece: it meets the floor going down and leaves it going up at least once.
  int bounced = 0;
  float last_vz = 0;
  const int k = 1;  // the first metal piece thrown
  for (int f = 0; f < 80; f++) {
    sv::gibs_frame(s);
    s.level_time += 0.1;
    const float vz = s.gibs[k].velocity.z;
    if (last_vz < 0 && vz > 0) bounced++;
    last_vz = vz;
  }
  CHECK(s.gibs[k].metal);
  CHECK(bounced >= 1);
  CHECK(s.gibs[k].resting);
}

TEST(each_monster_names_its_pieces) {
  CHECK(ge::classic::q2_gibs::set_of("monster_infantry") == sv::SqGibSet::flesh);
  CHECK(ge::classic::q2_gibs::set_of("monster_soldier_ss") == sv::SqGibSet::soldier);
  CHECK(ge::classic::q2_gibs::set_of("monster_flipper") == sv::SqGibSet::small);
  CHECK(ge::classic::q2_gibs::set_of("monster_tank_commander") == sv::SqGibSet::tank);
  CHECK(ge::classic::q2_gibs::set_of("monster_makron") == sv::SqGibSet::makron);
  CHECK(ge::classic::q2_gibs::set_of("monster_supertank") == sv::SqGibSet::wreck);
}

TEST(god_mode_wears_a_white_shell) {
  auto a = arena();
  run(*a, 40);
  a->s().players[0].god = true;
  run(*a, 10);
  const sv::WorldEntity& row = a->r->world.entities[1];
  CHECK((row.effects & sv::kSqColourShellEffect) != 0);
  CHECK(row.render_fx == sv::kSqGodShellRender);
}

TEST(a_crush_god_mode_spares_him_is_remembered_and_no_other_hurt_is) {
  auto a = arena();
  run(*a, 40);
  sv::Q2Player& p = a->s().players[0];
  p.god = true;
  sv::detail::q2_fight::hurt(a->s(), 0, -1, {}, 50, 0, false, sv::kSqByLava);
  CHECK(p.crush_spared_at < 0);
  sv::detail::q2_fight::hurt(a->s(), 0, -1, {}, 50, 0, false, sv::kSqByCrush);
  CHECK(p.crush_spared_at == a->s().level_time);
}

}  // namespace
