// Monsters that strike instead of shooting (rtcw_campaign_blows.hpp) and the warrior zombie's
// shield (rtcw_campaign_guard.hpp), each on an open floor before the player, its enemy.
//
// ge:summary Test: a campaign monster's swings land when they should, and a warrior holds its guard
// ge:keywords test rtcw cast monster melee swing kick guard shield charge campaign-frame
// ge:skill shooter testing
#include "shooters_edge/games/rtcw/server/rtcw_campaign_blows.hpp"

#include <string>
#include <vector>

#include "check.hpp"
#include "rtcw_campaign_pit.hpp"

namespace gc = ge::classic;
namespace sv = shooters_edge::server;
using F = sv::RtcwCastFunc;
using rtcw_pit::Pit;
using C = gc::RtcwCastCharacter;
using S = gc::RtcwCastSound;

TEST(each_swing_strikes_at_its_moments) {
  const struct {
    const char *kind, *figure;
    int32_t damage;
    std::vector<int32_t> at;  // the first think past the moment
  } rows[] = {{"ai_zombie", "beast1", 16, {600}},
              {"ai_zombie", "beast5", 20, {450, 850, 1350}},
              {"ai_warzombie", "beast2", 16, {800}},
              {"ai_boss_helga", "beast4", 14, {600, 1050}},
              {"ai_blackguard", "guard", 25, {350}}};
  for (const auto& r : rows) {
    Pit w(r.kind, r.figure, 45);
    CHECK_MSG(w.step_until(F::kOwnMove, 3000), std::string(r.kind) + ": " + w.now());
    const std::vector<int32_t> at = w.blows(r.at.back() + 50);
    CHECK_MSG(at == r.at, std::string(r.kind) + " " + r.figure + ": " +
                              (at.empty() ? "none" : std::to_string(at[0])));
    for (const sv::RtcwStrike& s : w.c.strikes)
      CHECK(s.slot == 1 && s.target == 0 && s.damage == r.damage);
  }
}

TEST(a_kick_throws_its_enemy_and_a_swing_does_not) {
  Pit kicker("ai_blackguard", "guard", 45);
  CHECK(kicker.step_until(F::kOwnMove, 3000));
  CHECK(rtcw_figure::clip(kicker.body().legs_anim) == rtcw_figure::kBoot);
  CHECK(kicker.blows(600).size() == 1);
  const sv::RtcwStrike& s = kicker.c.strikes[0];
  CHECK(s.way.x > 0.9F && s.thrown.x > 280 && s.thrown.z == 150);

  Pit zombie("ai_zombie", "beast1", 45);
  CHECK(zombie.step_until(F::kOwnMove, 3000));
  CHECK(zombie.heard(C::kZombie, S::kAttack) && zombie.blows(600).size() == 1);
  CHECK(zombie.c.strikes[0].thrown.x == 0 && zombie.c.strikes[0].way.x == 0);
  CHECK(zombie.heard(C::kZombie, S::kStay) && !zombie.heard(C::kZombie, S::kFollow));
}

TEST(a_swing_misses_who_stepped_away_and_follows) {
  Pit w("ai_zombie", "beast1", 45);
  CHECK(w.step_until(F::kOwnMove, 3000));
  w.stand(160);
  CHECK(w.blows(500).empty() && w.body().legs_timer > 0 && w.command().forward_move == 0);
  w.step();
  w.step();  // struck at nothing: its legs come out of the clip
  CHECK(w.heard(C::kZombie, S::kFollow) && w.c.strikes.empty() && w.body().legs_timer == 0);
  CHECK(w.command().forward_move == 0);
  for (int i = 0; i < 5; ++i) w.step();
  CHECK_MSG(w.func() == F::kOwnMove && w.command().forward_move > 0, w.now());
}

TEST(a_warriors_first_swings_let_it_walk) {
  const struct {
    const char* figure;
    bool walks;
  } rows[] = {{"beast2", true}, {"beast5", false}};
  for (const auto& r : rows) {
    Pit w("ai_warzombie", r.figure, 45);
    CHECK(w.step_until(F::kOwnMove, 3000));
    w.stand(160);
    for (int i = 0; i < 7; ++i) w.step();
    CHECK_MSG((w.command().forward_move > 0) == r.walks, std::string(r.figure));
  }
}

TEST(a_warrior_keeps_its_guard_while_aimed_at) {
  Pit w("ai_warzombie", "beast1", 400);
  const auto aims = [&](bool at_it) { w.game.clients[0].view_angles[1] = at_it ? 180.0f : 60.0f; };
  aims(true);
  CHECK_MSG(w.step_until(F::kOwnMove, 3000), w.now());
  CHECK(w.c.own_moves[1].move == gc::RtcwCastAttack::kWarriorDefense);
  CHECK(w.c.guards[1] == sv::RtcwGuard::kWhole);
  const int32_t began = w.game.level_time;
  while (w.game.level_time < began + 2500) {
    w.step();
    CHECK(w.c.guards[1] == sv::RtcwGuard::kWhole && w.command().up_move < 0);
  }
  aims(false);
  w.step();
  CHECK(w.c.guards[1] == sv::RtcwGuard::kNone && w.body().torso_timer == 0);
  for (int i = 0; i < 4; ++i) w.step();
  CHECK_MSG(w.func() != F::kOwnMove, w.now());
}

TEST(a_warrior_goes_crouched_behind_its_shield) {
  Pit w("ai_warzombie", "beast1", 400);
  w.c.guarded_at = 1000000;  // no guard of its own
  w.game.clients[0].view_angles[1] = 180;
  for (int i = 0; i < 40; ++i) w.step();
  CHECK_MSG(w.c.guards[1] == sv::RtcwGuard::kMost && w.command().up_move < 0, w.now());
  w.stand(700);
  w.step();
  CHECK(w.c.guards[1] == sv::RtcwGuard::kNone);
}
