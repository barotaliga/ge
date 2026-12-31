// Return to Castle Wolfenstein's sounds of the player's own state (rtcw_own_sounds.hpp): the cry at
// a wound and the pause between two, a fuse's ticks, the barrels up and down, a power's last
// seconds.
//
// ge:summary Tests of the sounds told by changes of Return to Castle Wolfenstein's player state
// ge:keywords test rtcw rtcw_own_sounds pain-voice grenade-fuse barrel-spin powerup-ends
// ge:skill audio classic testing
#include "shooters_edge/games/rtcw/client/rtcw_own_sounds.hpp"

#include <string>

#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"

namespace gc = ge::classic;
namespace se = shooters_edge::client;

namespace {

struct Heard {
  se::RtcwOwnSounds was;
  gc::RtcwPlayerState ps;
  Heard() {
    ps.stats[gc::kRtcwStatHealth] = 100;
    ps.powerups[2] = 12000;
    said(1000);
  }
  std::string said(int32_t ms, se::RtcwOwnAsk ask = {}) {
    ask.time_ms = ms;
    std::string all;
    for (const se::RtcwCue& c : se::rtcw_own_heard(was, ps, ask)) all.append(c.name).append(" ");
    return all;
  }
  std::string hurt(int32_t to, int32_t ms) {
    ps.stats[gc::kRtcwStatHealth] = to;
    return said(ms);
  }
};

}  // namespace

TEST(a_wound_is_cried_at_once_in_a_while) {
  Heard h;
  CHECK(h.hurt(99, 1050).empty());  // a point is no wound
  CHECK(h.hurt(70, 1100) == "*pain75_1.wav ");
  CHECK(h.hurt(40, 1300).empty());
  CHECK(h.hurt(20, 1600) == "*pain25_1.wav ");
  CHECK(h.hurt(0, 3000).empty());  // death has its own voice
}

TEST(another_player_seen_is_no_wound) {
  Heard h;
  h.ps.client = 4;
  CHECK(h.hurt(10, 1100).empty());
}

TEST(a_held_fuse_ticks) {
  Heard h;
  h.ps.grenade_time_left = 3010;
  h.said(1100);
  h.ps.grenade_time_left = 2990;
  CHECK(h.said(1150) == "sound/weapons/grenade/grenpulse3.wav ");
  h.ps.grenade_time_left = 5990;
  h.said(1200, {.dynamite = true});
  h.ps.grenade_time_left = 6010;
  CHECK(h.said(1250, {.dynamite = true}) == "sound/weapons/grenade/grenpulse4.wav ");
}

TEST(the_barrels_run_up_and_down) {
  Heard h;
  CHECK(h.said(1100, {.firing_state = true, .big_gun = true}) ==
        std::string(se::kRtcwSpinUpSound) + " ");
  CHECK(h.said(1200, {.firing_state = true, .big_gun = true}).empty());
  CHECK(h.said(1300, {.big_gun = true}) == std::string(se::kRtcwSpinDownSound) + " ");
}

TEST(a_power_is_counted_down_in_the_campaign_alone) {
  Heard h;
  CHECK(h.said(6900).empty());
  CHECK(h.said(8050) == std::string(se::kRtcwPowerEndsSound) + " ");
  CHECK(h.said(8100).empty());
  CHECK(h.said(9100, {.match = true}).empty());
}

TEST(a_match_calls_its_last_minutes_once_to_each_side) {
  se::RtcwMatchCalls was;
  const auto at = [&was](int32_t second, int32_t side) {
    return std::string(se::rtcw_match_called(
        was, {.time_ms = second * 1000 + 20, .limit_minutes = 10, .side = side}));
  };
  CHECK(at(479, 1).empty());
  CHECK(at(480, 1) == "sound/multiplayer/axis/g-twominutes1.wav");
  CHECK(at(480, 1).empty());
  CHECK(at(570, 2) == "sound/multiplayer/allies/a-thirtyseconds1.wav");
  was = {};
  CHECK(at(500, 1).empty());  // too late to be told
}

TEST(the_winners_music_is_played_once) {
  se::RtcwMatchCalls was;
  CHECK(se::rtcw_match_called(was, {.over = true}).empty());
  CHECK(se::rtcw_match_called(was, {.over = true, .winner = 1}) ==
        "sound/multiplayer/music/l_complete_2.wav");
  CHECK(se::rtcw_match_called(was, {.over = true, .winner = 1}).empty());
}
