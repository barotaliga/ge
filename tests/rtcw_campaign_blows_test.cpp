// Monsters that strike instead of shooting (rtcw_campaign_blows.hpp) and the warrior zombie's
// shield (rtcw_campaign_guard.hpp), each on an open floor before the player, its enemy.
//
// ge:summary Test: a campaign monster's swings land when they should, and a warrior holds its guard
// ge:keywords test rtcw cast monster melee swing kick guard shield charge campaign-frame
// ge:skill shooter testing
#include "shooters_edge/rtcw/server/rtcw_campaign_blows.hpp"

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

#include "check.hpp"
#include "gen3/space.hpp"
#include "rtcw_campaign_rooms.hpp"
#include "rtcw_test_figure.hpp"

namespace gc = ge::classic;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;
using F = sv::RtcwCastFunc;
using rtcw_crowd::Crowd;

namespace {

std::vector<sv::RtcwSpawnPairs> one(const char* kind) {
  return {{{"classname", "worldspawn"}},
          {{"classname", kind}, {"origin", "0 0 0"}, {"ainame", "beast"}},
          {{"classname", "info_player_start"}, {"origin", "300 0 0"}}};
}

// A monster of `kind` at the middle wearing `figure`, facing the player `away` from it, who does
// not look at it.
struct Pit : Crowd {
  Pit(const char* kind, const char* figure, float away)
      : Crowd(one(kind), "", {away, 0, 0}, rtcw_crowd::open_level(), rtcw_figure::files()) {
    sv::rtcw_anims_wear(game.anims, 1, figure);
    for (sv::RtcwBotWorld& w : c.worlds) {
      w.aas = std::make_unique<ge::gen3::Aas>(rtcw_rooms::rooms());
      w.lib =
          std::make_unique<ge::gen3::BotLib>(ge::gen3::bot_lib(*w.aas, ge::gen3::bot_settings()));
    }
    game.ents[0].r.contents = gc::kRtcwBody;
    stand(away);
    place(1, {0, 0, 0});  // it spawns 9 up
    game.clients[0].view_angles[1] = 90;
    game.clients[0].weapon = gc::kRtcwWeaponMp40;
    c.strikes.clear();
    game.anims.sounds.clear();
  }
  void stand(float away) {
    place(0, {away, 0, 0});
    ge::gen3::space_link(*space, game.ents[0]);
  }
  F func() const { return c.thinks[1].func; }
  gc::RtcwPlayerState& body() { return game.clients[1]; }
  const gc::RtcwCommand& command() const { return c.cast_commands[1]; }

  void step() {
    run(50);
    body().view_angles[0] = c.drives[1].view.x;
    body().view_angles[1] = c.drives[1].view.y;
    body().weapon = c.arms[1].weapon;
    for (int32_t* t : {&body().legs_timer, &body().torso_timer}) *t = std::max(*t - 50, 0);
  }
  bool step_until(F f, int32_t ms) {
    for (const int32_t end = game.level_time + ms; game.level_time < end && func() != f;) step();
    return func() == f;
  }
  // When each blow of its next move fell, from the move's start.
  std::vector<int32_t> blows(int32_t ms) {
    std::vector<int32_t> at;
    const int32_t began = game.level_time;
    size_t known = c.strikes.size();
    while (game.level_time < began + ms) {
      step();
      for (; known < c.strikes.size(); ++known) at.push_back(game.level_time - began);
    }
    return at;
  }
  bool heard(gc::RtcwCastCharacter who, gc::RtcwCastSound sound) const {
    const auto name = gc::rtcw_cast_row(who).sounds[static_cast<size_t>(sound)];
    return std::any_of(game.anims.sounds.begin(), game.anims.sounds.end(),
                       [&](const sv::RtcwAnimSound& s) { return s.sound == name; });
  }
  std::string now() const {
    return std::to_string(static_cast<int>(func())) + " with " + std::to_string(c.arms[1].weapon);
  }
};

using C = gc::RtcwCastCharacter;
using S = gc::RtcwCastSound;

}  // namespace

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
  const auto aims = [&](bool at_it) { w.game.clients[0].view_angles[1] = at_it ? 180 : 60; };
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
