// A LEVEL PLAYED WITH SAVES AND LOADS (kits/shooterbots/solo_run.hpp): what a death does, what a
// run that ends nowhere says of it, and what can be got to from the start.
//
// ge:summary Tests: a solo run loads after a death, says where it stuck, lists what is in reach
// ge:keywords test solo run save load death stuck report reach plan-fault
// ge:skill shooterbots bots testing
#include "check.hpp"
#include "shooterbots_solo_hall.hpp"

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

}  // namespace

TEST(after_a_death_the_game_is_loaded_and_the_place_is_told) {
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
  sb::SoloPlan plan;
  std::string error;
  CHECK(sb::solo_plan("", &plan, &error));
  const sb::SoloReport r = sb::solo_run(host, plan);
  CHECK_MSG(r.out, r.why_not);
  CHECK(r.loads == 1 && r.deaths.size() == 1);
  CHECK_MSG(r.deaths[0].times == 1 && r.deaths[0].by == "foe", r.deaths[0].by);
  CHECK(r.played_s > r.level_s);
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
  CHECK_MSG(r.why_not == "died more often than is allowed", r.why_not);
  int all = 0;
  for (const sb::SoloDeaths& d : r.deaths) all += d.times;
  CHECK(all == 10);
}

TEST(with_no_way_at_all_he_is_stuck_at_a_step_that_is_named) {
  SoloHall h;
  hall(h);
  h.hall.solid(500, -128, 0, 520, 128, 192);
  h.start({64, 0, 24});
  sb::SoloRules rules;
  rules.step_s = 10;
  const sb::SoloReport r = h.run("stand 200 0 24\nleave", rules);
  CHECK(!r.out && r.stuck == 2 && r.steps == 1);
  CHECK_MSG(r.why_not.find("stuck: step 2 leave") == 0, r.why_not);
  CHECK(r.why_not.find("no way") != std::string::npos);
}

TEST(a_plan_with_a_name_the_level_lacks_is_not_played) {
  SoloHall h;
  hall(h);
  h.start({64, 0, 24});
  const sb::SoloReport r = h.run("touch nothing_here");
  CHECK(!r.out && r.played_s == 0);
  CHECK_MSG(r.why_not.find("line 1: nothing_here") != std::string::npos, r.why_not);
}

TEST(what_is_in_reach_is_listed_with_what_shuts_off_the_rest) {
  SoloHall h;
  hall(h);
  h.hall.solid(500, -128, 0, 520, -32, 192);
  h.hall.solid(500, 32, 0, 520, 128, 192);
  h.hall.solid(500, -32, 96, 520, 32, 192);
  h.add(SoloKind::door, SoloWork::none, {500, -32, 0}, {520, 32, 96}, "gate");
  h.add(SoloKind::lever, SoloWork::hand, {200, 112, 32}, {224, 126, 56}, "", "gate");
  h.start({64, 0, 24});
  sb::SoloView v;
  CHECK(SoloHall::look(&h, v));
  sb::SoloGround ground(v.body);
  const auto reach = sb::solo_reach(v, ground);
  CHECK(reach.size() == 3);
  CHECK(!reach[0].found && reach[0].shut_by.size() == 1 && reach[0].shut_by[0] == "door gate");
  CHECK(reach[2].found && reach[2].seconds > 0 && reach[2].what == "lever > gate");
}
