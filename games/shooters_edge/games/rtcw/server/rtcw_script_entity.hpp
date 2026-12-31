// RETURN TO CASTLE WOLFENSTEIN'S ENTITY SCRIPT COMMANDS: each action of a level script's entity
// block read once, as the level starts, into a command with its words decoded and its names
// found among the spawned entities; and the parts of the commands a frame works out alone.
//
// Reading (`rtcw_entity_command_read`). An action's words are decoded by the command's own rules
// (numbers by the kit's number rules; the option words in any case) and every name it reaches is
// found now. A command that names something the map lacks, or misses a word the game needs,
// reads false with a fault that says so: the shipped campaign holds a dozen such commands in
// branches its maps never take, so a level still loads with them, and such a command fails only
// if it comes up (the game's frame says what that does). The names:
// - `gotomarker <target> <speed> [accel|deccel] [turntotarget] [wait]`: a target by its
//   `targetname` (any case);
// - `trigger <name> <event>`: a cast by its `ainame` (exact, `player` the player) or else a
//   scripted entity by its `scriptName` (any case);
// - `alertentity <targetname>`: the whole of the action's text is the name;
// - `attachtotag <name> <tag>`: a `targetname`, else a `scriptName`;
// - `faceangles <pitch> <yaw> <roll> <ms|gototime> [accel|deccel]`, `playanim <first> <last>
//   [looping <ms|forever|untilreachmarker>] [rate <fps>]`, `missionsuccess <objective>
//   [nodisplay]`, `missionfailed [seconds] [cause]`, `playsound <sound> [looping]`, `mu_start`,
//   `mu_play`, `mu_stop`, `mu_fade`, `mu_queue`, `startcam`, `print`, `sethealth`: their words.
// The team game's own commands (`wm_*`) are read as words only.
//
// A frame's parts:
// - `rtcw_entity_anim`: the frame a `playanim` shows `ms` into its run, whether the frame blends
//   on, and whether the command is over. A run with no option word past its frames shows one
//   frame and is over at once; `looping` runs for its length (`forever`: the command is over at
//   once and the frames keep turning; `untilreachmarker`: while a move lasts); otherwise it runs
//   from the first frame to the last at 20 a second, showing them at its rate (20 when unset).
// - `rtcw_entity_turn`: the angles' path a `faceangles` (or a `gotomarker` that turns to its
//   target) starts: each angle the short way round, a steady turn over the time, or with `accel`
//   / `deccel` twice that rate at its start, falling or rising to nothing.
//
// ge:summary Return to Castle Wolfenstein's entity script commands: actions decoded, names
// ge:summary found among the spawned entities at load, the anim frames and the turn's start
// ge:keywords rtcw level-script entity-script gotomarker faceangles playanim trigger alertentity
// ge:keywords attachtotag missionsuccess rtcw_entity_command rtcw_entity_anim rtcw_entity_turn
// ge:skill shooter classic
// ge:test tests/rtcw_script_entity_test.cpp
#pragma once

#include <cstdint>
#include <string>

#include "shooters_edge/games/rtcw/defs/rtcw_state.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_script.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_spawn.hpp"

namespace shooters_edge::server {

// What a command's option words switched on.
inline constexpr uint16_t kRtcwCommandAccel = 0x001;
inline constexpr uint16_t kRtcwCommandDeccel = 0x002;
inline constexpr uint16_t kRtcwCommandWait = 0x004;
inline constexpr uint16_t kRtcwCommandTurn =
    0x008;  // gotomarker: turn to the target's angles on the way
inline constexpr uint16_t kRtcwCommandLooping =
    0x010;  // playanim looping / playsound on the looping channel
inline constexpr uint16_t kRtcwCommandForever = 0x020;      // playanim looping forever
inline constexpr uint16_t kRtcwCommandUntilMarker = 0x040;  // playanim looping while a move lasts
inline constexpr uint16_t kRtcwCommandMoveTime = 0x080;     // faceangles over the last move's time
inline constexpr uint16_t kRtcwCommandNoDisplay =
    0x100;  // missionsuccess without the note on the screen
inline constexpr uint16_t kRtcwCommandOptions = 0x200;  // playanim had words past its two frames

// Whom a `trigger` reaches.
enum class RtcwTriggerTarget : uint8_t { kNone, kCast, kEntity };

struct RtcwEntityCommand {
  uint8_t op = 0;       // RtcwEntityAction
  int32_t target = -1;  // the entity named, as an index into the level's entities; -1 none
  RtcwTriggerTarget reaches = RtcwTriggerTarget::kNone;
  uint16_t flags = 0;    // the kRtcwCommand bits
  std::string name;      // the sound, music, camera, tag, event or text the command carries
  float speed = 0.0f;    // gotomarker: units a second; mu_fade: the volume
  float angles[3] = {};  // faceangles
  int32_t ms = 0;        // a time: faceangles' length, playanim's loop, mu_* fades, the failure's
  int32_t first = 0;     // playanim's frames; missionsuccess's objective; missionfailed's cause
  int32_t last = 0;
  int32_t rate = 20;   // playanim: frames a second
  int32_t health = 0;  // sethealth
};

// Reads `action` into `out`, its names found in `level`. False with `fault` (the action and what
// it lacks or names wrongly) when the game would stop on it; `out` then holds what was read.
bool rtcw_entity_command_read(const RtcwScriptAction& action, const RtcwSpLevel& level,
                              RtcwEntityCommand& out, std::string& fault);

// The index of the first spawned entity whose `targetname` is `name` (any case), or -1.
int32_t rtcw_entity_by_target_name(const RtcwSpLevel& level, std::string_view name);
// The index of the first spawned cast called `name` (exactly), or -1.
int32_t rtcw_entity_cast(const RtcwSpLevel& level, std::string_view name);
// The index of the first scripted entity whose `scriptName` is `name` (any case), or -1.
int32_t rtcw_entity_by_script_name(const RtcwSpLevel& level, std::string_view name);

struct RtcwEntityAnim {
  int32_t frame = 0;
  bool animate = false;  // the client blends toward the next frame
  bool over = false;     // the command is done; the script goes on
};

// A `playanim` command `ms` into its run (from the frame it started); `moving` while the
// entity's move lasts.
RtcwEntityAnim rtcw_entity_anim(const RtcwEntityCommand& c, int32_t ms, bool moving);

// The angles' path that turns `from` to `to` over `ms` from `time` (`accel` / `deccel` from a
// command's flags); a still path when `ms` is 0.
ge::classic::RtcwTrajectory rtcw_entity_turn(const float from[3], const float to[3], int32_t ms,
                                             int32_t time, uint16_t flags);

}  // namespace shooters_edge::server
