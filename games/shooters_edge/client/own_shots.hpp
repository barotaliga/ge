// THE PLAYER'S OWN SHOTS LEAVE THE GUN HE HOLDS: what he sees of his own missiles (the model and
// its trail, a rocket's, a grenade's, a nail's, a bolt's) starts at the held weapon's muzzle and
// joins the shot's true path a little way out. Every game starts its shots from a point near the
// eye (a little ahead, a little below), so drawn where they are they would come out of the middle
// of the picture, out of thin air under the crosshair, while the weapon is drawn lower or to the
// side. Presentation only: the server's shot, its path, its hits and what every other player and a
// recording see are untouched.
//
// - THE MODERN LOOK (`own_shots_toward`, vid_classic 0): each of his shots starts at the muzzle the
//   hand drew the frame before (`own_shots_muzzle`: the barrel's tip in the world, through the
//   gun's own lens, the player's r_viewmodel_x/y/z and the kick and sway included), unless the
//   player turned it off (`r_viewmodel_shots 0`: drawn where the game has them). Its shift is
//   the way from where it was first seen to that muzzle, square to the view (its place along the
//   way is the game's), and no more than `kOwnShotMuzzleU`.
// - THE CLASSIC LOOK (`own_shots_begin`, vid_classic 1, r_quality 0): drawn where the game has
//   them, as the games first drew them, unless the player moved the gun (`r_viewmodel_x/y/z`,
//   view/hand.hpp's `gun_shift_units`): then by the gun's shift; at the default place (0 0 0)
//   nothing moves.
//
// - WHOSE: a missile is the player's own when it is first seen within `kOwnShotNearU` of his eye
//   and not behind it (a rocket leaves 8 to 24 units ahead, a grenade from his origin): the
//   protocols do not say who threw a missile, and anything that close and that fresh is his.
// - A GUN OF TWO BARRELS that fires them in turn (Quake's nailgun, whose nails leave 4 units to
//   either side) hands on both tips (`own_shots_barrels`), and a shot starts at the tip on the side
//   it flies on: the barrel last drawn firing is often the other one, and its shot would cross the
//   picture's middle and the shot before it. The side is read off how far across its way the shot
//   stands from the eye, against the shot before it (they are 8 units apart, and a strafing
//   player's eye is off by the same for both), else by itself; one down the middle starts at the
//   barrel that fired.
// - HOW FAR: the shift kept from the frame it was first seen (in the world: the player turning
//   after the shot does not swing it) is drawn whole at the eye and fades smoothly to nothing
//   `kOwnShotFadeU` out along its way (its distance from the eye when first seen, then the way it
//   flew), so the trail comes out of the drawn barrel and curves onto the true line within a
//   quarter of a second of a rocket's flight.
// - A LINE (a rail, a bolt held from the gun): its start moves by the shift whole
//   (`own_line_shift`, kept from the frame the line first showed: to the muzzle in the modern
//   look).
// - A HELD BEAM's chain of models (the classic bolt, `own_held_root`): from the muzzle itself in
// the
//   modern look, moved by the gun's shift in the classic; worked out afresh every frame, so it
//   stays on the gun as the player turns.
// - Forgotten when not seen for a frame (`own_shots_end`); a missile's number reused far from where
//   it was is a new missile.
//
// Map units (z up). No GPU, no allocation once warm.
//
// ge:summary The player's own shots drawn from the moved held weapon's muzzle,
// ge:summary fading to the true path
// ge:keywords own-shots own-missiles r_viewmodel_x r_viewmodel_y r_viewmodel_z gun-offset
// ge:keywords muzzle-follow trail-start shots-follow-gun viewmodel-offset nudge shots-from-weapon
// ge:keywords nailgun two-barrels crossing-nails own_shots_barrels
// ge:keywords projectile-origin missiles-from-muzzle out-of-thin-air view-height r_viewmodel_shots
// ge:skill render shooter
// ge:test tests/shooters_edge_own_shots_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "shooter/vec.hpp"

namespace shooters_edge::client {

inline constexpr float kOwnShotNearU = 128;  // first seen this near the eye: the player's own
inline constexpr float kOwnShotBehindU = 8;  // ... and no farther behind his eye than this
inline constexpr float kOwnShotFadeU = 256;  // the shift gone this far out along its way
inline constexpr float kOwnShotJumpU =
    300;  // a number seen this far from its last place: a new one
inline constexpr float kOwnShotMuzzleU = 48;  // a shot farther than this off the muzzle: not his

inline constexpr float kOwnShotSideU = 2;     // a shot this far across its way has a side
inline constexpr float kOwnShotTurnU = 4;     // ... and one this far from the last shot's the other
inline constexpr int kOwnShotTurnFrames = 40;  // the last shot is compared with for this long

struct OwnShots {
  struct Shot {
    int32_t key = 0;
    bool own = false, seen = false;
    ge::shooter::Vec3f first{}, last{}, shift{};
    float start = 0;  // its distance from the eye when first seen
  };
  std::vector<Shot> shots, lines;
  ge::shooter::Vec3f shift{}, eye{}, forward{};  // this frame's
  bool on = false;                               // his shots are moved this frame
  // The modern look's: this frame's shots start at `muzzle` (map units), the muzzle the hand drew
  // the frame before (`has_muzzle`: a weapon was drawn).
  bool to_muzzle = false, has_muzzle = false;
  ge::shooter::Vec3f muzzle{};
  // The two barrels' tips of a gun that fires them in turn (`pair`), and how far across its way his
  // last shot stood from the eye, with the frames since.
  bool pair = false;
  std::array<ge::shooter::Vec3f, 2> tips{};
  float across = 0;
  int since = kOwnShotTurnFrames;
};

// A frame begins: the gun's shift (map units along the world; zero: none), the eye and the way it
// looks (unit). With no shift every shot is forgotten and none is moved.
void own_shots_begin(OwnShots& o, const ge::shooter::Vec3f& shift, const ge::shooter::Vec3f& eye,
                     const ge::shooter::Vec3f& forward);
// A frame of the modern look begins: his shots start at the muzzle the hand last drew
// (`own_shots_muzzle`); none drawn, none is moved.
void own_shots_toward(OwnShots& o, const ge::shooter::Vec3f& eye,
                      const ge::shooter::Vec3f& forward);
// The held weapon's muzzle as the hand drew it this display frame (`at_m`: the world's metres, y
// up, as view/hand.hpp's HandFrame::muzzle_at), or none (`drawn` false: no weapon in the picture),
// for the next frame's shots.
void own_shots_muzzle(OwnShots& o, bool drawn, const double at_m[3]);
// The same in map units (z up).
void own_shots_muzzle(OwnShots& o, bool drawn, const ge::shooter::Vec3f& muzzle);
// The same gun's two tips (the world's metres), when it fires them in turn; null: it has the one
// muzzle. Called after `own_shots_muzzle`.
void own_shots_barrels(OwnShots& o, const double (*tips_m)[3]);
// Where to draw the missile `key` (its entity number) seen at `at` this frame: `at` moved by its
// share of the shift if it is the player's own. Its first sight this frame decides whose it is;
// asked again in the same frame it answers the same. `yaw`: the way it flies over the ground
// (degrees), for the side it flies on of a gun of two barrels; null: the way the eye looks.
ge::shooter::Vec3f own_shot_at(OwnShots& o, int32_t key, const ge::shooter::Vec3f& at,
                               const float* yaw = nullptr);
// The share of a shift drawn `d` units out along a shot's way: 1 at 0, smoothly to 0 at
// kOwnShotFadeU.
float own_shot_share(float d);
// The shift of the start of the player's own line `key` (a rail's, a bolt's) starting at `from`:
// as it was the frame the line first showed (the gun's shift, or to the muzzle).
ge::shooter::Vec3f own_line_shift(OwnShots& o, int32_t key, const ge::shooter::Vec3f& from);
// Where the player's own held beam starts this frame, `root` where the game has it.
ge::shooter::Vec3f own_held_root(const OwnShots& o, const ge::shooter::Vec3f& root);
// The frame ends: what was not seen this frame is forgotten.
void own_shots_end(OwnShots& o);

}  // namespace shooters_edge::client
