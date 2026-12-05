// QUAKE III ARENA'S WEAPON IN THE VIEWER'S OWN HANDS: where the weapon the eye looks along is
// held and which frame of its hands it stands on, as numbers alone; the drawing is
// q3/client/q3_things.hpp's.
//
// - **The hands** are a model of tags beside each weapon (`<weapon>_hand`). They have no clips
//   of their own: they follow the figure's torso. A torso frame in the first nine of the clip
//   that lowers a weapon is the hands' frame 6 onwards; one in the first six of either attack
//   clip is the hands' frame 1 onwards; any other is frame 0, at rest (`q3_hands_frame`).
// - **The sway** (`q3_held_sway`): the weapon is turned from the view's angles by the stride
//   (roll by five thousandths of the speed along the floor times the stride's swing, yaw by a
//   hundredth, each the other way on every second step; pitch by five thousandths, always
//   down) and by a slow drift that never rests (a hundredth of the speed plus 40, times the
//   sine of the clock in seconds, on all three angles).
// - **A wide view** lowers the weapon: a fifth of a unit for each degree of the field of view
//   past 90 (`q3_held_drop`).
// - **A hard landing** dips the view, and the weapon a quarter as far again: the classic
//   module's shape (shooters_edge/classic/land_dip.hpp) set to 150 ms down and 300 back
//   (`kQ3LandDip`), the fall's depth 8, 16 or 24 units by how far it fell (`q3_fall_dip`).
// - **The flash at the muzzle** (`q3_flash_shown`, for any figure's weapon, not the viewer's
//   alone): the lightning gun, the gauntlet and the grapple show it for as long as they fire;
//   every other weapon for the fiftieth of a second after a shot left it.
//
// A sine is taken in double and rounded to float.
//
// ge:summary Quake III Arena's first-person weapon as numbers: the hands' frame, the sway, the drop
// ge:keywords q3 held-weapon first-person view-weapon hands hand-frame sway bob drift fov-drop
// ge:keywords q3_hands_frame q3_held_sway q3_held_drop q3_flash_shown muzzle-flash
// ge:keywords q3_fall_dip landing-dip land-change fall-dip
// ge:skill classic shooter
// ge:test tests/classic_q3_held_test.cpp
#pragma once

#include <array>
#include <cstdint>

#include "core/libm/libm.hpp"
#include "shooters_edge/classic/land_dip.hpp"
#include "shooters_edge/q3/defs/q3_defs.hpp"
#include "shooters_edge/q3/defs/q3_figure.hpp"

namespace ge::classic {

inline constexpr int32_t kQ3HandsLowering = 6;  // the hands' first frame of a weapon put away
inline constexpr int32_t kQ3HandsFiring = 1;    // and of a shot

// The hands' frame for the torso's `torso_frame` under `table`.
inline int32_t q3_hands_frame(const Q3AnimTable& table, int32_t torso_frame) {
  struct Follows {
    int32_t clip, frames, hands;
  };
  constexpr Follows kFollows[] = {{kQ3TorsoDrop, 9, kQ3HandsLowering},
                                  {kQ3TorsoAttack, 6, kQ3HandsFiring},
                                  {kQ3TorsoAttack2, 6, kQ3HandsFiring}};
  for (const Follows& f : kFollows) {
    const int32_t into = torso_frame - table.clips[size_t(f.clip)].first;
    if (into >= 0 && into < f.frames) return f.hands + into;
  }
  return 0;
}

// What the stride and the drift turn the weapon by, added to the view's pitch, yaw and roll
// (degrees). `floor_speed` is the player's speed along the floor, `bob_cycle` the state's
// stride counter (its low seven bits the place in a step, the eighth which foot), `now_ms`
// the frame's clock.
inline std::array<float, 3> q3_held_sway(float floor_speed, int32_t bob_cycle, int32_t now_ms) {
  constexpr double kHalfTurn = 3.14159265358979323846;
  const double into_step = double(bob_cycle & 127) / 127.0 * kHalfTurn;
  double swing = ge::core::libm::sin(into_step);
  if (swing < 0) swing = -swing;
  const float stride = floor_speed * float(swing);
  const float side = (bob_cycle & 128) != 0 ? -stride : stride;
  const float drift =
      (floor_speed + 40.0f) * float(ge::core::libm::sin(double(now_ms) * 0.001)) * 0.01f;
  return {stride * 0.005f + drift, side * 0.01f + drift, side * 0.005f + drift};
}

// How far below the eye a field of view of `fov` degrees across puts the weapon, units (0 or
// less).
inline float q3_held_drop(float fov) { return fov > 90.0f ? -0.2f * (fov - 90.0f) : 0.0f; }

// A hard landing's dip: down over 150 ms, back over 300, the weapon a quarter further.
inline constexpr LandDip kQ3LandDip{150, 300, 0.25f};
// The dip of each fall event (`kQ3EvFallShort`, medium, far), units; 0 for any other event.
inline float q3_fall_dip(int32_t event) {
  if (event == kQ3EvFallShort) return -8.0f;
  if (event == kQ3EvFallMedium) return -16.0f;
  return event == kQ3EvFallFar ? -24.0f : 0.0f;
}

// Whether `weapon` shows its flash: `firing` is the figure's firing flag, `fired_ms` the time
// since a shot left the weapon (below 0: none known).
inline constexpr int32_t kQ3FlashMs = 20;
inline bool q3_flash_shown(int32_t weapon, bool firing, int32_t fired_ms) {
  if (weapon == kQ3LightningGun || weapon == kQ3Gauntlet || weapon == kQ3GrapplingHook) {
    return firing;
  }
  return fired_ms >= 0 && fired_ms <= kQ3FlashMs;
}

}  // namespace ge::classic
