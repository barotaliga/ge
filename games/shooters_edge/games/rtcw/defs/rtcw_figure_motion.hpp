// HOW A RETURN TO CASTLE WOLFENSTEIN CHARACTER MOVES FROM FRAME TO FRAME: the clips its legs and
// torso play, how fast, and how its parts turn against each other, kept for each character
// between frames and given as the pose its figure is drawn in (defs/rtcw_figure_pose.hpp).
//
//   classic::RtcwFigureMotion& m = motions[told.entity];
//   classic::RtcwFigurePose pose;
//   classic::step_rtcw_motion(m, told, look, now_ms, draw, &pose);  // `draw`: the face's dice
//   classic::pose_rtcw_figure(look, pose, &meshes);
//
// - **Clips.** The game's number for what a part plays carries a bit that flips to start the same
//   clip again. A clip made for moving is played as fast as the body moves, from a quarter of its
//   rate up to 1.1 times it for a run and 1.6 for a crawl. Legs and torso that play one clip play
//   it in step.
// - **Turns.** Standing idle, the torso lets the view turn 30 degrees before it follows and the
//   legs 50; moving or shooting, all of it follows at once. Legs point where they walk, the torso
//   a third of the way there unless it shoots. The torso takes three quarters of the view's
//   pitch, no faster than a swing, and the head looks where the view does.
// - **The dead** lie as they fell: every part at the view's heading.
// - **What it goes by** is what every client is told of the body (`rtcw_figure_told` reads it out
// of
//   the body's entity state), so a server that steps the same finds the same pose.
// - A character first seen, or not seen for a second, takes its places at once.
//
// - **Feet.** Legs that turn under a body play the clip its animation script gives a turn to that
//   side, when it gives one for what the body does (most only standing idle).
// - **Pain.** A player who is hurt flinches: the torso rolls 20 degrees and is back in 200 ms, to
//   the other side each time, at most twice a second. A character's pain is a clip of the game's.
// - **Fire.** The flames on one alight rise, and trail behind it as it moves, a little late.
//
// Not here: a head that looks round.
//
// ge:summary A Return to Castle Wolfenstein character's clips and turns kept from frame to frame
// ge:keywords rtcw return-to-castle-wolfenstein figure motion step_rtcw_motion legs torso head
// ge:keywords swing yaw pitch clip-speed animation rtcw_figure_told
// ge:skill assets
// ge:test tests/rtcw_figure_motion_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"

#include <cstdint>
#include <functional>

#include "gen3/figure.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_figure_head.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_figure_pose.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_state.hpp"

namespace ge::classic {

// A body as every client is told of it.
struct RtcwFigureTold {
  int32_t entity = 0;
  float origin[3] = {}, angles[3] = {};
  float heading = 0;  // the legs' turn off the view, degrees
  int32_t legs_anim = 0, torso_anim = 0;
  int32_t weapon = 0, flags = 0;
  int32_t character = 0;        // a cast's (rtcw_cast_table.hpp), 0 a player's
  int32_t mood = 0, moves = 0;  // RtcwAnimState; RtcwMovetype, 0 not told
  // The events told of it so far, a byte's worth, and which of the last four were its shots, its
  // gun overheating or its pain (bit n: the ring's place n).
  int32_t events = 0;
  uint8_t shots = 0, overheats = 0, pains = 0;
  float alight = 0;  // flames all over it, 0 none .. 1
  bool dead = false;
};

// What `s` tells of the body, which is at `origin` turned to `angles`; `wire`: its events are
// numbered as a multiplayer server sends them. `alight` is the caller's.
RtcwFigureTold rtcw_figure_told(const RtcwEntityState& s, const float (&origin)[3],
                                const float (&angles)[3], bool wire);

struct RtcwFigureMotion {
  float turn_rate = 0.1f;  // of legs, torso and head: degrees a ms at 20 degrees off
  int32_t shuts_ms = 100;  // how long its eyes stay shut in a blink
  int32_t seen_ms = -1;    // the last frame it was stepped on; -1: never
  gen3::PartClock legs, torso;
  gen3::Swing legs_yaw, torso_yaw, torso_pitch;
  RtcwHeadClock head;
  float at[3] = {};           // where it stood then
  float speed = 0;            // units a second over the ground
  float rise[3] = {0, 0, 1};  // the way flames on it lean
  int32_t events = 0;         // those told then
  int32_t shot_ms = -1;       // its gun's last shot; -1: none seen
  int32_t hot_ms = -1;        // when its gun last overheated, the same
  int32_t hurt_ms = -1;       // when it last flinched, the same
  bool hurt_left = false;
  int32_t legs_way = 0;  // the way its legs are turning: 1 left, -1 right, 0 they are not
};

// The motion stepped to `now_ms`, and the figure's pose then in `pose` (its weapon and armour are
// the caller's).
void step_rtcw_motion(RtcwFigureMotion& m, const RtcwFigureTold& told, const RtcwFigure& look,
                      int32_t now_ms, const std::function<int32_t()>& draw, RtcwFigurePose* pose);

// What a client keeps of one entity so that a death nobody saw is not played: the picture's alone,
// for the server steps and saves the motion above.
struct RtcwLaid {
  int32_t seen_ms = -1;  // the last frame it was asked about; -1: never
  int32_t clip = -1;     // the clip of a death over before it was met; -1: none
};

// `told` as the picture shows it: dead when met anew (a jump in a recording, a corner turned), it
// lies on its clip's last frame, till it is up again or plays another clip.
void lay_rtcw_met_dead(RtcwLaid& laid, int32_t now_ms, RtcwFigureTold& told);

}  // namespace ge::classic
