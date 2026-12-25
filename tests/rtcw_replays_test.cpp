// RETURN TO CASTLE WOLFENSTEIN'S ACTION REPLAYS: a short multiplayer match written as one player's
// own recording. Anna (0, whose recording it is) throws Bo (3) up with a Panzerfaust and blows him
// apart in the air with the next; later she kills three in nine seconds more, each told by the
// game's own notices. Both moments are found and the replay opens before the shot that threw him;
// Bo's kill of somebody is not hers, and is not shown in her recording.
//
// ge:summary Return to Castle Wolfenstein's action replays: an air gib from its launch, a streak
// ge:keywords test rtcw action-replay air-gib launch streak watched panzerfaust moment-word
// ge:skill shooter replay testing
#include <algorithm>
#include <cmath>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "rtcw_tape.hpp"
#include "shooter/match_highlights.hpp"
#include "shooters_edge/rtcw/client/rtcw_moments.hpp"
#include "shooters_edge/rtcw/defs/rtcw_mp_shots.hpp"
#include "shooters_edge/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/rtcw/defs/rtcw_numbers.hpp"
#include "shooters_edge/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge_replay_watch.hpp"

namespace cl = shooters_edge::client;
namespace cn = shooters_edge::net;
namespace gc = ge::classic;
using ge::shooter::Launch;
using replay_watch::of_kind;

namespace {

// Twenty snapshots a second; the times are snapshots.
constexpr int kFired = 190, kThrown = 200, kGibbed = 220, kEnd = 800;
constexpr int kDied = 86, kBlownApart = 90, kAtAPlace = 40;
struct Told {
  int at, victim, killer;
};
constexpr Told kTold[] = {{kGibbed, 3, 0}, {360, 5, 0}, {420, 3, 0},
                          {480, 5, 0},     {540, 3, 0}, {680, 5, 3}};

cn::RtcwEntityState rocket(int number, float along, float z) {
  cn::RtcwEntityState r;
  r.number = number;
  r.type = 3;
  r.weapon = gc::kRtcwMpWeaponPanzerfaust;
  r.pos.base[0] = -280 + 580 * along;
  r.pos.base[2] = 40 + (z - 40) * along;
  return r;
}

cn::RtcwEntityState soldier(int c, int k) {
  const float up = float(k - kThrown) * 0.05f;
  const bool thrown = c == 3 && k >= kThrown && k <= kGibbed;
  cn::RtcwEntityState e;
  e.number = e.client = c;
  e.type = gc::kRtcwTypePlayer;
  e.weapon = gc::kRtcwMpWeaponMp40;
  e.pos.base[0] = 300;
  e.pos.base[1] = c == 5 ? 600.0f : 0.0f;
  e.pos.base[2] = 24 + (thrown ? 620 * up - 400 * up * up : 0);
  for (const Told& t : kTold)
    if (t.victim == c && k >= t.at && k < t.at + 30) e.flags |= gc::kRtcwFlagDead;
  if (c == 3 && k >= kGibbed) {
    e.event_sequence = 1;
    e.events[0] = gc::rtcw_mp_event(kBlownApart);
  }
  return e;
}

const std::vector<uint8_t>& match_bytes() {
  static const std::vector<uint8_t> bytes = [] {
    rtcw_tape::Tape<cn::RtcwMpRecords> t(60);
    const auto players = size_t(gc::rtcw_mp_text(544));
    t.game.strings[players + 0] = "n\\Anna\\t\\1";
    t.game.strings[players + 3] = "n\\Bo\\t\\2";
    t.game.strings[players + 5] = "n\\Carl\\t\\2";
    t.now.player.origin[0] = -300;
    t.now.player.origin[2] = 24;
    t.now.player.weapon = gc::kRtcwMpWeaponPanzerfaust;
    t.begin();
    for (int k = 0; k < kEnd; ++k) {
      std::vector<cn::RtcwEntityState>& all = t.now.entities;
      all = {soldier(3, k), soldier(5, k)};
      if (k >= kFired && k < kThrown)
        all.push_back(rocket(90, float(k - kFired) / float(kThrown - kFired), 10));
      if (k >= kGibbed - 9 && k < kGibbed)
        all.push_back(rocket(91, float(k - kGibbed + 9) / 9, 230));
      for (size_t i = 0; i < std::size(kTold); ++i) {
        const Told& d = kTold[i];
        if (k < d.at || k > d.at + 5) continue;  // an event's entity is sent for a while
        cn::RtcwEntityState told;
        told.number = 200 + int(i);
        told.type = kAtAPlace + gc::rtcw_mp_event(kDied);
        told.other_entity = d.victim;
        told.other_entity2 = d.killer;
        told.event_parm = gc::kRtcwDeathRocketSplash;
        all.push_back(told);
      }
      t.tick();
    }
    cl::rtcw_demo_end(t.file);
    return t.file;
  }();
  return bytes;
}

}  // namespace

TEST(her_air_gib_is_shown_from_before_the_shot_that_threw_him_and_the_match_goes_on) {
  replay_watch::Watched w(match_bytes(), -1);
  CHECK(w.to_replay());
  if (!w.on()) return;
  CHECK_MSG(of_kind(w.moment(), "air-kill") && w.moment().subject == 0, w.moment().text);
  CHECK_MSG(w.moment().text.starts_with("air gib: Bo, thrown up"), w.moment().text);
  const double left = w.p.replays.view.back_to_s, fired = kFired * 0.05;
  CHECK_MSG(std::fabs(w.moment().from_s - (fired - ge::shooter::kStoryLeadS)) < 0.15,
            "opens at " + std::to_string(w.moment().from_s));
  CHECK(w.t.timeline.t < fired && left > kGibbed * 0.05);
  while (w.on() && !w.ended) w.step();
  CHECK_MSG(std::fabs(w.t.timeline.t - left) < 0.11,
            "left at " + std::to_string(left) + ", back at " + std::to_string(w.t.timeline.t));
  CHECK(w.to_replay() && of_kind(w.moment(), "streak"));
  while (w.on() && !w.ended) w.step();
  CHECK(!w.to_replay());  // the last kill is Bo's
  CHECK(w.t.demo.state.frags[0] == 5 && w.t.demo.state.frags[3] == -1);  // Carl is on his side
}

TEST(a_death_and_a_missile_are_told_by_what_they_are_also_with_another_games_weapons) {
  const auto word = [](int32_t cause, const gc::RtcwWorn* worn = nullptr) {
    return std::string_view(cl::rtcw_moment_word(cause, worn));
  };
  CHECK(word(gc::kRtcwDeathRocketSplash) == "rl" && word(gc::kRtcwDeathGrenadeSplash) == "gl");
  CHECK(word(gc::kRtcwDeathMp40) == "gun" && word(gc::kRtcwDeathDynamiteSplash) == "gun");
  CHECK(word(gc::kRtcwMpDeathFalling) == "world" && word(gc::kRtcwDeathUnknown) == "world");
  cn::RtcwEntityState e = rocket(90, 0, 0);
  CHECK(cl::rtcw_moment_shot(e, nullptr) == Launch::rocket);
  e.type = 0;  // burst
  CHECK(cl::rtcw_moment_shot(e, nullptr) == Launch::none);
  for (const char* id : {"q1", "q2", "q3"}) {
    const gc::RtcwWorn* worn = gc::rtcw_worn(id, gc::RtcwRelease::kMulti);
    if (worn == nullptr) continue;  // a build without that game
    CHECK_MSG(word(gc::rtcw_mp_weapon(gc::kRtcwMpWeaponPanzerfaust).death, worn) == "rl", id);
    e.type = 3;
    e.damage_flags = gc::kRtcwWornMissile;
    CHECK(cl::rtcw_moment_shot(e, worn) == Launch::rocket);
    const bool slug = word(gc::rtcw_mp_weapon(gc::kRtcwMpWeaponMauser).death, worn) == "rg";
    CHECK_MSG(slug == (std::string_view(id) != "q1"), id);
  }
}
