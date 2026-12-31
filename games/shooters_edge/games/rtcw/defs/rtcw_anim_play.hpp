// RETURN TO CASTLE WOLFENSTEIN'S ANIMATION PLAYED: a body's legs and torso clips and their
// timers, moved on by its script (rtcw_anim_script.hpp) for its movement, an event or a change of
// alert state. The game runs this on the server for every player and cast; the client shows the
// clips the body state carries.
//
//   classic::RtcwAnimBody body;
//   classic::rtcw_play_move(script, table, client, state, movetype, false, &now, &body);
//   classic::RtcwAnimPlayed hit = classic::rtcw_play_event(script, table, kRtcwEventPain, pick,
//                                                          false, true, now, &body);
//
// - **A clip a part**: `legs` and `torso` hold a clip's index and a toggle bit that flips every
//   time a clip starts, so the same clip played again reads as new. A part's timer counts down
//   in the caller's step; under 50 ms the part takes a new clip.
// - **Playing a clip** on legs, torso or both: a part takes it when its timer is under 50 ms or,
//   forced, when (single player) the new clip's priority is at least the playing one's
//   (multiplayer: forced always takes it). A part that would continue the clip it plays keeps it;
//   with the timer set and a looping clip its timer is set again. A set timer is the duration
//   (the command's, else the clip's: single player the clip's own, multiplayer 50 ms more) and,
//   single player, 150 ms of padding. The answer is the duration when the legs took the clip, else
//   -1 (a clip played on the torso alone answers -1).
// - **Running a command**: each of its two parts plays its clip for the command's duration plus
//   50 ms, the second part with the first part's duration as well; the answer is that duration
//   when a part that holds the legs took its clip, else -1. The command's sound is the caller's to
//   play.
// - **Movement**: no clip for a dead body (multiplayer: unless the movetype is `fallen`); the move
//   item for the state, falling to lower states; the movetype is kept as the body's movetype
//   condition; the command is the item's by the client's number (each character keeps its own);
//   played with no timer and no force. Answers 1 when the legs took a clip, 0 when not, -1 when no
//   item holds.
// - **Events and changes of state** pick a command by the caller's draw (the game's random number),
//   set the timers, and answer the duration or -1; an event other than death plays nothing on a
//   dead body.
//
// ge:summary Return to Castle Wolfenstein's animation played on a body: clips, timers, commands
// ge:keywords rtcw animation play-anim legs torso toggle-bit timer priority force continue
// ge:keywords animation-command movetype event state-change duration dead fallen
// ge:skill classic morph
// ge:test tests/rtcw_anim_play_test.cpp
#pragma once

#include <cstdint>

#include "shooters_edge/games/rtcw/defs/rtcw_anim_script.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_anim_table.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"

namespace ge::classic {

// The bit a part's clip flips each time a clip starts (the clip index is the bits below it).
inline constexpr uint16_t kRtcwAnimToggle = 1u << 9;

// What a body plays now.
struct RtcwAnimBody {
  uint16_t legs = 0;   // clip | kRtcwAnimToggle
  uint16_t torso = 0;  // clip | kRtcwAnimToggle
  int32_t legs_ms = 0;
  int32_t torso_ms = 0;
  bool dead = false;
};

// A command run, and the answer it gave.
struct RtcwAnimPlayed {
  int32_t ms = -1;                           // the duration, or -1
  const RtcwAnimCommand* command = nullptr;  // the command run (its sound to play), or none
};

// Plays `clip` on `part` (an RtcwBodyPart; -1 plays nothing); `force_ms` 0 takes the clip's own
// duration.
int32_t rtcw_play_clip(const RtcwAnimTable& table, RtcwRelease release, int clip, int8_t part,
                       int32_t force_ms, bool set_timer, bool is_continue, bool force,
                       RtcwAnimBody* body);

// Runs one command.
int32_t rtcw_run_command(const RtcwAnimTable& table, RtcwRelease release,
                         const RtcwAnimCommand& command, bool set_timer, bool is_continue,
                         bool force, RtcwAnimBody* body);

// The movement clips for `movetype` in alert `state`; keeps the movetype in `now`.
int32_t rtcw_play_move(const RtcwAnimScript& script, const RtcwAnimTable& table, int client,
                       int state, int movetype, bool is_continue, RtcwAnimNow* now,
                       RtcwAnimBody* body);

// The clips for `event`; `draw` picks among the item's commands.
RtcwAnimPlayed rtcw_play_event(const RtcwAnimScript& script, const RtcwAnimTable& table, int event,
                               uint32_t draw, bool is_continue, bool force, const RtcwAnimNow& now,
                               RtcwAnimBody* body);

// The clips for a change of alert state; `draw` picks among the item's commands.
RtcwAnimPlayed rtcw_play_state_change(const RtcwAnimScript& script, const RtcwAnimTable& table,
                                      int old_state, int new_state, uint32_t draw,
                                      const RtcwAnimNow& now, RtcwAnimBody* body);

}  // namespace ge::classic
