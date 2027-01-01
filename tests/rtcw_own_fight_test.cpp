// Tests: the player's own fight counted off a server's snapshots
// (games/shooters_edge/games/rtcw/client/ rtcw_own_fight.hpp) and told to classic remix's blood,
// hit beep and medals: a blow with its way, a fall with none, a hit in a match and in the campaign,
// and a man put down.
//
// ge:summary Tests of the blows, hits and kills Return to Castle Wolfenstein tells classic remix
// ge:keywords test rtcw remix rtcw_own_fight cr_hurt cr_hitsound cr_awards blow-count hit-count
// ge:skill testing classic
#include <cmath>
#include <string>
#include <utility>

#include "check.hpp"
#include "rtcw_tape.hpp"
#include "shooters_edge/client/remix/remix_voice.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_heard_as.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_own_fight.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_numbers.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/profiles/built_games.hpp"
#if SE_BUILT_Q3
#include "shooters_edge/client/remix/remix_voice_q3.hpp"
#include "shooters_edge/games/q3/defs/q3_awards.hpp"
#endif

namespace {

namespace cl = shooters_edge::client;
namespace cn = shooters_edge::net;
namespace gc = ge::classic;
using Release = gc::RtcwRelease;
using rtcw_tape::Tape;
using rtcw_tape::Watch;

constexpr size_t kHarm = 1;  // the kept value a match counts harm in
constexpr int32_t kEventsFrom = 40, kDied = 86, kBodyHit = 70;

cl::VoiceStanding standing(const Watch& w) {
  cl::VoiceStanding now;
  CHECK(cl::rtcw_voice_standing(w.demo.state, now));
  return now;
}

// An entity that is one event alone.
cn::RtcwEntityState told(int32_t number, int32_t event, int32_t other, int32_t other2) {
  cn::RtcwEntityState e;
  e.number = number;
  e.type = kEventsFrom + event;
  e.other_entity = other;
  e.other_entity2 = other2;
  return e;
}

}  // namespace

TEST(a_blow_is_counted_once_with_its_way_and_a_fall_with_none) {
  gc::RtcwPlayerState ps;
  ps.client = 3;
  ps.damage_event = 9;
  ps.damage_count = 12;
  cl::RtcwOwnFight f;
  cl::rtcw_own_fight_state(f, ps, Release::kMulti);
  CHECK(f.blows == 0 && f.hurts == 0);  // taken before he was looked through
  ++ps.damage_event;
  ps.damage_yaw = 64;  // toward +y
  cl::rtcw_own_fight_state(f, ps, Release::kMulti);
  cl::rtcw_own_fight_state(f, ps, Release::kMulti);
  CHECK(f.blows == 1 && f.hurts == 0 && f.cost == 12);
  CHECK(std::fabs(f.way[1] - 1) < 1e-4 && std::fabs(f.way[0]) < 1e-4);
  ++ps.damage_event;
  ps.damage_yaw = ps.damage_pitch = 255;
  cl::rtcw_own_fight_state(f, ps, Release::kMulti);
  CHECK(f.blows == 1 && f.hurts == 1);
  ps.client = 4;  // another's eyes, with blows and hits of his own
  ++ps.damage_event;
  ps.persistant[kHarm] = 50;
  cl::rtcw_own_fight_state(f, ps, Release::kMulti);
  CHECK(f.blows == 1 && f.hurts == 1 && f.hits == 0);
}

TEST(a_hit_is_harm_done_to_the_other_side) {
  gc::RtcwPlayerState ps;
  cl::RtcwOwnFight f;
  cl::rtcw_own_fight_state(f, ps, Release::kMulti);
  ps.persistant[kHarm] = 14;
  cl::rtcw_own_fight_state(f, ps, Release::kMulti);
  cl::rtcw_own_fight_state(f, ps, Release::kMulti);
  CHECK(f.hits == 1);
  ps.persistant[kHarm] = 4;  // his own side
  cl::rtcw_own_fight_state(f, ps, Release::kMulti);
  CHECK(f.hits == 1 && f.told == 1);
  // In the campaign the rounds count by their events; the number alone tells the hit marker.
  ps.persistant[kHarm] = 24;
  cl::rtcw_own_fight_state(f, ps, Release::kSingle);
  CHECK(f.hits == 1 && f.told == 2);
}

TEST(the_rifles_rounds_are_counted_with_and_without_its_scope) {
  gc::RtcwPlayerState ps;
  cl::RtcwOwnFight f;
  ps.weapon = gc::kRtcwMpWeaponSniperrifle;
  ps.ammo_clip[gc::kRtcwMpWeaponMauser] = 7;
  cl::rtcw_own_fight_state(f, ps, Release::kMulti);
  CHECK(f.weapon == gc::kRtcwWeaponSniperrifle && f.rounds == 7);
  ps.weapon = gc::kRtcwMpWeaponMauser;
  cl::rtcw_own_fight_state(f, ps, Release::kMulti);
  CHECK(f.weapon == gc::kRtcwWeaponMauser && f.rounds == 7);
}

TEST(a_match_tells_the_men_he_put_down_and_not_his_points) {
  Tape<cn::RtcwMpRecords> t(60);
  for (const auto& [slot, side] : {std::pair{0, 1}, {1, 2}, {2, 1}})
    t.game.strings[size_t(gc::rtcw_mp_text(544)) + size_t(slot)] =
        std::string("n\\p\\t\\") + std::to_string(side);
  t.now.player.weapon = gc::kRtcwMpWeaponKnife;
  t.begin();
  t.tick();
  t.now.player.persistant[0] = 10;  // an objective
  t.now.player.persistant[kHarm] = 30;
  t.now.entities = {told(200, gc::rtcw_mp_event(kDied), 1, 0)};
  t.tick();
  t.now.entities = {told(201, gc::rtcw_mp_event(kDied), 2, 0)};  // one of his own
  t.tick();
  t.now.entities = {told(202, gc::rtcw_mp_event(kDied), 0, 0)};  // himself
  t.tick();
  Watch w(std::move(t.file));
  w.next();
  CHECK(standing(w).score == 0 && standing(w).hits == 0 && standing(w).melee);
  w.next();
  CHECK(standing(w).score == 1 && standing(w).hits == 1);
  CHECK(w.demo.state.hits == 1);  // the hit marker's
  w.next();
  w.next();
  CHECK(standing(w).score == 1 && standing(w).in_game && !standing(w).precise);
}

TEST(the_campaign_tells_his_blows_and_his_rounds_that_struck) {
  Tape<cn::RtcwSpRecords> t(49);
  t.begin();
  t.tick();
  t.now.player.damage_event = 1;
  t.now.player.damage_count = 5;  // from +x's far side, going +x
  t.now.entities = {told(200, kBodyHit, 0, 0), told(201, kBodyHit, 4, 0)};
  t.tick();
  Watch w(std::move(t.file));
  w.next();
  CHECK(standing(w).seen && !standing(w).in_game && standing(w).hits == 0);
  w.next();
  const cl::VoiceStanding now = standing(w);
  CHECK(now.hits == 1);  // the other's round is not his
  CHECK(now.blows == 1 && now.blow_cost == 5 && now.health == 80 && !now.dead);
  CHECK(now.blow_from.x < now.eye.x - 60 && std::fabs(now.blow_from.y - now.eye.y) < 0.01F);
}

#if SE_BUILT_Q3
// `cr_awards q3` over a match's snapshots: two rifle rounds that land in a row, then a man knifed.
TEST(the_borrowed_medals_are_earned_in_a_match) {
  Tape<cn::RtcwMpRecords> t(60);
  for (const auto& [slot, side] : {std::pair{0, 1}, {1, 2}})
    t.game.strings[size_t(gc::rtcw_mp_text(544)) + size_t(slot)] =
        std::string("n\\p\\t\\") + std::to_string(side);
  t.now.player.weapon = gc::kRtcwMpWeaponMauser;
  t.now.player.ammo_clip[gc::kRtcwMpWeaponMauser] = 10;
  t.begin();
  t.tick();
  for (int32_t round = 1; round <= 2; ++round) {
    t.now.player.ammo_clip[gc::kRtcwMpWeaponMauser] = 10 - round;
    t.now.player.persistant[kHarm] = 40 * round;
    t.tick();
  }
  t.now.player.weapon = gc::kRtcwMpWeaponKnife;
  t.tick();
  t.now.entities = {told(200, gc::rtcw_mp_event(kDied), 1, 0)};
  t.tick();
  Watch w(std::move(t.file));
  cl::RemixAwards judged;
  const auto medals = [&](gc::Q3Award which) {
    w.next();
    cl::VoiceStanding now = standing(w);
    now.warm_up = false;
    cl::remix_awards_frame(judged, now);
    return now.awards[size_t(which)];
  };
  CHECK(medals(gc::Q3Award::impressive) == 0);
  CHECK(medals(gc::Q3Award::impressive) == 0);
  CHECK(medals(gc::Q3Award::impressive) == 1);
  CHECK(medals(gc::Q3Award::humiliation) == 0);
  CHECK(medals(gc::Q3Award::humiliation) == 1);
}
#endif  // SE_BUILT_Q3
