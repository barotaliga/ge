// QUAKE II'S OWN HIT KICK AND LANDING DIP READ OFF ITS VIEW. In Quake II the server works out the
// view's motion and sends one sum a frame (games/q2/defs/q2_view.hpp): the shot's kick, the blow's,
// the fall's, the run's tilt and the bob. The jolt (client/view/view_jolt.hpp, v_jolt) takes the
// place of the blow's and the fall's, on any server and in any recording, so this finds those two
// in the sum:
//
// - A BLOW: the frame flashes the player hurt and the angles jump. The jump is the blow's kick: its
//   roll by how far the source stood to his side, its pitch by how far it stood ahead, so it gives
//   the way the blow went as well. It fades evenly over 0.5 s.
// - A HARD LANDING: the feet meet the floor fast enough (a severity of 15, from about 390 units a
//   second) and the view jumps nose down; the eye drops 0.4 of it. It fades over 0.3 s.
//
// `step_q2_own_kick` is given each frame's view as sent and says what of it those two are (`kick`,
// `eye`: taken off when the jolt is on), and the blow or the landing the frame told, once.
// A shot fired in the very frame of a blow is taken for a part of it: a degree or two.
//
// ge:summary Quake II's hit kick and landing dip told apart in the view its server sends
// ge:keywords q2 kick-angles hit-kick damage-kick fall-kick landing-dip v_jolt view-jolt
// ge:keywords step_q2_own_kick q2-own-kick blow direction from-the-stream
// ge:skill classic shooter camera
// ge:test tests/shooters_edge_q2_own_kick_test.cpp
#pragma once

#include <memory>

#include "shooter/vec.hpp"
#include "shooters_edge/client/view/head_knocks.hpp"

namespace shooters_edge::client {

// A frame's view as the server sent it.
struct Q2SentView {
  double time = 0;                 // the frame's, s
  ge::shooter::Vec3f kick;         // the kick angles: pitch, yaw, roll, degrees
  ge::shooter::Vec3f view_angles;  // where he looks, degrees
  ge::shooter::Vec3f velocity;     // units/s
  bool on_ground = true;
  bool hurt = false;  // the frame flashes him hurt (health or armour)
  bool alive = true;  // his own eyes: living, no intermission, not another's
  int stock = 0;      // health and armour together
};

struct Q2OwnKick {
  bool known = false;  // `was` is a frame of this life
  Q2SentView was;
  ge::shooter::Vec3f rest;  // the last frame's angles less these two
  float pitch = 0, roll = 0;
  double blow_t = -1;  // the blow's frame
  float fall = 0;
  double fall_t = -1;
};

// What of a frame's view is the blow's and the fall's.
struct Q2OwnShare {
  ge::shooter::Vec3f kick;  // degrees
  float eye = 0;            // units, below 0
};

// The next frame. The blow or the landing it tells goes to `knocks`.
Q2OwnShare step_q2_own_kick(Q2OwnKick& k, const Q2SentView& now, HeadKnocks& knocks);

// The one kept in `slot` (Listen::own_kick, Demo::q2_own_kick), made on first use; a slot shared
// with a copy of its holder gets its own.
Q2OwnKick& q2_own_kick_in(std::shared_ptr<void>& slot);

}  // namespace shooters_edge::client
