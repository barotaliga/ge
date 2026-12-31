// A SINGLE PLAYER CHARACTER'S HANDS: how what a character wants this frame (the bot library's
// hands: a move, a view, a weapon and action bits) becomes the command its client slot runs, the
// same command a player's client sends.
//
// - **Turning** (`rtcw_cast_turn_view`): the view turns towards the angles it wants, each axis by
//   at most its turn rate times the frame's time. The rate is the character's yaw speed, doubled in
//   combat; each axis turns at 0.7 of its distance a second when calm, twice it in combat but never
//   slower than the yaw speed. While its view is held (a script's or an animation's lock) it does
//   not turn at all. Pitch is kept within -180..180.
// - **Its pace** (`rtcw_cast_pace`): the pace scale is kept between a quarter and 1.2 (a crouch
//   never slows it, a walk never lets it pass walking speed); its speed is that scale of its
//   running speed, held so it never moves faster than a player at that speed; at or under walking
//   speed (or just over, by a shuffle of 50) it walks.
// - **The command** (`rtcw_cast_command`): the view's angles less the slot's delta angles; the
//   weapon, none for a one-handed weapon while relaxed or querying; crouching on the ground for a
//   character able to; zoom, gesture and reload; firing only once its trigger may go, it faces
//   within 20 degrees of where it wants (or its view is held), and a skilled hand on a pistol lets
//   go between shots. Paused or held by its script, that is all; with its view held, likewise
//   until it faces within 10 degrees. Otherwise its move: it moves only when fighting an enemy
//   (unless it walks forward only) or facing within 60 degrees of where it wants, along its view
//   (its pitch only when the move climbs), scaled from the bot library's 400 to the command's 127;
//   the move keys at 127, or 70 walking (back and sideways only off the ground for one that walks
//   forward only, and never back); a crouch or a down key -127 wherever it stands, then a jump
//   (delayed or not) or an up key 127 over it; walking presses the walk button.
//
// ge:summary Return to Castle Wolfenstein's character hands: view turning, pace, and the command
// ge:keywords rtcw cast hands usercmd view-turn yaw-speed walking-speed running-speed command
// ge:keywords input-to-user-command
// ge:skill shooter
// ge:test tests/rtcw_cast_hands_test.cpp
#pragma once

#include <cstdint>

#include "gen3/bot_hands.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_cast_table.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_state.hpp"

namespace shooters_edge::server {

struct RtcwTurnOf {
  float yaw_speed = 0;  // degrees a second
  bool combat = false;
  float think_s = 0;  // the frame's time; 9999 turns without a cap
  bool held = false;  // its view is held this frame
};

// Turns `view` (degrees) towards `ideal`.
void rtcw_cast_turn_view(ge::shooter::Vec3f& view, ge::shooter::Vec3f ideal, const RtcwTurnOf& of);

struct RtcwPace {
  float scale = 1;    // in: the pace it was set; out: kept in range
  bool walk = false;  // in: told to walk; out: walks
  float speed = 0;    // out: the move's speed on the bot library's 400 scale
};

// The pace of a move of `bot_speed`, for running and walking speeds `run` and `walk_speed`.
void rtcw_cast_pace(RtcwPace& pace, float bot_speed, bool crouching, float run, float walk_speed);

struct RtcwHandsOf {
  int32_t now = 0;  // ms
  ge::shooter::Vec3f view, ideal;
  int32_t delta_angles[3] = {};
  ge::classic::RtcwCastState state = ge::classic::RtcwCastState::kRelaxed;
  bool can_crouch = false;  // its character's attack crouch is not nothing
  bool on_ground = false;
  bool zooming = false, reload = false;
  bool walk = false;          // walks
  bool walk_forward = false;  // moves only forward
  bool view_held = false;     // a lock holds its view: it moves only once facing
  bool lock_turned = false;   // its view is locked turned: it may fire however it faces
  bool has_enemy = false;
  int32_t trigger_free_at = 0;  // ms: it may not fire before
  int32_t pause_until = 0, hold_move_until = 0;
  bool pistol_skilled_hold = false;  // a skilled hand on a pistol holds fire this shot
};

ge::classic::RtcwCommand rtcw_cast_command(const ge::gen3::BotHands& h, const RtcwHandsOf& of);

}  // namespace shooters_edge::server
