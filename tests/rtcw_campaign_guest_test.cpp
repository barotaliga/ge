// Quake's and Quake II's monsters over the campaign's characters (rtcw_campaign_guest.hpp): who
// takes one, and what each does before the player on an open floor.
//
// ge:summary Test: a guest monster stands in, strikes, shoots, flinches, dies and shows its frames
// ge:keywords test rtcw classic-remix sv_monsters guest monster blow shot flinch death frame
// ge:skill classic shooter testing
#include "shooters_edge/rtcw/server/rtcw_campaign_guest.hpp"

#include <algorithm>
#include <string>
#include <utility>

#include "check.hpp"
#include "rtcw_campaign_pit.hpp"
#include "shooters_edge/rtcw/server/rtcw_campaign_frame.hpp"

namespace gc = ge::classic;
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

TEST(an_enemy_comes_with_its_guests_health_and_shows_it) {
  for (const char* game : {"q1", "q2"})
    for (const char* kind : {"ai_soldier", "ai_zombie", "ai_blackguard", "ai_supersoldier"}) {
      Guest w(kind, 300, game);
      CHECK_MSG(sv::rtcw_campaign_guest(w.c, 1) != nullptr, std::string(kind) + " " + game);
      CHECK(w.row().game == game);
      CHECK(w.body().stats[gc::kRtcwStatHealth] == w.row().health);
      CHECK(w.game.ents[1].s.model2 == w.c.guests[1].guest);
      CHECK(w.game.anims.hushed[1]);
    }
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
