// The solo player as a game of the engine's level run (games/shooters_edge/labs/solo_game.hpp), in
// the box level of his own tests: a death is gone back from and its killer named, a level nobody
// can win and one that is shut say so, and what shuts it is told.
//
// ge:summary Tests: the solo player under the engine's level run: deaths, killers, stuck, bad plans
// ge:keywords test solo_level_game level_run campaign-play deaths killers stuck reach plan
// ge:skill shooterbots testing
#include "shooters_edge/labs/solo_game.hpp"

#include <string>

#include "check.hpp"
#include "play/level_run.hpp"
#include "shooterbots_solo_hall.hpp"

namespace play = ge::play;
namespace sb = ge::shooterbots;
namespace sl = shooters_edge::labs;
using ge::tests::SoloHall;
using sb::SoloKind;
using sb::SoloWork;

namespace {

void hall(SoloHall& h) {
  h.hall.room(0, -128, 0, 1024, 128, 192);
  h.add(SoloKind::exit, SoloWork::touch, {960, -40, 0}, {1000, 40, 64}, "");
}

sb::SoloPlan plan(const char* steps) {
  sb::SoloPlan out;
  std::string error;
  CHECK_MSG(sb::solo_plan(steps, &out, &error), error);
  return out;
}

}  // namespace

TEST(a_death_is_gone_back_from_and_its_killer_is_named) {
  SoloHall h;
  hall(h);
  h.foe({800, 0, 24}, 60, 0);
  h.start({64, 0, 24});
  sb::SoloHost host = h.host();
  static int deaths;
  deaths = 0;
  // The first time he sees that foe it kills him outright, and never again.
  host.play = [](void* ctx, const sb::SoloKeys& keys, int msec) {
    auto& me = *static_cast<SoloHall*>(ctx);
    if (deaths == 0 && me.s.now > 1.3) {
      deaths++;
      me.s.health = 0;
    }
    return SoloHall::play(ctx, keys, msec);
  };
  const sb::SoloPlan steps = plan("");
  sl::SoloLevelGame game(host, steps);
  const play::LevelResult r = play::play_level(game, sl::solo_rules());
  CHECK_MSG(r.end == play::LevelEnd::left, r.why);
  CHECK(r.returns == 1 && r.deaths.size() == 1);
  CHECK(r.played_s > r.level_s);
  CHECK(game.killers().size() == 1 && game.killers()[0].by == "foe");
  // The way that is drawn is the one that got through: nowhere a jump back.
  for (size_t i = 1; i < game.way().size(); i++)
    CHECK(ge::shooter::length(game.way()[i] - game.way()[i - 1]) < 120);
}

TEST(a_level_that_can_not_be_won_ends_with_where_he_died) {
  SoloHall h;
  hall(h);
  h.foe({800, 0, 24}, 1e6f, 400);
  h.start({64, 0, 24});
  const sb::SoloHost host = h.host();
  const sb::SoloPlan steps = plan("");
  sl::SoloLevelGame game(host, steps);
  play::LevelRules rules = sl::solo_rules();
  rules.most_returns = 9;
  const play::LevelResult r = play::play_level(game, rules);
  CHECK_MSG(r.end == play::LevelEnd::no_returns && r.returns == 9, r.why);
  int all = 0;
  for (const sl::SoloKillers& k : game.killers()) all += k.times;
  CHECK(all == 10 && r.deaths.size() == 10);
}

TEST(a_shut_level_is_stuck_at_a_step_and_says_what_shuts_it) {
  SoloHall h;
  hall(h);
  h.hall.solid(500, -128, 0, 520, -32, 192);
  h.hall.solid(500, 32, 0, 520, 128, 192);
  h.hall.solid(500, -32, 96, 520, 32, 192);
  h.add(SoloKind::door, SoloWork::none, {500, -32, 0}, {520, 32, 96}, "gate");
  h.start({64, 0, 24});
  const sb::SoloHost host = h.host();
  const sb::SoloPlan steps = plan("stand 200 0 24\nleave");
  sl::SoloLevelGame game(host, steps);
  const play::LevelResult r = play::play_level(game, sl::solo_rules(10));
  CHECK_MSG(r.end == play::LevelEnd::stuck && r.stuck == 3 && r.goal == 1, r.why);
  CHECK_MSG(r.why.find("goal 1 (leave)") != std::string::npos, r.why);
  CHECK_MSG(r.why.find("door gate shuts off 1") != std::string::npos, r.why);
}

TEST(a_plan_with_a_name_the_level_lacks_is_not_played) {
  SoloHall h;
  hall(h);
  h.start({64, 0, 24});
  const sb::SoloHost host = h.host();
  const sb::SoloPlan steps = plan("touch nothing_here");
  sl::SoloLevelGame game(host, steps);
  const play::LevelResult r = play::play_level(game, sl::solo_rules());
  CHECK(r.end == play::LevelEnd::fault && r.played_s < 1);
  CHECK_MSG(r.why.find("line 1: nothing_here") != std::string::npos, r.why);
}
