// Tests: where Quake II's monsters' shots leave from
// (games/shooters_edge/games/q2/defs/q2_muzzles.hpp, games/q2/server/q2_monster_muzzle.cpp): the
// gun's own place for each kind and shot, every barrel of a rack, a muzzle past a wall, and the
// berserker's two blows on their own frames.
//
// ge:summary Tests: Quake II's monsters' muzzles, racks, blocked muzzles, the berserker's frames
// ge:keywords test q2 monster muzzle gun-place flash-value barrel berserker
// ge:skill shooter testing
// ge:test tests/shooters_edge_q2_muzzles_test.cpp
#include <array>
#include <cmath>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#if SE_BUILT_Q1
#include "shooters_edge/games/q1/defs/q1_muzzles.hpp"
#endif
#include "shooters_edge/games/q2/defs/q2_muzzles.hpp"
#include "shooters_edge/games/q2/server/q2_combat.hpp"
#include "shooters_edge/games/q2/server/q2_map.hpp"
#include "shooters_edge/games/q2/server/q2_monster_ai.hpp"
#include "shooters_edge/games/q2/server/q2_monsters.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"

namespace gc = ge::classic;

namespace {

namespace br = ge::bsp;
namespace ro = ge::classic::roster;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;
namespace ai = shooters_edge::server::monster_ai;

// One monster `kind` at `x`, facing the player at x -600, in a hall whose east wall is at 1024.
struct Range {
  sv::RulesRunner r;
  uint32_t sequence = 0;
  sv::Q2Server& s() const { return *sv::q2_of(r); }
  sv::Q2Monster& m() const { return s().monsters[0]; }
  sv::Q2Entity& e() const { return s().entities[size_t(m().entity)]; }
  void run(int ticks) {  // of 13 ms, the player standing
    for (int i = 0; i < ticks; i++) {
      sh::Packet pk;
      pk.client = 0;
      pk.sequence = ++sequence;
      sh::MoveCmd c;
      c.msec = 13;
      pk.cmds[0] = pk.cmds[1] = pk.cmds[2] = c;
      r.frame(&pk, 1);
    }
  }
};

std::unique_ptr<Range> range(const char* kind, int x = 0, gc::Q2Pack pack = gc::Q2Pack::base) {
  br::BrushWorld w;
  w.models.resize(1);
  const auto slab = [&w](float x0, float z0, float x1, float z1) {
    const float lo[3] = {x0, -256, z0}, hi[3] = {x1, 256, z1};
    w.models[0].push_back(br::box_brush(lo, hi, sh::kSqSolid, "world/wall"));
  };
  slab(-1024, -16, 1024, 0);
  slab(-1024, 512, 1024, 528);
  slab(-1040, 0, -1024, 512);
  slab(1024, 0, 1040, 512);
  const auto thing = [&w](const char* name, int at, const char* angle) {
    br::Entity e;
    e.pairs = {{"classname", name}, {"origin", std::to_string(at) + " 0 65"}, {"angle", angle}};
    w.entities.push_back(std::move(e));
  };
  thing("info_player_start", -600, "0");
  thing(kind, x, "180");
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(br::write_brush_world(w, &bytes, &error), error);
  auto map = std::make_shared<br::Map>();
  CHECK_MSG(br::read_bsp(bytes, map.get(), &error), error);
  auto h = std::make_unique<Range>();
  sv::Q2ServerOptions o;
  o.pack = pack;
  h->r = sv::q2_runner(sv::make_q2_server(o));
  h->r.console("deathmatch 0");
  h->r.console("skill 1");
  sv::MapSpec spec;
  spec.name = "hall";
  spec.brushes = map;
  CHECK_MSG(h->r.start(spec, error), error);
  h->r.connect(0, "Ana", false, false);
  h->run(20);
  CHECK(!h->s().monsters.empty());  // some bring others with them
  h->s().out.events.clear();
  h->m().enemy = 0;
  h->m().attack = 2;
  return h;
}

bool near(sh::Vec3f a, sh::Vec3f b) { return sh::length(a - b) < 0.05f; }

// The flashes attack `slot` shows as shot `n`: where each starts and the value it sends.
struct Shown {
  sh::Vec3f at;
  int value;
};
std::vector<Shown> fire(Range& h, int slot, int n = 0) {
  h.s().out.events.clear();
  ai::shoot(h.s(), h.m(), ai::attack_at(h.m(), slot), n);
  std::vector<Shown> out;
  for (const sv::NetEvent& ev : h.s().out.events)
    if (ev.text.starts_with("te_monster_flash."))
      out.push_back({ev.origin, static_cast<int>(ev.values[3])});
  return out;
}

}  // namespace

// Facing west (yaw 180): ahead is -x, its right is +y.
TEST(each_kinds_shot_leaves_from_its_own_gun) {
  struct Row {
    const char* kind;
    int slot, n;
    sh::Vec3f from;  // ahead, right, up
    int value;
    gc::Q2Pack pack = gc::Q2Pack::base;
  };
  constexpr auto kXatrix = gc::Q2Pack::reckoning;
  constexpr auto kRogue = gc::Q2Pack::ground_zero;
  const Row rows[] = {
      {"monster_soldier_light", 2, 0, {12.72f, 9.24f, 9.36f}, 39},
      {"monster_soldier", 2, 0, {12.72f, 9.24f, 9.36f}, 41},
      {"monster_soldier_ss", 2, 5, {9.12f, 11.16f, 0.96f}, 88},
      {"monster_infantry", 2, 9, {26.6f, 7.1f, 13.1f}, 26},
      {"monster_gunner", 3, 2, {5.29f, -19.32f, 8.395f}, 55},
      {"monster_tank", 2, 1, {16.6f, -21.5f, 30.1f}, 2},
      {"monster_tank_commander", 3, 2, {8.3f, 17.8f, 49.5f}, 25},
      {"monster_tank", 4, 9, {-6.5f, 41.2f, 24.1f}, 13},
      {"monster_flyer", 2, 3, {12.1f, -7.4f, -14.5f}, 59},
      {"monster_supertank", 3, 0, {16, -22.5f, 91.2f}, 70},
      {"monster_supertank", 3, 2, {16, -42.8f, 83.3f}, 72},
      {"monster_makron", 3, 3, {2, -7.6f, 59.5f}, 102},
      {"monster_makron", 4, 0, {-17.3f, 7.8f, 72.4f}, 119},
      {"monster_soldier_ripper", 2, 1, {12.72f, 9.24f, 9.36f}, 39, kXatrix},
      {"monster_soldier_hypergun", 2, 1, {12.72f, 9.24f, 9.36f}, 17, kXatrix},
      {"monster_boss5", 3, 1, {16, -33.4f, 86.7f}, 71, kXatrix},
      {"monster_daedalus", 2, 0, {32.5f, -0.8f, 10}, 145, kRogue},
      {"monster_medic_commander", 2, 0, {12.1f, 5.4f, 16.5f}, 146, kRogue},
      {"monster_stalker", 2, 0, {24, 0, 6}, 144, kRogue},
  };
  for (const Row& w : rows) {
    auto h = range(w.kind, 0, w.pack);
    const std::vector<Shown> got = fire(*h, w.slot, w.n);
    CHECK_MSG(got.size() == 1, w.kind);
    if (got.empty()) continue;
    const sh::Vec3f want = h->e().origin + sh::Vec3f{-w.from.x, w.from.y, w.from.z};
    CHECK_MSG(near(got[0].at, want), std::string(w.kind) + ": " +
                                         std::to_string(got[0].at.x - h->e().origin.x) + " " +
                                         std::to_string(got[0].at.y - h->e().origin.y) + " " +
                                         std::to_string(got[0].at.z - h->e().origin.z));
    CHECK_MSG(got[0].value == w.value, std::string(w.kind) + " " + std::to_string(got[0].value));
  }
}

#if SE_BUILT_Q1  // Quake's monsters, mixed in
// Classic remix's `cr_monsters q1`: each shoots from where it does in Quake, not from its eye.
TEST(quakes_monsters_under_q2_rules_shoot_from_where_they_do_in_quake) {
  for (const char* kind :
       {"monster_army", "monster_enforcer", "monster_ogre", "monster_wizard", "monster_zombie",
        "monster_hell_knight", "monster_shalrath", "monster_shambler"}) {
    auto h = range(kind);
    for (int n = 0; n < 2; n++) {
      const gc::Q1ShotPlace want = gc::q1_muzzle(kind, n);
      CHECK_MSG(want.known, kind);
      const ai::Muzzle got = ai::muzzle_of(h->s(), h->m(), ai::attack_at(h->m(), 2), n);
      const sh::Vec3f at =
          h->e().origin + sh::Vec3f{-want.at.ahead, want.at.right, want.at.up};  // facing west
      CHECK_MSG(near(got.from, at), kind);
      CHECK_MSG(got.value == 0, kind);  // no gun of Quake II's: no flash value
    }
  }
  // The ogre's grenade starts low and is thrown level: no steeper than from its eye.
  auto h = range("monster_ogre");
  ai::shoot(h->s(), h->m(), ai::attack_at(h->m(), 2), 0);
  int live = 0;
  for (const sv::Q2Missile& k : h->s().missiles) {
    if (!k.live) continue;
    live++;
    CHECK(near(k.origin, h->e().origin));
    CHECK_MSG(std::abs(k.velocity.z - 200) < 20, std::to_string(k.velocity.z));
  }
  CHECK(live == 1);
}
#endif

TEST(two_guns_and_a_rack_of_rockets_fire_from_every_barrel) {
  auto jorg = range("monster_jorg");
  std::vector<Shown> got = fire(*jorg, 2, 4);
  CHECK(got.size() == 2 && got[0].value == 124 && got[1].value == 130);
  CHECK(near(got[0].at, ai::gun_at(jorg->e(), gc::q2_muzzle(124))));
  CHECK(near(got[1].at, ai::gun_at(jorg->e(), gc::q2_muzzle(130))));
  CHECK(got[0].at.y < jorg->e().origin.y && got[1].at.y > jorg->e().origin.y);  // left, right
  for (const gc::Q2Pack pack : {gc::Q2Pack::base, gc::Q2Pack::ground_zero}) {
    auto hornet = range("monster_boss2", 0, pack);
    got = fire(*hornet, 3);
    CHECK(got.size() == 4 && got[0].value == 78 && got[3].value == 81);
    std::vector<float> across;
    for (const sv::Q2Missile& k : hornet->s().missiles)
      if (k.live) across.push_back(k.origin.y - hornet->e().origin.y);
    CHECK(across.size() == 4);
    for (size_t i = 0; i < across.size(); i++)
      CHECK_MSG(std::abs(across[i] - (std::array<float, 4>{16, 8, -8, -16})[i]) < 0.01f,
                std::to_string(across[i]));
  }
}

TEST(a_ducked_soldier_fires_from_his_low_gun) {
  auto h = range("monster_soldier_light");
  h->m().duck_frame = 2;
  const std::vector<Shown> got = fire(*h, 2);
  CHECK(got.size() == 1 && got[0].value == 83 &&
        std::abs(got[0].at.z - h->e().origin.z + 3.24f) < 0.01f);
}

// Its second death alone: a round a frame of the burst, each from its own place, then no more.
TEST(a_trooper_thrown_back_fires_a_round_a_frame_as_it_dies) {
  for (const int run : {0, 1, 2}) {
    auto h = range("monster_infantry");
    CHECK(sv::monster_damage(h->s(), h->m().entity, 0, 110, {}));
    CHECK(h->m().dead);
    h->m().death_run = run;
    h->s().out.events.clear();
    std::vector<int> values;
    for (int i = 0; i < 320; i++) {  // 4 s
      h->run(1);
      for (const sv::NetEvent& ev : h->s().out.events)
        if (ev.text.starts_with("te_monster_flash."))
          values.push_back(static_cast<int>(ev.values[3]));
      h->s().out.events.clear();
    }
    CHECK_MSG(values.size() == (run == 1 ? 12 : 0), std::to_string(values.size()));
    for (size_t i = 0; i < values.size(); i++) CHECK(values[i] == 27 + int(i));
  }
}

TEST(what_stands_between_a_monster_and_its_muzzle_takes_the_shot) {
  auto h = range("monster_soldier_light", 1000);  // its gun held through the wall at 1024
  const sh::Vec3f past = h->e().origin + sh::Vec3f{60, 0, 0};
  ai::fire_bolt(h->s(), h->m(), ai::attack_at(h->m(), 2), past, {1, 0, 0});
  int live = 0;
  for (const sv::Q2Missile& k : h->s().missiles)
    if (k.live) live++, CHECK(k.origin.x < 1024);
  CHECK(live == 1);
  h->run(6);
  for (const sv::Q2Missile& k : h->s().missiles) CHECK(!k.live);
  auto g = range("monster_soldier", 1000);
  ai::fire_bullet(g->s(), g->m(), ai::attack_at(g->m(), 2), g->e().origin + sh::Vec3f{60, 0, 0},
                  {-1, 0, 0});  // back at the hall: still the wall's
  bool hit = false;
  for (const sv::NetEvent& ev : g->s().out.events)
    if (ev.text == "te_gunshot") hit = std::abs(ev.origin.x - 1024) < 1;
  CHECK(hit);
}

// The spike lands on its fourth frame of eight, the club on its ninth of twelve, and he is free to
// move as each ends.
TEST(the_berserkers_spike_and_club_play_their_own_frames) {
  const gc::SqMonsterPoses* t = gc::sq_monster_poses("monster_berserk");
  CHECK(t != nullptr);
  if (t == nullptr) return;
  CHECK(t->attack[0][0].first == 76 && t->attack[0][0].last == 83);
  CHECK(t->attack[1][0].first == 84 && t->attack[1][0].last == 95 && t->attack[0][1].none());
  const int lands[2] = {79, 92};
  for (int blow = 0; blow < 2; blow++) {
    auto h = range("monster_berserk");
    h->s().players[0].health = 100;
    h->run(8);  // the frame's phase set: the next frames are whole
    ai::begin_attack(h->s(), h->m(), blow);
    const double began = h->s().level_time;
    const gc::SqSpan& f = t->attack[blow][0];
    CHECK(std::abs(h->m().fire_at - began - 0.1 * (lands[blow] - f.first)) < 1e-4);
    CHECK(std::abs(h->m().busy_until - began - 0.1 * (f.last - f.first + 1)) < 1e-4);
    int seen = 0;
    bool swung = false;
    for (int i = 0; i < 110 && h->m().pose.frame != f.last; i++) {
      h->s().out.events.clear();
      h->run(1);
      if (h->m().pose.span.first == f.first) seen++;
      for (const sv::NetEvent& ev : h->s().out.events) swung |= ev.text == "berserk/attack.wav";
    }
    CHECK_MSG(seen > 0 && h->m().pose.frame == f.last, std::to_string(h->m().pose.frame));
    CHECK(swung);
  }
}
