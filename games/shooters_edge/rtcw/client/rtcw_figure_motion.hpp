// HOW A RETURN TO CASTLE WOLFENSTEIN CHARACTER MOVES FROM FRAME TO FRAME: the clips its legs and
// torso play, how fast, and how its parts turn against each other, kept for each character
// between frames and given as the pose its figure is drawn in (defs/rtcw_figure_pose.hpp).
//
//   client::RtcwFigureMotion& m = motions[figure.entity];
//   classic::RtcwFigurePose pose;
//   client::step_rtcw_motion(m, told, look, now_ms, draw, &pose);   // `draw`: the face's dice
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
// ge:keywords swing yaw pitch clip-speed animation client
// ge:skill assets
// ge:test tests/rtcw_figure_motion_test.cpp
#pragma once

#include <cstdint>
#include <functional>

#include "gen3/figure.hpp"
#include "shooters_edge/rtcw/client/rtcw_scene.hpp"
#include "shooters_edge/rtcw/defs/rtcw_figure_head.hpp"
#include "shooters_edge/rtcw/defs/rtcw_figure_pose.hpp"

namespace shooters_edge::client {

struct RtcwFigureMotion {
  float turn_rate = 0.1f;  // of legs, torso and head: degrees a ms at 20 degrees off
  int32_t shuts_ms = 100;  // how long its eyes stay shut in a blink
  int32_t seen_ms = -1;    // the last frame it was stepped on; -1: never
  ge::gen3::PartClock legs, torso;
  ge::gen3::Swing legs_yaw, torso_yaw, torso_pitch;
  ge::classic::RtcwHeadClock head;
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
void step_rtcw_motion(RtcwFigureMotion& m, const RtcwSceneFigure& told,
                      const ge::classic::RtcwFigure& look, int32_t now_ms,
                      const std::function<int32_t()>& draw, ge::classic::RtcwFigurePose* pose);

}  // namespace shooters_edge::client
