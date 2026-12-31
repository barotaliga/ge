// Monsters that strike from afar (rtcw_campaign_powers.hpp), each on an open floor before the
// player, its enemy.
//
// ge:summary Test: a loper's leap and shock, a zombie's flame and spirits, and Helga's spirits
// ge:keywords test rtcw cast monster loper leap shock zombie-flame spirit helga campaign-frame
// ge:skill shooter testing
#include "shooters_edge/games/rtcw/server/rtcw_campaign_powers.hpp"

#include <string>

#include "check.hpp"
#include "rtcw_campaign_pit.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_blows.hpp"

namespace gc = ge::classic;
namespace sv = shooters_edge::server;
using F = sv::RtcwCastFunc;
using A = gc::RtcwCastAttack;

namespace {

struct Pit : rtcw_pit::Pit {
  using rtcw_pit::Pit::Pit;
  // Only `weapon` left in its hands, or put there.
  void arm(int32_t weapon) {
    gc::RtcwPlayerState& ps = body();
    for (int32_t& w : ps.weapons) w = 0;
    ps.weapons[static_cast<size_t>(weapon) / 32] |= 1 << (weapon % 32);
    ps.ammo[gc::rtcw_sp_ammo_slot(weapon)] = 999;
  }
  bool begins(A move, int32_t ms = 3000) {
    return step_until(F::kOwnMove, ms) && c.own_moves[1].move == move;
  }
  bool marked(int32_t flag) const { return (game.clients[1].entity_flags & flag) != 0; }
  void steps(int32_t ms) {
    for (const int32_t end = game.level_time + ms; game.level_time < end;) step();
  }
  // Whether it is still in the move that began at `began`.
  bool still(int32_t began) const {
    return func() == F::kOwnMove && c.thinks[1].changed_at == began;
  }
  // How long the move lasts from here, `most` at the most.
  int32_t lasts(int32_t most) {
    const int32_t from = game.level_time, began = c.thinks[1].changed_at;
    while (still(began) && game.level_time < from + most) step();
    return game.level_time - from;
  }
};

constexpr int32_t kOne = gc::kRtcwWeaponMonsterAttack1, kTwo = gc::kRtcwWeaponMonsterAttack2,
                  kThree = gc::kRtcwWeaponMonsterAttack3;

}  // namespace

TEST(a_loper_leaps_at_its_enemy_and_burns_it_in_the_air) {
  Pit w("ai_loper", "guard", 300);
  w.arm(kTwo);
  CHECK_MSG(w.begins(A::kLoperLeap), w.now());
  CHECK(w.body().velocity[0] > 700 && w.body().velocity[2] == 300);
  CHECK(rtcw_figure::clip(w.body().legs_anim) == rtcw_figure::kLeap);
  w.body().ground_entity = gc::kRtcwEntityNone;
  w.place(1, {160, 0, 60});
  w.steps(150);
  CHECK(w.c.strikes.size() == 1 && w.marked(sv::kRtcwFlagPower));
  const sv::RtcwStrike s = w.c.strikes.at(0);
  CHECK(s.damage == 10 && s.target == 0 && s.cause == gc::kRtcwDeathLoperLeap && s.reach == 0);

  w.body().ground_entity = gc::kRtcwEntityWorld;
  w.place(1, {200, 0, 0});
  w.step();
  CHECK(rtcw_figure::clip(w.body().legs_anim) == rtcw_figure::kLand);
  const size_t struck = w.c.strikes.size();
  const int32_t slides = w.lasts(3000);
  CHECK_MSG(slides >= 500 && slides <= 850, std::to_string(slides));
  CHECK(w.c.strikes.size() == struck);
}

TEST(a_loper_shocks_the_ground_until_nobody_is_near) {
  Pit w("ai_loper", "guard", 120);
  w.arm(kThree);
  CHECK_MSG(w.begins(A::kLoperZap), w.now());
  const std::vector<int32_t> at = w.blows(1500);
  CHECK_MSG(!at.empty() && at[0] == 950, at.empty() ? "none" : std::to_string(at[0]));
  CHECK_MSG(at.size() == 4, std::to_string(at.size()));  // every third think, past 100 ms
  for (const sv::RtcwStrike& s : w.c.strikes)
    CHECK(s.reach == 200 && s.damage == 20 && s.target == -1 &&
          s.cause == gc::kRtcwDeathLoperGround);
  CHECK(w.marked(sv::kRtcwFlagPowerThree) && w.func() == F::kOwnMove);
  w.stand(600);
  w.steps(200);
  CHECK(w.func() != F::kOwnMove && w.c.moods[1].pause_until > w.game.level_time);
}

TEST(a_zombie_with_the_flame_burns_four_seconds_or_until_its_enemy_is_far) {
  Pit w("ai_zombie", "guard", 200);
  w.arm(kOne);
  CHECK_MSG(w.begins(A::kZombieFlame), w.now());
  const gc::RtcwEntityState& s = w.game.ents[1].s;
  CHECK(s.frame == 1 && s.other_entity2 == 0 && s.fire_start == w.game.level_time);
  CHECK(rtcw_figure::clip(w.body().torso_anim) == rtcw_figure::kJet);
  w.steps(500);
  CHECK(w.marked(sv::kRtcwFlagPowerThree) && s.fire_end == w.game.level_time + 2000);
  CHECK(w.c.strikes.empty() && w.c.drives[1].ideal.x > 10);
  const int32_t left = w.lasts(9000);
  CHECK_MSG(left > 3400 && left <= 3600, std::to_string(left));

  Pit far("ai_zombie", "guard", 200);
  far.arm(kOne);
  CHECK(far.begins(A::kZombieFlame));
  far.stand(700);
  far.steps(300);
  CHECK(far.game.ents[1].s.fire_end - far.game.level_time <= 1500);
  CHECK(!far.marked(sv::kRtcwFlagPowerThree));
}

TEST(spirits_come_for_their_time) {
  const struct {
    const char *kind, *figure;
    A move;
    int32_t ms;
  } rows[] = {{"ai_zombie", "beast1", A::kZombieSpirit, 6000},
              {"ai_boss_helga", "beast1", A::kHelgaSpirit, 8000}};
  for (const auto& r : rows) {
    Pit w(r.kind, r.figure, 400);
    w.arm(kTwo);
    CHECK_MSG(w.begins(r.move), std::string(r.kind) + " " + w.now());
    const int32_t began = w.game.level_time;
    CHECK(w.game.ents[1].s.effect_times[0] == began && w.game.ents[1].s.other_entity2 == 0);
    CHECK(sv::rtcw_campaign_own_move_holds(w.c, 1) == (r.move == A::kHelgaSpirit));
    int32_t marked_ms = 0;
    while (w.still(began) && w.game.level_time < began + 12000) {
      w.step();
      if (w.still(began) && w.marked(sv::kRtcwFlagPower)) marked_ms = w.game.level_time - began;
    }
    CHECK_MSG(marked_ms == r.ms, std::to_string(marked_ms));
    const int32_t took = w.game.level_time - began;
    CHECK_MSG(took == r.ms + 1050, std::to_string(took));
    CHECK(w.c.strikes.empty() && w.game.ents[1].s.origin2[0] == 400);
  }
}

TEST(spirits_stop_once_their_enemy_is_dead) {
  Pit w("ai_zombie", "beast1", 400);
  w.arm(kTwo);
  CHECK(w.begins(A::kZombieSpirit));
  w.steps(1000);
  CHECK(w.marked(sv::kRtcwFlagPower));
  w.game.clients[0].stats[gc::kRtcwStatHealth] = 0;
  const int32_t left = w.lasts(3000);
  CHECK_MSG(left <= 50, std::to_string(left));
}

TEST(zombies_take_turns_with_their_spirits) {
  Pit w("ai_zombie", "beast1", 400);
  w.arm(kTwo);
  w.c.spirits_at = 1000000;  // another zombie's are out
  CHECK(!w.begins(A::kZombieSpirit, 2000));
}

TEST(helga_charges_a_while_after_her_spirits) {
  Pit w("ai_boss_helga", "beast1", 400);
  const auto charges = [&] { return w.game.anims.now[1].value[gc::kRtcwCondCharging][0] != 0; };
  w.step();
  CHECK(!charges());
  w.c.arms[1].fired_at[static_cast<size_t>(kTwo)] = w.game.level_time;
  w.step();
  CHECK(charges());
}
