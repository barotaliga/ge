// THE CHEST FLASHLIGHT (`r_flashlight`): a lamp worn on the right of the player's chest, one for
// every game. It is stepped from the eye drawn and the clock alone, so a map played here, a server
// joined, a recording and a followed player all carry it with nothing to wire.
//
// - WHERE IT HANGS: a hand under the eye and to its right, turned with the way he faces and never
//   with how far he looks up. So its beam falls beside the crosshair, and what stands in it throws
//   a shadow he can see. Its beam crosses the line of sight a room away (`kMeetM`).
// - HOW IT TURNS: after the look, on a damped spring (`inertia`, 0 stiff), never further behind
//   than `kMostBehind`.
// - HOW IT MOVES (`movement`, 0 still): side to side once in two steps and down with each, a dip as
//   he lands, a slow breath as he stands. It is laid on after the spring, so a soft lamp sways as
//   far as a stiff one.
// - THE DARK: how bright the picture before him is without the lamp: what the walls there SHOW, so
//   a brown wall in some light is dark and a white one is not. One look at a time, `kAskEveryS`
//   apart, over a round of `kLooks` ways; the middle one of the round counts. Under
//   `kFlashlightDark` for a moment it comes on, over `kFlashlightLit` for longer it goes out. The
//   room between the two, and the waits, keep it from flickering at a doorway.
//
// ge:summary The chest flashlight's motion and its sense of the dark: r_flashlight
// ge:keywords flashlight r_flashlight torch chest-lamp beam dark darkness hysteresis inertia sway
// ge:keywords r_flashlight_inertia r_flashlight_movement step_flashlight flashlight_dark
// ge:skill shooter render
// ge:test tests/shooters_edge_flashlight_test.cpp
#pragma once

#include "camera/follow.hpp"

namespace shooters_edge::client {

// How bright a picture is dark, and how bright one is lit again (a white wall in full light: 1).
inline constexpr double kFlashlightDark = 0.06, kFlashlightLit = 0.1;

struct FlashlightSet {
  int mode = 0;         // 0 off, 1 on by itself in the dark, 2 always on
  double inertia = 1;   // r_flashlight_inertia
  double movement = 1;  // r_flashlight_movement
};

// What it is told each frame, engine metres and radians (heading 0 = +z, pitch up positive).
struct FlashlightIn {
  double eye[3] = {0, 0, 0};
  double heading = 0, pitch = 0;
  double t = 0;
  bool worn = false;  // the eye is a living player's
};

// Its beam this frame; `level` 0 (out) to 1.
struct FlashlightBeam {
  double pos[3] = {0, 0, 0};
  double dir[3] = {0, 0, 1};
  double level = 0;
};

struct Flashlight {
  bool known = false;  // false: nothing to follow from (the first frame, a teleport)
  double t = 0;
  double eye[3] = {0, 0, 0};
  ge::camera::Follower heading, pitch;
  ge::camera::Follower dip;   // the landing's
  ge::camera::Spring stride;  // how far into its stride's swing he is, 0..1
  double climb = 0;           // m/s, eased
  double fell = 0;            // the fastest he has fallen since he last stood, m/s
  double phase = 0;           // of two steps, rad
  bool on = false;
  double wait = 0;  // how long the light has said otherwise, s
  double level = 0;
  double asked_t = -1;  // when the light was last asked for
  static constexpr int kLooks = 9;
  double seen[kLooks] = {};  // how bright each look's wall showed, whites
  int looked = 0;            // looks taken, all told
};

// Whether the light round him is to be asked for now (mode 1): then `flashlight_dark` takes it.
bool flashlight_asks(const Flashlight& f, const FlashlightSet& set, const FlashlightIn& in);
// Where the next of its looks goes: into the view he has, a different part of it each time.
void flashlight_look(const Flashlight& f, const FlashlightIn& in, double dir[3]);
// How bright what that look met shows by the map's own light, in whites. The dark is what a whole
// round of looks says together: a torch in the picture does not make it light.
void flashlight_dark(Flashlight& f, double light, double t);

FlashlightBeam step_flashlight(Flashlight& f, const FlashlightSet& set, const FlashlightIn& in);

}  // namespace shooters_edge::client
