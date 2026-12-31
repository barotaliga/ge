// RETURN TO CASTLE WOLFENSTEIN'S SCRIPTED MOVES: what a level script's `gotomarker` does to the
// entity it runs on, as pure functions of where the entity and its target stand and the clock.
// The game's frame calls them and keeps the result on the entity (rtcw_script_run.hpp runs the
// command, rtcw_script_entity.hpp reads it).
//
// - **The start** (`rtcw_goto_start`): a straight path from where the entity is to its target.
//   A brush mover (`script_mover`, the movers) takes `distance * 1000 / speed` ms (whole ms,
//   at least 1; no speed means 100) with the steady rate that covers the way in that time; any
//   other entity moves at `speed` along the unit way for `1000 * (distance / speed)` ms. With
//   `accel` or `deccel` a mover's time is that of half the speed (`1000 * distance / (speed / 2)`)
//   and the path speeds up from nothing or slows down to nothing. With `turntotarget` the angles
//   turn the short way round to the target's angles over the same time.
// - **Waiting**: without `wait` the command is done at once and the move goes on beside the
//   script; its time is then rounded up to the next 50 ms (the server's frame) with the rate
//   slowed to match, unless the rounding would double it. A second `gotomarker` holds until the
//   first move has arrived. With `wait` the command holds until the move arrives.
// - **Arriving** (`rtcw_goto_arrive`): once the path's time has run out, the entity rests where
//   the path ends now and its angles where their path ends; until then the frame only reads where
//   the paths are.
//
// ge:summary Return to Castle Wolfenstein's scripted moves: a gotomarker's paths and arrival
// ge:keywords rtcw level-script gotomarker turntotarget script-mover mover-path accel deccel
// ge:keywords rtcw_goto_start rtcw_goto_arrive rtcw_path_at rtcw_path_rate_at
// ge:skill shooter classic
// ge:test tests/rtcw_script_mover_test.cpp
#pragma once

#include <cstdint>

#include "gen3/path.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_state.hpp"

namespace shooters_edge::server {

// The path in the kit's terms (the back-and-forth stop has no rule: it rests at its base).
ge::gen3::Path rtcw_kit_path(const ge::classic::RtcwTrajectory& path);
// Where a path is at `ms` (the kit's path rules, under single player gravity).
void rtcw_path_at(const ge::classic::RtcwTrajectory& path, int32_t ms, float out[3]);
// How fast it moves then, units a second.
ge::shooter::Vec3f rtcw_path_rate_at(const ge::classic::RtcwTrajectory& path, int32_t ms);

// What starting a `gotomarker` gives the entity.
struct RtcwGoto {
  ge::classic::RtcwTrajectory pos;   // its place's path
  ge::classic::RtcwTrajectory apos;  // its angles' path (only with `turns`)
  bool turns = false;                // `turntotarget`: apos is set
  bool beside = false;               // no `wait`: done at once, the move goes on beside the script
};

// The input of a start: the entity, its target and the command's words.
struct RtcwGotoFrom {
  const float* origin = nullptr;         // the entity's place now
  const float* angles = nullptr;         // its angles now
  const float* target_origin = nullptr;  // the target's place
  const float* target_angles = nullptr;  // the target's angles
  float speed = 0;
  uint16_t flags = 0;  // kRtcwCommand* from the command (accel, deccel, wait, turn)
  bool mover = false;  // a brush mover (its own rules for the time)
};

RtcwGoto rtcw_goto_start(const RtcwGotoFrom& from, int32_t now);

// The frame's check on a move under way: true once it has arrived, the paths then set to rest
// at their ends (`origin`, `angles` written). Before that, `origin` and `angles` are where the
// paths are now and false.
bool rtcw_goto_arrive(ge::classic::RtcwTrajectory& pos, ge::classic::RtcwTrajectory& apos,
                      int32_t now, float origin[3], float angles[3]);

}  // namespace shooters_edge::server
