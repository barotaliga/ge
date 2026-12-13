// THE PLAYER'S OWN SHOTS LEAVE THE GUN HE MOVED: with the held weapon moved (`r_viewmodel_x/y/z`,
// view/hand.hpp's `gun_shift_units`), what he sees of his own missiles (the model and its trail,
// a rocket's, a grenade's, a nail's, a bolt's) starts at the moved muzzle and joins the shot's true
// path a little way out. Presentation only: the server's shot, its path, its hits and what every
// other player and a recording see are untouched; at the default place (0 0 0) nothing moves.
//
// - WHOSE: a missile is the player's own when it is first seen within `kOwnShotNearU` of his eye
//   and not behind it (a rocket leaves 8 to 24 units ahead, a grenade from his origin): the
//   protocols do not say who threw a missile, and anything that close and that fresh is his.
// - HOW FAR: the shift kept from the frame it was first seen (in the world: the player turning
//   after the shot does not swing it) is drawn whole at the eye and fades smoothly to nothing
//   `kOwnShotFadeU` out along its way (its distance from the eye when first seen, then the way it
//   flew), so the trail comes out of the drawn barrel and curves onto the true line within a
//   quarter of a second of a rocket's flight.
// - A LINE (a rail, a bolt held from the gun): its start moves by the shift whole
//   (`own_line_shift`, kept from the frame the line first showed).
// - Forgotten when not seen for a frame (`own_shots_end`); a missile's number reused far from where
//   it was is a new missile.
//
// Map units (z up). No GPU, no allocation once warm.
//
// ge:summary The player's own shots drawn from the moved held weapon's muzzle,
// ge:summary fading to the true path
// ge:keywords own-shots own-missiles r_viewmodel_x r_viewmodel_y r_viewmodel_z gun-offset
// ge:keywords muzzle-follow trail-start shots-follow-gun viewmodel-offset nudge
// ge:skill render shooter
// ge:test tests/shooters_edge_own_shots_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "shooter/vec.hpp"

namespace shooters_edge::client {

inline constexpr float kOwnShotNearU = 128;  // first seen this near the eye: the player's own
inline constexpr float kOwnShotBehindU = 8;  // ... and no farther behind his eye than this
inline constexpr float kOwnShotFadeU = 256;  // the shift gone this far out along its way
inline constexpr float kOwnShotJumpU =
    300;  // a number seen this far from its last place: a new one

struct OwnShots {
  struct Shot {
    int32_t key = 0;
    bool own = false, seen = false;
    ge::shooter::Vec3f first{}, last{}, shift{};
    float start = 0;  // its distance from the eye when first seen
  };
  std::vector<Shot> shots, lines;
  ge::shooter::Vec3f shift{}, eye{}, forward{};  // this frame's
  bool on = false;                               // the gun is moved this frame
};

// A frame begins: the gun's shift (map units along the world; zero: none), the eye and the way it
// looks (unit). With no shift every shot is forgotten and none is moved.
void own_shots_begin(OwnShots& o, const ge::shooter::Vec3f& shift, const ge::shooter::Vec3f& eye,
                     const ge::shooter::Vec3f& forward);
// Where to draw the missile `key` (its entity number) seen at `at` this frame: `at` moved by its
// share of the shift if it is the player's own. Its first sight this frame decides whose it is;
// asked again in the same frame it answers the same.
ge::shooter::Vec3f own_shot_at(OwnShots& o, int32_t key, const ge::shooter::Vec3f& at);
// The share of a shift drawn `d` units out along a shot's way: 1 at 0, smoothly to 0 at
// kOwnShotFadeU.
float own_shot_share(float d);
// The shift of the start of the player's own line `key` (a rail's, a bolt's): the gun's shift as
// it was the frame the line first showed.
ge::shooter::Vec3f own_line_shift(OwnShots& o, int32_t key);
// The frame ends: what was not seen this frame is forgotten.
void own_shots_end(OwnShots& o);

}  // namespace shooters_edge::client
