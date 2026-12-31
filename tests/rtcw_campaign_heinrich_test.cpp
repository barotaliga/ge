// Heinrich (rtcw_campaign_heinrich.hpp) on an open floor before the player, his enemy.
//
// ge:summary Test: Heinrich's sword, stomp, raised warriors and loosed spirits, his pace and end
// ge:keywords test rtcw cast boss heinrich sword stomp raise-dead spirits burst campaign-frame
// ge:skill shooter testing
#include "shooters_edge/games/rtcw/server/rtcw_campaign_heinrich.hpp"

#include <set>
#include <string>
#include <vector>

#include "check.hpp"
#include "rtcw_campaign_pit.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_harm.hpp"

namespace gc = ge::classic;
namespace sv = shooters_edge::server;
using F = sv::RtcwCastFunc;
using A = gc::RtcwCastAttack;

namespace {

constexpr int32_t kOne = gc::kRtcwWeaponMonsterAttack1, kTwo = gc::kRtcwWeaponMonsterAttack2,
                  kThree = gc::kRtcwWeaponMonsterAttack3;

struct Pit : rtcw_pit::Pit {
  Pit(float away, int32_t weapon) : rtcw_pit::Pit("ai_boss_heinrich", "guard", away) {
    gc::RtcwPlayerState& ps = body();
    for (int32_t& w : ps.weapons) w = 0;
    ps.weapons[static_cast<size_t>(weapon) / 32] |= 1 << (weapon % 32);
    ps.ammo[gc::rtcw_sp_ammo_slot(weapon)] = 999;
    ps.ground_entity = game.clients[0].ground_entity = gc::kRtcwEntityWorld;
  }
  bool begins(A move, int32_t ms = 3000) {
    return step_until(F::kOwnMove, ms) && c.own_moves[1].move == move;
  }
  int32_t clip() { return rtcw_figure::clip(body().torso_anim); }
  bool says(const std::string& sound) const {
    for (const sv::RtcwAnimSound& s : game.anims.sounds)
      if (s.sound == sound) return true;
    return false;
  }
  // Someone else of the level in client slot `slot`, put `at`.
  void joins(int32_t slot, gc::RtcwCastCharacter who, bool asleep, ge::shooter::Vec3f at) {
    sv::RtcwCampaignCast w = c.casts.at(0);
    w.slot = slot;
    w.script = -1;
    w.setup.character = who;
    w.setup.inactive = asleep;
    c.cast_in[static_cast<size_t>(slot)] = static_cast<int32_t>(c.casts.size());
    c.casts.push_back(w);
    game.clients[static_cast<size_t>(slot)] = game.clients[1];
    game.ents[static_cast<size_t>(slot)] = game.ents[1];
    game.ents[static_cast<size_t>(slot)].s.number = slot;
    game.ents[static_cast<size_t>(slot)].r.linked = false;
    place(slot, at);
  }
};

}  // namespace

TEST(his_sword_strikes_once_and_throws_aside) {
  struct Case {
    int32_t clip, after_ms, least, most;
    float aside;  // the player stands along +x: his right is -y
  };
  const Case cases[] = {{rtcw_figure::kLunge, 750, 50, 69, 0},
                        {rtcw_figure::kSideSlash, 680, 30, 44, 400},
                        {rtcw_figure::kSwings + 1, 1300, 60, 79, -400},
                        {rtcw_figure::kSwings + 2, 1300, 60, 79, 400}};
  std::set<int32_t> seen;
  for (uint32_t seed = 1; seed < 60 && seen.size() < 4; ++seed) {
    Pit w(55, kOne);
    w.c.rng = ge::core::make_rng(seed);
    if (!w.begins(A::kHeinrichMelee)) continue;
    const int32_t clip = w.clip();
    if (!seen.insert(clip).second) continue;
    for (const Case& k : cases) {
      if (k.clip != clip) continue;
      w.body().torso_timer = 2900;  // his own figure's clips are longer than the fixture's
      const std::vector<int32_t> at = w.blows(1450);
      CHECK_MSG(at.size() == 1, std::to_string(clip) + ": " + std::to_string(at.size()));
      if (at.empty()) continue;
      CHECK_MSG(at[0] > k.after_ms - 60 && at[0] <= k.after_ms + 100, std::to_string(at[0]));
      const sv::RtcwStrike& s = w.c.strikes.at(0);
      CHECK(s.target == 0 && s.damage >= k.least && s.damage <= k.most);
      CHECK_MSG(std::abs(s.thrown.y - k.aside) < 40, std::to_string(s.thrown.y));
      CHECK(s.thrown.z == (k.aside != 0 ? 200.0f : 0.0f));
      CHECK(w.says("heinrichSwordImpact"));
    }
  }
  CHECK_MSG(seen.size() == 4, std::to_string(seen.size()));
}

TEST(he_stomps_at_an_enemy_farther_off_and_the_ground_throws_it) {
  Pit w(180, kOne);
  CHECK(!w.begins(A::kHeinrichMelee, 2000));  // not in the level's first 12 s
  w.game.level_time = 20000;
  w.game.clients[0].velocity[2] = 0;
  CHECK_MSG(w.begins(A::kHeinrichMelee), w.now());
  CHECK(w.clip() == rtcw_figure::kStomp && w.says("heinrichSwordEarthquakeStart"));
  const int32_t began = w.game.level_time;
  while (w.game.level_time < began + 3000 && w.game.clients[0].velocity[2] == 0) w.step();
  const int32_t after = w.game.level_time - began;
  CHECK_MSG(after > 850 && after <= 1000, std::to_string(after));
  const gc::RtcwPlayerState& p = w.game.clients[0];
  CHECK(p.velocity[2] > 300 && p.velocity[2] <= 420 && p.velocity[0] < 0);  // up and towards him
  CHECK(w.heard(gc::RtcwCastCharacter::kHeinrich, gc::RtcwCastSound::kOrdersDeny));
  CHECK(w.c.strikes.empty());  // out from under his foot
  const float up = p.velocity[2];
  w.game.clients[0].ground_entity = gc::kRtcwEntityNone;
  w.step();
  CHECK(p.velocity[2] == up);  // in the air it feels nothing
}

TEST(he_raises_the_nearest_sleeping_warriors) {
  Pit w(300, kTwo);
  using Who = gc::RtcwCastCharacter;
  w.joins(2, Who::kWarriorZombie, false, {-600, 0, 0});
  w.joins(3, Who::kWarriorZombie, true, {-900, 0, 0});
  w.joins(4, Who::kWarriorZombie, true, {600, 300, 0});
  w.joins(5, Who::kWarriorZombie, true, {-900, 300, 0});
  CHECK_MSG(w.begins(A::kHeinrichRaiseDead, 8000), w.now());
  CHECK(w.says("heinrichRaiseWarriorStart") && w.c.heinrich.to_raise == 2);
  const auto asleep = [&](size_t n) { return w.c.casts.at(n).setup.inactive; };
  const auto hold = [&] { w.body().torso_timer = 2000; };
  for (int32_t t = 0; t < 1100; t += 50, hold()) w.step();
  CHECK(asleep(2) && asleep(3) && asleep(4));
  for (int32_t t = 0; t < 300; t += 50, hold()) w.step();
  CHECK(asleep(2) && !asleep(3) && asleep(4));  // the one by the player
  CHECK(w.game.ents[4].r.linked);
  CHECK(w.c.minds[4].seen[0].seen_at > 0);
  for (int32_t t = 0; t < 2600; t += 50, hold()) w.step();
  CHECK(!asleep(2) && asleep(4) && w.c.heinrich.to_raise == 0);  // three are up
}

TEST(he_lets_the_spirits_loose_and_shows_a_player_outside_their_circle) {
  for (const bool outside : {true, false}) {
    Pit w(300, kThree);
    sv::RtcwSpEntity bats, middle;
    bats.number = 100;
    bats.class_name = "func_bats";
    bats.spawnflags = 4;
    bats.target = "ring";
    bats.radius = outside ? 200 : 400;
    middle.number = 101;
    middle.class_name = "path_corner";
    middle.target_name = "ring";
    w.game.sp[100] = bats;
    w.game.sp[101] = middle;
    CHECK(w.begins(A::kHeinrichSpirits, 9000) == outside);
    CHECK(w.c.heinrich.spirits_loose && w.c.heinrich.to_raise == 0);
  }
}

TEST(his_pace_and_his_end) {
  Pit w(300, kOne);
  w.game.level_time = 100000;
  int32_t& struck = w.c.arms[1].fired_at[kOne];
  const auto walks = [&] { return sv::rtcw_campaign_heinrich_walks(w.game, w.c, 1); };
  w.body().torso_timer = 0;
  struct Step {
    int32_t struck, health, torso;
    bool walks;
  };
  for (const Step& s :
       {Step{84000, 2000, 0, false}, Step{95000, 2000, 0, true}, Step{82000, 2000, 0, true},
        Step{84000, 400, 0, true}, Step{84000, 400, 900, false}}) {
    struck = s.struck;
    w.body().stats[gc::kRtcwStatHealth] = s.health;
    w.body().torso_timer = s.torso;
    CHECK(walks() == s.walks);
  }

  w.joins(2, gc::RtcwCastCharacter::kWarriorZombie, false, {-600, 0, 0});
  w.game.clients[2].stats[gc::kRtcwStatHealth] = 80;
  w.joins(3, gc::RtcwCastCharacter::kWarriorZombie, true, {-900, 0, 0});
  w.body().stats[gc::kRtcwStatHealth] = -5;
  sv::RtcwHurt fatal;
  fatal.slot = 1;
  fatal.take = 50;
  CHECK(sv::rtcw_campaign_died(w.game, w.c, fatal) == sv::RtcwFall::kLies);
  w.c.strikes.clear();
  w.body().torso_timer = 5000;
  w.step();
  CHECK(w.c.strikes.empty() && w.c.bursts.empty());
  w.body().torso_timer = 3900;
  w.step();
  CHECK(w.c.strikes.size() == 1 && w.c.bursts.empty());
  CHECK(w.c.strikes.at(0).target == 2 && w.c.strikes.at(0).damage > 9999);
  w.game.clients[2].stats[gc::kRtcwStatHealth] = 0;
  w.body().torso_timer = 400;
  w.step();
  CHECK(w.c.bursts == std::vector<int32_t>{1} && w.c.strikes.size() == 1);
  w.step();
  CHECK(w.c.bursts.size() == 1);
}
