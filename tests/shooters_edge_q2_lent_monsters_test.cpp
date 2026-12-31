// Tests: another game's monsters in Quake II's campaign (classic remix's `cr_monsters rtcw`,
// games/shooters_edge/games/q2/server/q2_lent_monster*.cpp), run by the rows both campaigns' tests
// share (shooters_edge_lent_rows.hpp) in a hall built here. A lent one counts, stands in its row's
// box with its row's health by the skill and shows its row's frames; it notices the player and
// hurts him, or comes to where it can; each strike does its harm and is told as its row says; a
// killed riser lies, gets up whole and is counted once, dead for good after; a blow its row takes
// nothing of leaves it whole; two of one side never fight; a game saved with them in it goes on the
// same; and one nobody lends is the level's own it stood for.
//
// ge:summary Tests: lent monsters in Quake II's rules: spawn, think, every strike, rising, saves
// ge:keywords test q2 lent-monsters cr_monsters monster_lent strikes rises obituary save remix
// ge:skill shooter testing
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "shooters_edge/games/q2/server/q2_fight.hpp"
#include "shooters_edge/games/q2/server/q2_fight_kit.hpp"
#include "shooters_edge/games/q2/server/q2_lent_monsters.hpp"
#include "shooters_edge/games/q2/server/q2_map.hpp"
#include "shooters_edge/games/q2/server/q2_monsters.hpp"
#include "shooters_edge/games/q2/server/q2_save.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"
#include "shooters_edge/server/game_module.hpp"
#include "shooters_edge_lent_rows.hpp"

namespace {

namespace gc = ge::classic;
namespace br = ge::bsp;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;
using lentrows::kStrikers;
using lentrows::rows;
using lentrows::Striker;

using Pairs = std::vector<std::pair<std::string, std::string>>;
constexpr int kSecond = 77;  // host ticks of 13 ms in a second

Pairs lent(const std::string& name, const char* origin, const char* angle,
           const char* was = "monster_soldier_light") {
  return {{"classname", "monster_lent"},
          {"lent", "rtcw/" + name},
          {"was", was},
          {"origin", origin},
          {"angle", angle}};
}

// A long floored hall, the player's start at its west end, and `monsters` placed in it.
std::shared_ptr<const br::Map> hall(const std::vector<Pairs>& monsters) {
  br::BrushWorld w;
  w.models.resize(1);
  const float lo[3] = {-1024, -256, -16}, hi[3] = {1024, 256, 0};
  w.models[0].push_back(br::box_brush(lo, hi, sh::kSqSolid, "world/floor"));
  br::Entity start;
  start.pairs = {{"classname", "info_player_start"}, {"origin", "-600 0 24"}, {"angle", "0"}};
  w.entities.push_back(start);
  for (const Pairs& m : monsters) {
    br::Entity e;
    e.pairs = m;
    w.entities.push_back(e);
  }
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(br::write_brush_world(w, &bytes, &error), error);
  auto map = std::make_shared<br::Map>();
  CHECK_MSG(br::read_bsp(bytes, map.get(), &error), error);
  return map;
}

struct Hall {
  sv::RulesRunner r;
  uint32_t sequence = 0;
  std::vector<std::string> said;  // the sounds sent so far
  std::string told;               // the lines printed so far
  sv::Q2Server& s() const { return *sv::q2_of(r); }
  sv::Q2Player& p() const { return s().players[0]; }
  sv::Q2Monster& m(int i = 0) const { return s().monsters[size_t(i)]; }
  sv::Q2Entity& e(int i = 0) const { return s().entities[size_t(m(i).entity)]; }
  int points() const { return static_cast<int>(s().players[0].health); }
};

std::unique_ptr<Hall> open_hall(const std::vector<Pairs>& monsters, const char* setting = "") {
  sv::lend_monsters("rtcw", &rows());
  auto h = std::make_unique<Hall>();
  h->r = sv::q2_runner(sv::make_q2_server({}));
  h->r.console("deathmatch 0");
  if (*setting != 0) h->r.console(setting);
  sv::MapSpec map;
  map.name = "hall";
  map.brushes = hall(monsters);
  std::string error;
  CHECK_MSG(h->r.start(map, error), error);
  h->r.connect(0, "Ana", false, false);
  return h;
}

// Host ticks of 13 ms, Ana looking along `yaw`.
void run(Hall& h, int ticks, float yaw = 0) {
  for (int i = 0; i < ticks; i++) {
    sh::Packet pk;
    pk.client = 0;
    pk.sequence = ++h.sequence;
    sh::MoveCmd c;
    c.msec = 13;
    c.angles = {0, yaw, 0};
    pk.cmds[0] = pk.cmds[1] = pk.cmds[2] = c;
    h.s().out.events.clear();
    h.r.frame(&pk, 1);
    for (const sv::NetEvent& ev : h.s().out.events) {
      if (ev.kind == sv::EventKind::sound) h.said.push_back(ev.text);
      if (ev.kind == sv::EventKind::print) h.told += ev.text;
    }
  }
}

bool said(const Hall& h, std::string_view name) {
  for (const std::string& s : h.said)
    if (s == name) return true;
  return false;
}
bool in_run(const Hall& h, int i, const gc::LentMonster& k, int run) {
  const gc::LentFrames f = gc::lent_frames(k, run);
  return h.m(i).pose.frame >= f.first && h.m(i).pose.frame < f.first + f.count;
}
void hit(Hall& h, int i, int points, bool splash = false, int by = 0) {
  sv::monster_damage(h.s(), h.m(i).entity, by, points, {1, 0, 0}, splash);
}

TEST(a_lent_monster_stands_counted_with_its_rows_numbers_and_frames) {
  for (int skill = 0; skill < 4; skill++) {
    const std::string setting = "skill " + std::to_string(skill);
    auto h = open_hall({lent("ai_soldier", "0 0 24", "0")}, setting.c_str());
    const gc::LentMonster& k = rows().kinds[0];
    CHECK(h->s().monsters.size() == 1 && h->s().monsters_total == 1);
    CHECK(h->e().classname == "lent/rtcw/ai_soldier");
    CHECK(sv::lent_row(h->m().kind) == &k);
    CHECK(static_cast<float>(h->e().health) == k.health[size_t(skill)]);
    run(*h, kSecond);
    CHECK(in_run(*h, 0, k, k.stand));
    CHECK(h->m().enemy == -1);  // he is behind it
  }
}

// One in another's place under classic remix (`cr_monsters_match`): that one's health, kept as it
// is raised, and its hits worth a share of their own points, no part of one lost; none of it while
// he has `god`.
TEST(a_monster_told_to_be_as_hard_as_another_has_its_health_and_its_harm) {
  for (const bool quakes : {false, true}) {
    Pairs one = lent("ai_soldier", "0 0 24", "0");
    if (quakes) one = {{"classname", "monster_ogre"}, {"origin", "0 0 24"}, {"angle", "0"}};
    one.emplace_back("match_health", "70");
    one.emplace_back("match_harm", "0.25");
    auto h = open_hall({one});
    CHECK(h->e().health == 70 && h->e().max_health == 70);
    const auto struck = [&](int points) {
      const sv::FightBlowFrom by(h->s(), h->m().entity);
      sv::fight_hurt(h->s(), 0, -1, {}, points, 0, 0);
      return h->points();
    };
    CHECK(struck(10) == 98);  // 2.5: two now
    CHECK(struck(10) == 95);  // and three with what was left
    CHECK(struck(2) == 95);   // half a point waits
    h->p().god = true;
    CHECK(struck(400) == 95);
  }
}

TEST(a_lent_soldier_notices_the_player_turns_to_him_and_shoots) {
  auto h = open_hall({lent("ai_soldier", "-200 0 24", "180")});
  bool fired = false;
  for (int i = 0; i < kSecond * 8 && h->points() == 100; i++) {
    run(*h, 1);
    fired = fired || in_run(*h, 0, rows().kinds[0], 3);
  }
  CHECK(h->m().enemy == 0);
  CHECK(fired && h->points() < 100);
  CHECK(said(*h, "weapons/mp40/mp40f1.wav"));
}

TEST(a_lent_zombie_goes_to_the_player_and_a_loper_leaps_at_him) {
  for (const char* name : {"ai_zombie", "ai_loper"}) {
    auto h = open_hall({lent(name, "-350 40 24", "180")});
    for (int i = 0; i < kSecond * 15 && h->points() == 100; i++) run(*h, 1);
    CHECK_MSG(h->points() < 100, name);
  }
}

TEST(each_strike_of_a_lent_row_hurts_him_and_is_told_as_its_row_says) {
  for (const Striker& k : kStrikers) {
    const bool near = std::string_view(k.name) == "blow" || std::string_view(k.name) == "burst";
    auto h = open_hall({lent(k.name, near ? "-540 0 24" : "-400 0 24", "180")});
    for (int i = 0; i < kSecond * 8 && h->points() == 100; i++) run(*h, 1);
    CHECK_MSG(h->points() < 100, k.name);
    h->p().health = 1;
    for (int i = 0; i < kSecond * 8 && h->p().alive; i++) run(*h, 1);
    CHECK_MSG(!h->p().alive, k.name);
    run(*h, kSecond * 3);  // what it threw is spent
  }
}

TEST(a_burst_without_harm_is_a_gesture_and_no_blast) {
  auto h = open_hall({lent("gesture", "-540 0 24", "180")});
  run(*h, kSecond * 5);
  CHECK(said(*h, "g/raises.wav") && !said(*h, "g/blast.wav"));
  CHECK(h->points() == 100);
}

TEST(a_death_by_a_lent_attack_reads_as_its_row_says) {
  // Alone he only "died"; with others there the words are told.
  auto h = open_hall({lent("ai_soldier", "-300 0 24", "180")}, "coop 1");
  h->p().health = 1;
  for (int i = 0; i < kSecond * 10 && h->p().alive; i++) run(*h, 1);
  CHECK(!h->p().alive);
  CHECK_MSG(h->told.find("Ana was shot by a soldier") != std::string::npos, h->told);
}

TEST(a_killed_zombie_lies_gets_up_whole_and_dies_the_next_time) {
  auto h = open_hall({lent("ai_zombie", "300 0 24", "0")});
  const gc::LentMonster& k = rows().kinds[1];
  const int whole = static_cast<int>(k.health[1]);
  run(*h, kSecond);
  h->m().enemy = 0;  // awake: a blow on one that has seen nobody counts double
  hit(*h, 0, whole + 5);
  CHECK(h->s().monsters_killed == 0);
  CHECK(!h->m().dead && !h->e().box);
  run(*h, kSecond * 2);
  CHECK(in_run(*h, 0, k, k.first_death));
  for (int i = 0; i < kSecond * 8 && !h->e().box; i++) run(*h, 1);
  CHECK(h->e().box && h->e().health == whole);
  run(*h, kSecond * 3);
  CHECK(h->m().lent_down == 0);
  hit(*h, 0, whole + 5);
  CHECK(h->m().dead && h->s().monsters_killed == 1);
  run(*h, kSecond * 3);
  CHECK(in_run(*h, 0, k, k.first_death));
}

TEST(a_lent_one_flinches_dies_and_is_torn_apart_by_a_blow_past_its_gib_health) {
  auto h =
      open_hall({lent("ai_soldier", "300 100 24", "0"), lent("ai_soldier", "300 -100 24", "0")});
  const gc::LentMonster& k = rows().kinds[0];
  run(*h, kSecond);
  bool flinched = false;
  for (int n = 0; n < 6 && !flinched; n++) {
    hit(*h, 0, 1);
    for (int i = 0; i < kSecond / 2; i++) {
      run(*h, 1);
      flinched = flinched || in_run(*h, 0, k, k.first_pain);
    }
    h->p().health = 100;
  }
  CHECK(flinched);
  hit(*h, 0, 60);
  CHECK(h->m(0).dead && h->s().monsters_killed == 1);
  run(*h, kSecond * 3);
  CHECK(in_run(*h, 0, k, k.first_death) || in_run(*h, 0, k, k.first_death + 1));
  hit(*h, 1, 500);
  CHECK(h->s().monsters_killed == 2);
}

TEST(a_blow_its_row_takes_nothing_of_leaves_a_lent_one_whole) {
  auto h = open_hall({lent("hard", "300 0 24", "0")});
  run(*h, kSecond);
  const int whole = h->e().health;
  hit(*h, 0, 5000, true);
  CHECK(!h->m().dead && h->e().health == whole);
  hit(*h, 0, 5);
  CHECK(h->e().health == whole - 5);
}

TEST(two_lent_ones_fight_only_when_their_sides_differ) {
  for (const bool other : {false, true}) {
    auto h = open_hall({lent("ai_soldier", "300 100 24", "0"),
                        lent(other ? "hard" : "ai_soldier", "300 -100 24", "0")});
    run(*h, kSecond);
    const int by = -2 - h->m(1).entity;
    hit(*h, 0, 1, false, by);
    CHECK((h->m(0).enemy == by) == other);
  }
}

// Every strike in the air, on the ground or burning at the save; the loaded one goes on the same.
TEST(a_game_saved_with_lent_ones_in_it_goes_on_as_the_one_never_stopped) {
  std::vector<Pairs> all{lent("ai_soldier", "-100 200 24", "180"),
                         lent("ai_zombie", "200 -200 24", "0")};
  int y = -180;
  for (const Striker& k : kStrikers) {
    const std::string at = "-200 " + std::to_string(y += 32) + " 24";
    all.push_back(lent(k.name, at.c_str(), "180"));
  }
  auto a = open_hall(all);
  a->s().players[0].god = true;
  run(*a, kSecond * 2);
  hit(*a, 1, 105);  // lying, to get up after the load
  run(*a, 20);
  CHECK(a->m(1).lent_down == 1);
  std::vector<uint8_t> file;
  std::string error;
  CHECK_MSG(sv::q2_save(a->s(), file, error), error);
  auto b = std::make_unique<Hall>();
  b->r = sv::q2_runner(sv::make_q2_server({}));
  sv::MapSpec map;
  map.name = "hall";
  map.brushes = hall(all);
  CHECK_MSG(sv::q2_load(b->r, map, file, "test", error), error);
  b->sequence = a->sequence;
  CHECK_MSG(sv::q2_digest(b->s()) == sv::q2_digest(a->s()), "the loaded game differs");
  for (int i = 0; i < kSecond * 8; i++) {
    run(*a, 1);
    run(*b, 1);
    if (sv::q2_digest(b->s()) == sv::q2_digest(a->s())) continue;
    CHECK_MSG(false, "the loaded game went its own way at tick " + std::to_string(i));
    break;
  }
}

TEST(a_lent_one_nobody_lends_is_the_levels_own_it_stood_for) {
  auto h = open_hall({lent("ai_nobody", "0 0 24", "0")});
  CHECK(h->s().monsters.size() == 1);
  CHECK(h->e().classname == "monster_soldier_light");
}

// One that walks takes a hanging one's place only over a floor.
TEST(a_flier_with_no_floor_below_stays_itself) {
  auto h = open_hall({lent("ai_soldier", "0 0 200", "0", "monster_flyer"),
                      lent("ai_soldier", "1500 0 200", "0", "monster_flyer")});
  CHECK(h->s().monsters.size() == 2);
  CHECK(h->e(0).classname == "lent/rtcw/ai_soldier");
  CHECK(h->e(1).classname == "monster_flyer");
}

}  // namespace

// A map's tank stands 16 over the floor; Quake's shambler, whose box reaches 24 below its middle,
// takes its place on the floor and not under it.
TEST(a_borrowed_monster_placed_with_its_feet_in_the_floor_stands_on_it) {
  const auto h = open_hall({{{"classname", "monster_shambler"}, {"origin", "200 0 16"}},
                            {{"classname", "monster_tank"}, {"origin", "200 180 16"}}});
  CHECK(h->s().monsters.size() == 2);
  for (int i = 0; i < 2; i++) {
    const float feet = h->e(i).origin.z + h->e(i).mins.z;
    CHECK_MSG(feet >= 0 && feet < 1 && !h->m(i).start_solid, std::to_string(feet));
  }
}
