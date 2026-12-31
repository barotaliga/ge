// Tests: another game's monsters in our campaign mod (classic remix's `cr_monsters rtcw`,
// games/shooters_edge/games/q1/server/rules_campaign_lent*.cpp), run by the sample rows
// (labs/lent_monsters_sample.hpp) and by one row for each way of striking
// (shooters_edge_lent_rows.hpp), in the arena's west room. A lent one counts, stands in its row's
// box with its row's health and shows its row's frames; it notices the player, turns to him and
// hurts him, or comes to where it can; each strike does its harm; a killed riser lies, gets up
// whole and is counted once, dead for good after; a blow its row takes nothing of leaves it whole;
// two of one side never fight; a map saved with one in it goes on; and one that nobody lends is the
// campaign's own it stood for.
//
// ge:summary Tests: lent monsters in our campaign mod: spawn, think, every strike, rising, saves
// ge:keywords test campaign-mod lent-monsters cr_monsters monster_lent lent_run strikes rises remix
// ge:skill quakec shooter testing
#include <array>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/classic/lent_monsters.hpp"
#include "shooters_edge/classic/lent_monsters_play.hpp"
#include "shooters_edge/games/q1/server/campaign_save.hpp"
#include "shooters_edge/server/game_module.hpp"
#include "shooters_edge_campaign_fixture.hpp"
#include "shooters_edge_lent_rows.hpp"

using namespace campfix;
namespace gc = ge::classic;
using lentrows::kStrikers;
using lentrows::rows;
using lentrows::Striker;

namespace {

std::string lent(const std::string& name, const std::string& at, const std::string& more = "") {
  return "{\n\"classname\" \"monster_lent\"\n\"lent\" \"rtcw/" + name +
         "\"\n\"was\" \"monster_army\"\n\"origin\" \"" + at + "\"\n" + more + "}\n";
}

Game game(const std::string& things, const std::vector<std::string>& settings = {}) {
  shooters_edge::server::lend_monsters("rtcw", &rows());
  return Game(things, settings);
}

int frame_of(Game& g, int e) { return static_cast<int>(g.field(e, g.f().frame)); }
bool in_run(Game& g, int e, const gc::LentMonster& k, int run) {
  const gc::LentFrames f = gc::lent_frames(k, run);
  return frame_of(g, e) >= f.first && frame_of(g, e) < f.first + f.count;
}

}  // namespace

TEST(a_lent_monster_stands_counted_with_its_rows_numbers_and_frames) {
  Game g = game(lent("ai_soldier", "-100 200 24", "\"angle\" \"0\"\n"));
  CHECK(g.s().q.faults == 0);
  CHECK(g.global("total_monsters") == 1);
  const int e = g.find("monster_lent");
  CHECK(e > 0);
  const gc::LentMonster& k = rows().kinds[0];
  CHECK(g.field(e, g.f().health) == k.health[1]);
  CHECK(g.field(e, g.f().view_ofs + 2) == k.eye);
  for (int i = 0; i < kFrames; i++) CHECK_MSG(g.frame(), g.error);
  CHECK(in_run(g, e, k, k.stand));
  CHECK(g.entity_of(e, g.f().enemy) == 0);  // he is behind it
}

// One in another's place under classic remix (`cr_monsters_match`): that one's health, and its
// hits worth a share of their own points, no part of one lost; none of it while he has `god`.
TEST(a_monster_told_to_be_as_hard_as_another_has_its_health_and_its_harm) {
  const std::string told = "\"match_health\" \"70\"\n\"match_harm\" \"0.25\"\n";
  const std::string at = "-100 200 24\"\n\"angle\" \"0";
  std::string ogre = "{\n\"classname\" \"monster_ogre\"\n\"origin\" \"";
  ogre.append(at).append("\"\n").append(told).append("}\n");
  for (const std::string& things : {lent("ai_soldier", at, told), ogre}) {
    Game g = game(things);
    int e = g.find("monster_lent");
    if (e == 0) e = g.find("monster_ogre");
    CHECK(e > 0 && g.field(e, g.f().health) == 70 && g.field(e, g.f().max_health) == 70);
    CHECK(g.hit(1, e, 10));
    CHECK(g.field(1, g.f().health) == 98);  // 2.5: two now
    CHECK(g.hit(1, e, 10));
    CHECK(g.field(1, g.f().health) == 95);  // and three with what was left
    CHECK(g.hit(1, e, 2));
    CHECK(g.field(1, g.f().health) == 95);  // half a point waits
    g.s().sv.edicts[1].flags |= 64;         // `god`
    CHECK(g.hit(1, e, 400));
    CHECK(g.field(1, g.f().health) == 95);
    CHECK(g.s().q.faults == 0);
  }
}

TEST(a_lent_soldier_notices_the_player_turns_to_him_and_shoots) {
  Game g = game(lent("ai_soldier", "-100 0 24", "\"angle\" \"180\"\n"));
  const int e = g.find("monster_lent");
  bool fired = false;
  for (int i = 0; i < kFrames * 8 && g.field(1, g.f().health) == 100; i++) {
    CHECK_MSG(g.frame(180), g.error);
    fired = fired || in_run(g, e, rows().kinds[0], 3);
  }
  CHECK(g.entity_of(e, g.f().enemy) == 1);
  CHECK(fired);
  CHECK(g.field(1, g.f().health) < 100);
  CHECK(g.s().q.faults == 0);
}

TEST(a_lent_zombie_goes_to_the_player_and_a_loper_leaps_at_him) {
  for (const char* name : {"ai_zombie", "ai_loper"}) {
    Game g = game(lent(name, "-60 150 24", "\"angle\" \"200\"\n"));
    for (int i = 0; i < kFrames * 15 && g.field(1, g.f().health) == 100; i++)
      CHECK_MSG(g.frame(0), g.error);
    CHECK_MSG(g.field(1, g.f().health) < 100, name);
    CHECK(g.s().q.faults == 0);
  }
}

TEST(each_strike_of_a_lent_row_hurts_him) {
  for (const Striker& s : kStrikers) {
    const std::string near = std::string(s.name) == "blow" ? "-360 0 24" : "-250 0 24";
    Game g = game(lent(s.name, near, "\"angle\" \"180\"\n"));
    float least = 100;
    for (int i = 0; i < kFrames * 8 && least == 100; i++) {
      CHECK_MSG(g.frame(0), s.name + (": " + g.error));
      least = g.field(1, g.f().health);
    }
    CHECK_MSG(least < 100, s.name);
    for (int i = 0; i < kFrames * 3; i++) CHECK_MSG(g.frame(0), g.error);  // what it threw is spent
    CHECK_MSG(g.s().q.faults == 0, s.name);
  }
}

TEST(a_burst_without_harm_is_a_gesture_and_no_blast) {
  Game g = game(lent("gesture", "-360 0 24", "\"angle\" \"180\"\n"));
  bool raised = false, burst = false;
  for (int i = 0; i < kFrames * 5; i++) {
    CHECK_MSG(g.frame(0), g.error);
    for (const auto& heard : g.s().sv.sounds) {
      raised = raised || std::string(heard.sample) == "g/raises.wav";
      burst = burst || std::string(heard.sample) == "g/blast.wav";
    }
  }
  CHECK(raised && !burst);
  CHECK(g.field(1, g.f().health) == 100);
}

TEST(a_killed_zombie_lies_gets_up_whole_and_dies_the_next_time) {
  Game g = game(lent("ai_zombie", "-100 200 24", "\"angle\" \"0\"\n"));
  const int e = g.find("monster_lent");
  const gc::LentMonster& k = rows().kinds[1];
  for (int i = 0; i < kFrames; i++) g.frame();
  CHECK(g.hit(e, 1, k.health[1] + 5));
  CHECK(g.global("killed_monsters") == 0);
  CHECK(g.field(e, g.f().solid) == 0);
  for (int i = 0; i < kFrames * 2; i++) CHECK_MSG(g.frame(), g.error);
  CHECK(in_run(g, e, k, k.first_death));
  for (int i = 0; i < kFrames * 8 && g.field(e, g.f().solid) == 0; i++) g.frame();
  CHECK(g.field(e, g.f().solid) != 0);
  CHECK(in_run(g, e, k, k.gets_up) || in_run(g, e, k, k.first_death));
  CHECK(g.field(e, g.f().health) == k.health[1]);
  for (int i = 0; i < kFrames * 3; i++) CHECK_MSG(g.frame(), g.error);
  CHECK(in_run(g, e, k, k.stand) || in_run(g, e, k, k.walk) || in_run(g, e, k, k.run) ||
        in_run(g, e, k, 3) || in_run(g, e, k, 4));
  CHECK(g.hit(e, 1, k.health[1] + 5));
  CHECK(g.global("killed_monsters") == 1);
  for (int i = 0; i < kFrames * 3; i++) CHECK_MSG(g.frame(), g.error);
  CHECK(in_run(g, e, k, k.first_death));
  CHECK(g.s().q.faults == 0);
}

TEST(a_lent_one_flinches_dies_and_is_torn_apart_by_a_blow_past_its_gib_health) {
  Game g = game(lent("ai_soldier", "-100 200 24", "\"angle\" \"0\"\n") +
                lent("ai_soldier", "-100 -200 24", "\"angle\" \"0\"\n"));
  const int a = g.find("monster_lent"), b = g.find("monster_lent", a);
  const gc::LentMonster& k = rows().kinds[0];
  for (int i = 0; i < kFrames; i++) g.frame();
  bool flinched = false;
  for (int n = 0; n < 6 && !flinched; n++) {
    CHECK(g.hit(a, 1, 1));
    flinched = in_run(g, a, k, k.first_pain);
    for (int i = 0; i < kFrames * 2; i++) CHECK_MSG(g.frame(), g.error);
    g.set(1, g.f().health, 100);
  }
  CHECK(flinched);
  CHECK(g.hit(a, 1, 60));
  CHECK(g.global("killed_monsters") == 1);
  for (int i = 0; i < kFrames * 3; i++) CHECK_MSG(g.frame(), g.error);
  CHECK(in_run(g, a, k, k.first_death) || in_run(g, a, k, k.first_death + 1));
  CHECK(g.hit(b, 1, 500));
  CHECK(g.global("killed_monsters") == 2);
  CHECK(frame_of(g, b) == 0);  // its head
  CHECK(g.s().q.faults == 0);
}

TEST(a_blow_its_row_takes_nothing_of_leaves_a_lent_one_whole) {
  Game g = game(lent("hard", "-100 200 24", "\"angle\" \"0\"\n"));
  const int e = g.find("monster_lent");
  const float whole = g.field(e, g.f().health);
  for (int i = 0; i < kFrames; i++) g.frame();
  // The rules' own word for a blast, by its text.
  uint32_t how = 0;
  for (int32_t v = 1; v < 60000 && how == 0; v++) {
    const char* text = pg::vm_string(g.s().q.vm, v);
    if (text != nullptr && std::string(text) == "blown apart") how = static_cast<uint32_t>(v);
  }
  CHECK(how != 0);
  CHECK(g.call("radius_damage", {g.ent(e), g.ent(1), pg::as_word(500), g.ent(0), how}));
  CHECK(g.field(e, g.f().health) == whole);
  CHECK(g.global("killed_monsters") == 0);
  CHECK(g.hit(e, 1, 5));
  CHECK(g.s().q.faults == 0);
}

TEST(two_lent_ones_fight_only_when_their_sides_differ) {
  for (const bool other : {false, true}) {
    Game g = game(lent("ai_soldier", "-100 200 24", "\"angle\" \"0\"\n") +
                  lent(other ? "hard" : "ai_soldier", "-100 -200 24", "\"angle\" \"0\"\n"));
    const int a = g.find("monster_lent"), b = g.find("monster_lent", a);
    for (int i = 0; i < kFrames; i++) g.frame();
    CHECK(g.hit(a, b, 1));
    CHECK((g.entity_of(a, g.f().enemy) == b) == other);
    CHECK(g.s().q.faults == 0);
  }
}

// One hunting him, saved and loaded over another game: both go on the same.
TEST(a_game_saved_with_a_lent_one_in_it_goes_on_as_the_one_never_stopped) {
  Game a = game(lent("ai_soldier", "-100 0 24", "\"angle\" \"180\"\n"), {"god"});
  for (int i = 0; i < kFrames * 3; i++) CHECK_MSG(a.frame(), a.error);
  std::vector<uint8_t> file;
  std::string error;
  CHECK_MSG(sv::campaign_save(a.c, file, error, 1), error);
  Game b = game(lent("ai_soldier", "-100 0 24", "\"angle\" \"180\"\n"));
  sv::CampaignOptions o;
  o.server.loop.max_edicts = 128;
  o.load = &load;
  CHECK_MSG(sv::campaign_load(b.c, mod(), o, file, "s", error), error);
  b.sequence = a.sequence;
  for (int i = 0; i < kFrames * 2; i++) {
    CHECK_MSG(a.frame(), a.error);
    CHECK_MSG(b.frame(), b.error);
  }
  CHECK(sv::campaign_digest(b.s()) == sv::campaign_digest(a.s()));
}

TEST(a_lent_one_nobody_lends_is_the_campaigns_own_it_stood_for) {
  Game g = game(lent("ai_nobody", "-100 200 24"));
  CHECK(g.s().q.faults == 0);
  CHECK(g.find("monster_lent") == 0);
  const int e = g.find("monster_army");
  CHECK(e > 0);
  CHECK(g.field(e, g.f().health) == 30);
  CHECK(g.global("total_monsters") == 1);
}
