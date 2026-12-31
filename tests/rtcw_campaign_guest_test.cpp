// Quake's and Quake II's monsters over the campaign's characters (rtcw_campaign_guest.hpp): who
// takes one, and what each does before the player on an open floor.
//
// ge:summary Test: a guest monster stands in, strikes, shoots, flinches, dies and shows its frames
// ge:keywords test rtcw classic-remix sv_monsters guest monster blow shot flinch death frame
// ge:skill classic shooter testing
#include "shooters_edge/games/rtcw/server/rtcw_campaign_guest.hpp"

#include <algorithm>
#include <string>
#include <utility>

#include "check.hpp"
#include "rtcw_campaign_pit.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_frame.hpp"

namespace gc = ge::classic;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;
using F = sv::RtcwCastFunc;
using rtcw_pit::Pit;

namespace {

struct Guest : Pit {
  Guest(const char* kind, float away, std::string_view guests)
      : Pit(kind, "beast1", away, guests) {}
  const gc::RtcwGuest& row() const { return *sv::rtcw_campaign_guest(c, 1); }
  int32_t frame() const { return game.ents[1].s.frame; }
  bool cried(std::string_view name) const {
    return !name.empty() && std::any_of(game.anims.sounds.begin(), game.anims.sounds.end(),
                                        [&](const sv::RtcwAnimSound& s) {
                                          return s.sound == "sound/" + std::string(name);
                                        });
  }
  bool within(gc::RtcwGuestRun run) const { return frame() >= run.first && frame() <= run.last; }
};

}  // namespace

TEST(guests_stay_out_of_the_story_scenes) {
  CHECK(sv::rtcw_guests_on("village1", "q1") == "q1");
  for (const char* map : {"cutscene1", "boss2", "end"})
    CHECK(sv::rtcw_guests_on(map, "q1").empty());
}

TEST(nobody_stands_in_unless_asked) {
  Guest w("ai_zombie", 300, "");
  CHECK(sv::rtcw_campaign_guest(w.c, 1) == nullptr && w.game.ents[1].s.model2 == 0);
  sv::RtcwCampaignCast doctor;
  doctor.setup.character = gc::RtcwCastCharacter::kSoldier;
  doctor.setup.skin = "drz/xlab1";
  CHECK(!sv::rtcw_campaign_takes_guest(doctor, "q1"));
}

#if SE_BUILT_Q1 && SE_BUILT_Q2

TEST(an_enemy_keeps_its_own_health_under_its_guest_and_shows_it) {
  for (const char* game : {"q1", "q2"})
    for (const char* kind : {"ai_soldier", "ai_zombie", "ai_blackguard", "ai_supersoldier"}) {
      Guest w(kind, 300, game);
      CHECK_MSG(sv::rtcw_campaign_guest(w.c, 1) != nullptr, std::string(kind) + " " + game);
      CHECK(w.row().game == game);
      Guest own(kind, 300, "");
      CHECK(w.body().stats[gc::kRtcwStatHealth] == own.body().stats[gc::kRtcwStatHealth]);
      CHECK(w.game.ents[1].s.model2 == w.c.guests[1].guest);
      CHECK(w.game.anims.hushed[1]);
    }
}

TEST(unmatched_a_guest_comes_with_its_own_health) {
  sv::RtcwCampaignCast cast;
  cast.setup.character = gc::RtcwCastCharacter::kSoldier;
  CHECK(sv::rtcw_campaign_takes_guest(cast, "q1", false) && cast.harm == 1);
  CHECK(cast.setup.health == gc::rtcw_guest(cast.guest).health);
}

// A quarter of ten points: 2, 3 and round again; nothing yet while a hit is short of one.
TEST(a_guests_hits_carry_the_part_of_a_point_left_over) {
  Guest w("ai_soldier", 300, "q1");
  sv::RtcwGuestNow& g = w.c.guests[1];
  g.harm = 0.25F;
  g.harm_left = 0;
  int32_t sum = 0;
  for (const int32_t want : {2, 3, 2, 3}) {
    const int32_t dealt = sv::rtcw_campaign_guest_deals(w.c, 1, 10);
    CHECK(dealt == want);
    sum += dealt;
  }
  CHECK(sum == 10);
  for (const int32_t want : {0, 0, 0, 1}) CHECK(sv::rtcw_campaign_guest_deals(w.c, 1, 1) == want);
  CHECK(sv::rtcw_campaign_guest_deals(w.c, 0, 10) == 10);  // the player's are his own
}

TEST(a_guest_strikes_when_its_own_blow_lands) {
  // A knight's blade lands on its third step and its fifth; a mutant's claws 0.7 s in or later.
  for (const auto& [game, first] : {std::pair{"q1", 200}, {"q2", 300}}) {
    Guest w("ai_warzombie", 45, game);
    CHECK_MSG(w.step_until(F::kOwnMove, 6000), std::string(game) + ": " + w.now());
    const sv::RtcwGuestNow& g = w.c.guests[1];
    CHECK_MSG(g.attack >= 0, game);
    if (g.attack < 0 || g.attack >= gc::kRtcwGuestBlows) continue;
    const gc::RtcwGuestRun run = w.row().attacks[size_t(g.attack)].runs[0];
    w.step();
    CHECK(w.within(run));
    const auto at = w.blows(1500);
    CHECK_MSG(!at.empty() && at[0] >= first - 100 && at[0] <= first + 700,
              std::string(w.row().name) + " " + std::to_string(at.empty() ? -1 : at[0]));
    for (const sv::RtcwStrike& s : w.c.strikes) CHECK(s.slot == 1 && s.target == 0 && s.damage > 0);
  }
}

TEST(a_guest_with_a_gun_sends_its_shots_from_afar) {
  using What = sv::RtcwGuestShot::What;
  for (const auto& [game, rounds] : {std::pair{"q1", 4}, {"q2", 1}}) {
    Guest w("ai_soldier", 300, game);
    int shots = 0;
    for (int i = 0; i < 600 && shots == 0; ++i) {
      w.step();
      for (const sv::RtcwGuestShot& s : w.c.guest_shots) {
        ++shots;
        CHECK(s.slot == 1 && s.damage > 0 && s.way.x > 0.9F);
        CHECK(s.what == What::kRound || s.what == What::kSent);
        // from its gun, not its middle
        CHECK(s.from.z > w.body().origin[2] - 24);
      }
    }
    CHECK_MSG(shots >= rounds, std::string(w.row().name) + " " + w.now());
    // it fights with nothing of the character's own
    CHECK((w.command().buttons & 1) == 0);
  }
}

// A rocket flown at Quake II's soldier from in front, over and over: one in four is ducked from, by
// the frames of his duck, his body down in the middle of it and up again after.
TEST(a_soldier_of_quake_2_ducks_from_a_rocket) {
  constexpr sh::Vec3f kFrom{300, 0, 40}, kRocket{-1000, 0, 0};
  Guest w("ai_soldier", 300, "q2");
  sv::RtcwGuestNow& g = w.c.guests[1];
  int ducks = 0;
  constexpr int kTries = 80;
  for (int i = 0; i < kTries; ++i) {
    w.c.drives[1].view.y = w.c.drives[1].ideal.y = 0;
    sv::rtcw_campaign_guest_offered(w.game, w.c, 0, kFrom, kRocket);
    if (g.duck.duck_frame < 0) continue;
    ++ducks;
    const int32_t first = g.duck.duck_shoot ? 30 : 45, last = g.duck.duck_shoot ? 38 : 49;
    bool went_down = false;
    for (int s = 0; s < 80 && g.duck.duck_frame >= 0; ++s) {
      w.step();
      CHECK_MSG(w.frame() >= first && w.frame() <= last, std::to_string(w.frame()));
      went_down = went_down || (g.duck.ducked && (w.command().up_move < 0));
    }
    CHECK(went_down && g.duck.duck_frame < 0);
    w.run(1000);
  }
  CHECK_MSG(ducks > kTries / 10 && ducks < kTries / 2, std::to_string(ducks));
}

TEST(nobody_ducks_from_behind_or_beside_the_line) {
  Guest w("ai_soldier", 300, "q2");
  const sv::RtcwGuestNow& g = w.c.guests[1];
  for (int i = 0; i < 60; ++i) {
    w.c.drives[1].view.y = 0;
    sv::rtcw_campaign_guest_offered(w.game, w.c, 0, {300, 0, 40}, {0, 1000, 0});
    CHECK(g.duck.duck_frame < 0);
    w.c.drives[1].view.y = 180;
    sv::rtcw_campaign_guest_offered(w.game, w.c, 0, {300, 0, 40}, {-1000, 0, 0});
    CHECK(g.duck.duck_frame < 0);
  }
}

TEST(a_guest_falls_its_own_way_and_lies) {
  Guest w("ai_soldier", 300, "q1");
  w.game.anims.sounds.clear();
  gc::RtcwPlayerState& ps = w.body();
  ps.stats[gc::kRtcwStatHealth] = -5;
  sv::RtcwHurt hurt;
  hurt.slot = 1, hurt.attacker = 0, hurt.take = 40;
  CHECK(sv::rtcw_campaign_died(w.game, w.c, hurt) == sv::RtcwFall::kLies);
  CHECK(w.cried(w.row().deaths[0]) || w.cried(w.row().deaths[1]));
  w.run(3000);
  bool last = false;
  for (const gc::RtcwGuestRun& r : w.row().falls) last = last || (r.set() && w.frame() == r.last);
  CHECK_MSG(last, std::to_string(w.frame()));
}

TEST(a_guest_blown_apart_tells_how_hard) {
  for (const char* game : {"q1", "q2"}) {
    Guest w("ai_soldier", 300, game);
    w.body().stats[gc::kRtcwStatHealth] = -90;
    sv::RtcwHurt hurt;
    hurt.slot = 1, hurt.attacker = 0, hurt.take = 120;
    CHECK(sv::rtcw_campaign_died(w.game, w.c, hurt) == sv::RtcwFall::kBursts);
    CHECK(w.cried(w.row().gibbed));
    CHECK_MSG(w.frame() == (w.row().game == "q1" ? 90 : 120), std::to_string(w.frame()));
    w.run(200);
    CHECK(w.frame() >= 90);
  }
}

TEST(only_a_monster_that_gets_up_in_its_own_game_does) {
  for (const auto& [game, fall] :
       {std::pair{"q1", sv::RtcwFall::kWaits}, {"q2", sv::RtcwFall::kLies}}) {
    Guest w("ai_zombie", 300, game);
    w.body().stats[gc::kRtcwStatHealth] = -5;
    sv::RtcwHurt hurt;
    hurt.slot = 1, hurt.attacker = 0, hurt.take = 40;
    CHECK_MSG(sv::rtcw_campaign_died(w.game, w.c, hurt) == fall, game);
  }
}

#endif
