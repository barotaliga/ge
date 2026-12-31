// THE RULES' OWN VIEW AS THE PLAYER TURNS IT: rules that send the view's field of view and kick
// (PlayerState::rules_view) are drawn by present.cpp under two settings a game module binds in
// its own layer (`cl_adjustfov` and `cl_kickangles` for Quake II, games/q2/client/q2_view.hpp).
// Their defaults here are every other game's: the field of view sent kept across a 4:3 screen, the
// kick on the view.
//
// ge:summary The rules' own view as the player turns it: the field of view's screen and the kick
// ge:keywords rules-view field-of-view fov-y adjust-fov kick-angles rules_fov_y present
// ge:skill shooter camera
// ge:test tests/shooters_edge_q2_view_test.cpp
#pragma once

namespace shooters_edge::client {

struct RulesView {
  int adjust_fov = 1;       // 1: the angle across a 4:3 view's height kept; 0: across the screen
  bool kick_angles = true;  // the rules' kick on the view
};

// The vertical angle (rad) of an angle across of `fov_deg`: at 4:3 (`adjust`) or at `aspect`.
double rules_fov_y(double fov_deg, bool adjust, double aspect);

}  // namespace shooters_edge::client
