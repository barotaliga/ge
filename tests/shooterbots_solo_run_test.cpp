// A LEVEL PLAYED WITH SAVES BY THE SOLO PLAYER (kits/shooterbots/solo_game.hpp over the engine's
// level run, and solo_run.hpp's one call), in the box level of his own tests: what a death does,
// what a run that ends nowhere says of it, a run begun part way in, and what can be got to.
//
// ge:summary Tests: the solo player's level game: deaths, killers, stuck, part way in, reach
// ge:keywords test solo_level_game level_run solo run save load death killers stuck reach
// ge:keywords plan-fault start_at place command-length
// ge:skill shooterbots bots testing
#include "shooterbots/solo_game.hpp"

#include <algorithm>
#include <string>

#include "check.hpp"
#include "play/level_run.hpp"
#include "shooterbots_solo_hall.hpp"

namespace play = ge::play;
namespace sb = ge::shooterbots;
using ge::shooter::Vec3f;
using ge::tests::SoloHall;
using sb::SoloKind;
using sb::SoloWork;

namespace {

void hall(SoloHall& h) {
  h.hall.room(0, -128, 0, 1024, 128, 192);
  h.add(SoloKind::exit, SoloWork::touch, {960, -40, 0}, {1000, 40, 64}, "");
}

// A door across the hall, and what opens it when `lever`.
void gate(SoloHall& h, bool lever) {
  h.hall.solid(500, -128, 0, 520, -32, 192);
  h.hall.solid(500, 32, 0, 520, 128, 192);
  h.hall.solid(500, -32, 96, 520, 32, 192);
  h.add(SoloKind::door, SoloWork::none, {500, -32, 0}, {520, 32, 96}, "gate");
  if (lever) h.add(SoloKind::lever, SoloWork::hand, {200, 112, 32}, {224, 126, 56}, "", "gate");
}

sb::SoloPlan plan(const char* steps) {
  sb::SoloPlan out;
  std::string error;
  CHECK_MSG(sb::solo_plan(steps, &out, &error), error);
  return out;
}

}  // namespace

TEST(after_a_death_the_game_is_loaded_and_its_killer_is_told) {
  SoloHall h;
  hall(h);
  h.foe({800, 0, 24}, 60, 0);
  h.start({64, 0, 24});
  // The first time he sees that foe it kills him outright, and never again.
  sb::SoloHost host = h.host();
  static int deaths;
  deaths = 0;
  host.play = [](void* ctx, const sb::SoloKeys& keys, int msec) {
    auto& me = *static_cast<SoloHall*>(ctx);
    if (deaths == 0 && me.s.now > 1.3) {
      deaths++;
      me.s.health = 0;
    }
    return SoloHall::play(ctx, keys, msec);
  };
  sb::SoloRules rules;
  rules.trail = true;
  const sb::SoloReport r = sb::solo_run(host, plan(""), rules);
  CHECK_MSG(r.out, r.why_not);
  CHECK(r.loads == 1 && r.deaths.size() == 1 && r.died.size() == 1);
  CHECK_MSG(r.deaths[0].times == 1 && r.deaths[0].by == "foe", r.deaths[0].by);
  CHECK(r.played_s > r.level_s);
  // The way that is drawn is the one that got through: nowhere a jump back.
  CHECK(r.trail.size() > 5);
  for (size_t i = 1; i < r.trail.size(); i++)
    CHECK(ge::shooter::length(r.trail[i] - r.trail[i - 1]) < 120);
}

TEST(a_level_that_can_not_be_won_says_where_he_died) {
  SoloHall h;
  hall(h);
  h.foe({800, 0, 24}, 1e6f, 400);
  h.start({64, 0, 24});
  sb::SoloRules rules;
  rules.loads = 9;
  const sb::SoloReport r = h.run("", rules);
  CHECK(!r.out && r.loads == 9);
  CHECK_MSG(r.why_not.find("went back 9 times") != std::string::npos, r.why_not);
  int all = 0;
  for (const sb::SoloDeaths& d : r.deaths) all += d.times;
  CHECK(all == 10);
}

TEST(a_shut_level_is_stuck_at_a_step_and_says_what_shuts_it) {
  SoloHall h;
  hall(h);
  gate(h, false);
  h.start({64, 0, 24});
  sb::SoloRules rules;
  rules.step_s = 10;
  const sb::SoloReport r = h.run("stand 200 0 24\nleave", rules);
  CHECK(!r.out && r.stuck == 2 && r.steps == 1);
  CHECK_MSG(r.why_not.find("goal 1 (leave)") != std::string::npos, r.why_not);
  CHECK_MSG(r.why_not.find("door gate shuts off 1") != std::string::npos, r.why_not);
}

TEST(a_plan_with_a_name_the_level_lacks_is_not_played) {
  SoloHall h;
  hall(h);
  h.start({64, 0, 24});
  const sb::SoloReport r = h.run("touch nothing_here");
  CHECK(!r.out && r.played_s == 0);
  CHECK_MSG(r.why_not.find("line 1: nothing_here") != std::string::npos, r.why_not);
}

TEST(a_run_begins_at_a_step_and_at_a_place_and_is_then_not_whole) {
  SoloHall h;
  hall(h);
  h.start({64, 0, 24});
  sb::SoloHost host = h.host();
  const sb::SoloPlan steps = plan("stand 200 100 24\nstand 64 0 24\nleave");
  sb::SoloLevelGame game(host, steps);
  play::LevelStart start = game.here(2);
  play::LevelRules rules = sb::solo_rules();
  rules.start = &start;
  std::string error;
  start.at[0] = 700;
  CHECK(!game.start_at(start, error));
  CHECK_MSG(error.find("begin where he stands") != std::string::npos, error);
  host.place = [](void* ctx, Vec3f at) {
    static_cast<SoloHall*>(ctx)->s.me.origin = at;
    return true;
  };
  const play::LevelResult r = play::play_level(game, rules);
  CHECK_MSG(r.end == play::LevelEnd::left && !r.whole, r.why);
  CHECK(r.level_s < 2 && r.marks.size() == 1 && r.marks[0].goal == 2);
  start.goal = 9;
  CHECK(!game.start_at(start, error));
  CHECK_MSG(error == "the plan has no step 9: it has 3", error);
}

// A game of 20 frames a second is played by commands of that length.
TEST(a_command_is_as_long_as_the_games_own_frame) {
  SoloHall h;
  hall(h);
  gate(h, true);
  h.start({64, 0, 24});
  static int longest, shortest;
  longest = 0;
  shortest = 1000;
  sb::SoloHost host = h.host();
  host.play = [](void* ctx, const sb::SoloKeys& keys, int msec) {
    longest = std::max(longest, msec);
    shortest = std::min(shortest, msec);
    return SoloHall::play(ctx, keys, msec);
  };
  sb::SoloRules rules;
  rules.msec = 50;
  const sb::SoloReport r = sb::solo_run(host, plan(""), rules);
  CHECK_MSG(r.out, r.why_not);
  CHECK(longest == 50 && shortest == 50 && r.level_s < 20);
}

TEST(what_is_in_reach_is_listed_with_what_shuts_off_the_rest) {
  SoloHall h;
  hall(h);
  gate(h, true);
  h.start({64, 0, 24});
  sb::SoloView v;
  CHECK(SoloHall::look(&h, v));
  sb::SoloGround ground(v.body);
  const auto reach = sb::solo_reach(v, ground);
  CHECK(reach.size() == 3);
  CHECK(!reach[0].found && reach[0].shut_by.size() == 1 && reach[0].shut_by[0] == "door gate");
  CHECK(reach[2].found && reach[2].seconds > 0 && reach[2].what == "lever > gate");
}
