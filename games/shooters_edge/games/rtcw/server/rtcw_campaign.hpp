// A SINGLE PLAYER MISSION'S END: the tally a level keeps (objectives, secrets, treasure, time,
// attempts) and how a level is left (on to the next map, to the credits, or back to the last save
// after a failure), one delay after the script asks.
//
// - **The tally.** A level needs as many objectives as its script's `objectivesneeded` says;
//   `objectivemet n` (and its old spelling `missionsuccess n`) marks objective n, once. Its
//   secrets are the `foundsecret` actions in the scripts the spawned entities and casts read; its
//   treasure the treasure items spawned. The player's time on the map ages only in steps longer
//   than a second (a shorter gap waits for the next), and not while the level is being left.
// - **The stats line** the menus read: `s=,hours,minutes,seconds,objectives,needed,secrets,
//   total,treasure,total,attempts`. Only the first eight objectives count. Past an hour the
//   minutes are those of the hour. The level can be left once the objectives met reach the need.
// - **Marking an objective** holds the script while the player is dead; marked again, it is done
//   quietly. A word after the number must be `nodisplay` (no notice on the screen).
// - **`changelevel <map> [exit ms] [persistent] [silent]`**: the map is the first word, the exit
//   time the second when it is a number other than 0 (else 8000 ms); `persistent` carries the
//   player's things over, `silent` keeps the success music off. The map `gamefinished` goes to the
//   credits. With the player dead, or the level already being left, it does nothing; with an
//   objective missing it says so and stays. Otherwise the screen fades from 250 ms on over
//   750 ms plus the exit time, the sound over 1000 ms plus it, and the level is left 1000 ms plus
//   the exit time later.
// - **`missionfailed [seconds] [means]`** (6 s and means 0 unless given; a negative means is 0):
//   the failure music, the failure notice of that means, a fade from 250 ms on over the seconds,
//   the sound over them, and the last save is loaded 1000 ms plus the seconds later.
// - **The player's death**: once he has lain 1.7 s, the screen fades from 2 s on over 4, the sound
//   over 6 s, and the last save is loaded 6 s later.
// - **Leaving**, once the delay has passed: the next map starts (with cheats as a cheats map), the
//   credits start, or the level restarts from the save. After a level has loaded, the leaving mark
//   clears 1100 ms on.
//
// ge:summary Return to Castle Wolfenstein's mission end:
// ge:summary objectives, secrets, treasure, stats, changelevel, mission failed, leaving
// ge:keywords rtcw campaign mission objectives objectivesneeded objectivemet missionsuccess
// ge:keywords foundsecret treasure mission-stats changelevel gamefinished persistent
// ge:keywords missionfailed reload next-map endgame play-time attempts
// ge:skill shooter
// ge:test tests/rtcw_campaign_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/server/rtcw_spawn.hpp"

#include <cstdint>
#include <string>
#include <string_view>

namespace shooters_edge::server {

// How the level is being left (the marks are the game's own numbers, saved with it).
enum class RtcwLeaving : uint8_t {
  kNone = 0,
  kSave = 0x01,
  kNextMap = 0x02,  // the next map has been asked for
  kWaiting = 0x04,  // the next map after the delay
  kFailed = 0x08,   // the last save after the delay
  kCredits = 0x10   // the credits after the delay
};

inline constexpr int kRtcwMostObjectives = 8;  // counted in the stats line

struct RtcwMission {
  int32_t needed = 0;  // objectives the level needs
  uint32_t met = 0;    // objective n is bit n - 1
  int32_t secrets = 0, secrets_found = 0;
  int32_t treasure = 0, treasure_found = 0;
  int32_t attempts = 0;  // saves loaded on this map
  int32_t play_ms = 0;   // the player's time on the map
  int32_t aged_at = 0;   // the level time the play time last grew
  RtcwLeaving leaving = RtcwLeaving::kNone;
  int32_t leave_at = 0;   // level time the leaving happens (0: none pending)
  int32_t settle_at = 0;  // level time the leaving mark clears after a load (0: none)
  std::string next_map;
};

// The level's secrets and treasure counted off its spawned entities and the script blocks they
// and the casts read (each block's `foundsecret` actions).
void rtcw_mission_count(RtcwMission& m, const RtcwSpLevel& level, int32_t block_secrets);

// The play time aged to `time` (as above).
void rtcw_mission_age(RtcwMission& m, int32_t time);

// The stats line, and whether the level can be left.
std::string rtcw_mission_stats(const RtcwMission& m, bool& can_leave);

// `objectivemet` / `missionsuccess`: done (true) or hold the script (false). `notice` is set when
// the screen should show the objective; `fault` names a bad word.
bool rtcw_mission_objective(RtcwMission& m, std::string_view params, bool player_alive,
                            bool& notice, std::string& fault);

struct RtcwChangeLevel {
  std::string map;
  int32_t exit_ms = 8000;
  bool persistent = false, silent = false, credits = false;
};
RtcwChangeLevel rtcw_change_level_read(std::string_view params);

enum class RtcwLeave : uint8_t { kIgnored, kObjectivesMissing, kLeaving };

// What a fade and the sound do as the level is left or failed.
struct RtcwFade {
  int32_t start = 0, length = 0;  // the screen fades out from `start` over `length` (ms)
  int32_t sound_ms = 0;           // the sound fades out over this
  bool music = false;             // the success or failure music plays
  int32_t means = 0;              // the failure notice's number (failure only)
};

RtcwLeave rtcw_mission_change_level(RtcwMission& m, const RtcwChangeLevel& c, bool player_alive,
                                    int32_t time, RtcwFade& fade);
// `missionfailed`: the fade and notice; the last save loads after the delay.
RtcwFade rtcw_mission_failed(RtcwMission& m, std::string_view params, int32_t time);

enum class RtcwLeaveNow : uint8_t { kNothing, kNextMap, kCredits, kRestart };
// What happens this frame (the leaving mark moves on; a load's mark clears).
RtcwLeaveNow rtcw_mission_tick(RtcwMission& m, int32_t time);
// The player fell and has lain long enough: the last save loads after the fade.
RtcwFade rtcw_mission_fallen(RtcwMission& m, int32_t time);
// A level entered at `time`, started or loaded: it counts as being left until 1100 ms later.
void rtcw_mission_entered(RtcwMission& m, int32_t time);

}  // namespace shooters_edge::server
