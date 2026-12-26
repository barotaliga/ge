// WHAT A FIGHT DOES TO YOUR VIEW (v_jolt): a blast nearby shakes it, less the further off it is; a
// blow tips your head away from where it came from; a hard landing dips your eyes. The motion is
// the engine's (camera/jolt.hpp), the same in every game; this is how a game's news reaches it:
//
// - BLASTS come from the effects: every explosion the frame's effects take (world_fx.cpp) is felt
//   by its kind (`blast_on`: a rocket's and a grenade's within 12 m, a great one's within 25 m, an
//   energy bolt's burst not at all), whichever game's it is.
// - BLOWS AND LANDINGS are told by the game that knows of them, in a `HeadKnocks` list
//   (head_knocks.hpp; a map played here: Listen::knocks; a recording or a game joined:
//   DemoState::knocks). The view reads those it has not seen and keeps count, so nobody has to
//   clear it. Quake's blows, and the landings of a player whose move the view already follows
//   (present.cpp, demo_eyes.cpp), need no telling.
// - ONE ViewJolt a view, stepped once a frame on the pose the game's own view left
//   (`jolt_view`), before the body and the held weapon are placed by it.
// - THE GAME'S OWN HIT KICK AND LANDING DIP are left out while the jolt is on, or the two pull
//   against each other: whoever draws or sends them asks `view_jolt_strength()` (v_jolt times
//   v_motion as the view's settings last stood; 0 in classic mode, so everything is the game's
//   own). A player whose kick settings are both 0 (v_kickpitch, v_kickroll) feels no blows
//   (`ViewJolt::blows`).
//
// ge:summary v_jolt: a game's blasts, blows and hard landings handed to the jolt on its view
// ge:keywords v_jolt view-jolt jolt_view HeadKnocks HeadKnock knock_blow knock_landing blast_on
// ge:keywords view_jolt_strength screen-shake explosion-shake damage-kick landing-dip hit-feel
// ge:skill camera shooter
// ge:test tests/shooters_edge_view_jolt_test.cpp
#pragma once

#include <cstdint>

#include "camera/jolt.hpp"
#include "camera/pose.hpp"
#include "shooter/brush_hull.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/client/head_knocks.hpp"

namespace shooters_edge::client {

struct ViewJolt {
  ge::camera::JoltRow row;
  ge::camera::JoltState state = ge::camera::make_jolt(1);
  double scale = 0;    // v_jolt times v_motion (0: nothing is moved)
  bool blows = true;   // false: the player turned the kick of a blow off
  int64_t knocks = 0;  // of the game's HeadKnocks, seen
  bool still = true;   // nobody to move at the last look
};

// Whether the jolt moves the view (the game's own hit kick and landing dip stand aside).
inline bool jolting(const ViewJolt& j) { return j.scale > 0; }

// A blast at `at` (world metres).
void blast_on(ViewJolt& j, ge::core::Vec3 at, BlastFeel feel);
// A blow along `way` (map axes), points, for a view turned to `yaw` (engine radians).
void blow_on(ViewJolt& j, ge::shooter::Vec3f way, double points, double yaw);
// The knocks not seen yet.
void knocks_on(ViewJolt& j, const HeadKnocks& k, double yaw);
// Those told so far are never shown (a cut, a new map).
void skip_knocks(ViewJolt& j, const HeadKnocks& k);
// Moves `pose` by the jolt, `dt` s on. `alive`: the eyes are a living player's own; else (dead, an
// intermission) all is still and nothing is moved. `cut`: the eye was put elsewhere at once.
void jolt_view(ViewJolt& j, bool alive, bool cut, double dt, ge::camera::Pose& pose);

// Whether a blow from `from` (map units) came from a place: harm by the world itself (a fall,
// slime, drowning) is told as from the middle of the map, and has no side to tip the head to.
bool blow_has_place(ge::shooter::Vec3f from, const ge::shooter::BrushModel* world);

// The strength of the jolt on the player's own view now, for a game's code that has no view at
// hand: v_jolt times v_motion as last applied, 0 in classic mode and before any view is set up.
double view_jolt_strength();
void set_view_jolt_strength(double strength);

}  // namespace shooters_edge::client
