// Tests: Return to Castle Wolfenstein's mission end
// (games/shooters_edge/games/rtcw/server/rtcw_campaign.hpp). Objectives marked once and held while
// the player is dead; the stats line; changelevel's words, its refusals and its delays; a failure's
// fade and reload; leaving on the frame after the delay; the mark cleared after a load; play time
// aged in steps past a second.
//
// ge:summary Tests of Return to Castle Wolfenstein's mission tally and level end
// ge:keywords rtcw campaign mission-stats changelevel missionfailed objectives
// ge:skill shooter testing
#include <cstdint>
#include <string>

#include "check.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign.hpp"

namespace {

namespace sv = shooters_edge::server;

}  // namespace

// One player's evening of objectives, step by step: what each call answers and leaves behind.
struct ObjectiveStep {
  const char* words;
  uint32_t met_after;
  bool alive;
  bool taken;
  bool shown;
  bool refused;
};

constexpr ObjectiveStep kObjectiveSteps[] = {
    {"2", 0U, false, false, false, false},          // held while the player is dead
    {"2", 2U, true, true, true, false},             // marked, and the notice shows
    {"2", 2U, true, true, false, false},            // already met: no second notice
    {"1 nodisplay", 3U, true, true, false, false},  // marked without a notice
    {"3 loudly", 7U, true, true, false, true},      // an unknown word is a fault
};

TEST(rtcw_campaign_objectives_are_marked_once_and_wait_for_a_living_player) {
  sv::RtcwMission mission;
  for (const ObjectiveStep& step : kObjectiveSteps) {
    bool shown = false;
    std::string fault;
    const bool taken = sv::rtcw_mission_objective(mission, step.words, step.alive, shown, fault);
    CHECK(taken == step.taken);
    if (step.refused) {
      CHECK(!fault.empty());
      continue;
    }
    CHECK(mission.met == step.met_after);
    CHECK(shown == step.shown);
    CHECK(fault.empty());
  }
}

TEST(rtcw_campaign_stats_line_counts_eight_objectives_and_the_hour) {
  sv::RtcwMission m;
  m.needed = 2;
  m.met = 0x101;  // objectives 1 and 9: only the first eight count
  m.secrets = 3;
  m.secrets_found = 1;
  m.treasure = 12;
  m.treasure_found = 5;
  m.attempts = 2;
  m.play_ms = 3600000 + 125000;  // an hour, two minutes, five seconds
  bool can_leave = true;
  CHECK(sv::rtcw_mission_stats(m, can_leave) == "s=,1,2,5,1,2,1,3,5,12,3");
  CHECK(!can_leave);
  m.met |= 2U;
  sv::rtcw_mission_stats(m, can_leave);
  CHECK(can_leave);
}

TEST(rtcw_campaign_change_level_reads_its_words) {
  const sv::RtcwChangeLevel a = sv::rtcw_change_level_read("village1 3000 persistent silent");
  CHECK(a.map == "village1" && a.exit_ms == 3000 && a.persistent && a.silent && !a.credits);
  const sv::RtcwChangeLevel b = sv::rtcw_change_level_read("crypt1 persistent");
  CHECK(b.map == "crypt1" && b.exit_ms == 8000 && b.persistent && !b.silent);
  CHECK(sv::rtcw_change_level_read("gamefinished").credits);
}

TEST(rtcw_campaign_change_level_waits_for_objectives_then_leaves_after_the_delay) {
  sv::RtcwMission m;
  m.needed = 1;
  sv::RtcwFade fade;
  const sv::RtcwChangeLevel c = sv::rtcw_change_level_read("tram 2000");
  CHECK(sv::rtcw_mission_change_level(m, c, true, 5000, fade) == sv::RtcwLeave::kObjectivesMissing);
  m.met = 1;
  CHECK(sv::rtcw_mission_change_level(m, c, false, 5000, fade) == sv::RtcwLeave::kIgnored);
  CHECK(sv::rtcw_mission_change_level(m, c, true, 5000, fade) == sv::RtcwLeave::kLeaving);
  CHECK(fade.start == 5250 && fade.length == 2750 && fade.sound_ms == 3000 && fade.music);
  CHECK(m.leave_at == 8000 && m.next_map == "tram");
  CHECK(sv::rtcw_mission_change_level(m, c, true, 5050, fade) == sv::RtcwLeave::kIgnored);
  CHECK(sv::rtcw_mission_tick(m, 8000) == sv::RtcwLeaveNow::kNothing);  // strictly after
  CHECK(sv::rtcw_mission_tick(m, 8050) == sv::RtcwLeaveNow::kNextMap);
  CHECK(m.leaving == sv::RtcwLeaving::kNextMap && m.leave_at == 0);
  // the next level loads with the mark still set; it clears 1100 ms after
  sv::rtcw_mission_entered(m, 300);
  CHECK(sv::rtcw_mission_tick(m, 1400) == sv::RtcwLeaveNow::kNothing);
  CHECK(m.leaving == sv::RtcwLeaving::kSave);
  sv::rtcw_mission_tick(m, 1450);
  CHECK(m.leaving == sv::RtcwLeaving::kNone);
}

TEST(rtcw_campaign_credits_need_no_objectives) {
  sv::RtcwMission m;
  m.needed = 3;
  sv::RtcwFade fade;
  CHECK(sv::rtcw_mission_change_level(m, sv::rtcw_change_level_read("gamefinished"), true, 0,
                                      fade) == sv::RtcwLeave::kLeaving);
  CHECK(!fade.music && m.next_map.empty());
  CHECK(sv::rtcw_mission_tick(m, 9050) == sv::RtcwLeaveNow::kCredits);
}

TEST(rtcw_campaign_failure_fades_and_restarts) {
  sv::RtcwMission m;
  const sv::RtcwFade f = sv::rtcw_mission_failed(m, "3 -2", 1000);
  CHECK(f.start == 1250 && f.length == 3000 && f.sound_ms == 3000 && f.means == 0);
  CHECK(m.leave_at == 5000);
  CHECK(sv::rtcw_mission_tick(m, 5050) == sv::RtcwLeaveNow::kRestart);
  const sv::RtcwFade g = sv::rtcw_mission_failed(m, "", 0);
  CHECK(g.length == 6000 && m.leave_at == 7000);
}

TEST(rtcw_campaign_play_time_ages_in_steps_past_a_second) {
  sv::RtcwMission m;
  sv::rtcw_mission_age(m, 900);
  CHECK(m.play_ms == 0);
  sv::rtcw_mission_age(m, 1600);
  CHECK(m.play_ms == 1600 && m.aged_at == 1600);
  m.leaving = sv::RtcwLeaving::kFailed;
  sv::rtcw_mission_age(m, 5000);
  CHECK(m.play_ms == 1600);  // not while leaving
}
