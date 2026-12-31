// QUAKE III ARENA'S WEAPON IN THE VIEWER'S OWN HANDS: where the weapon the eye looks along is
// held and which frame of its hands it stands on, as numbers alone; the drawing is
// games/q3/client/q3_things.hpp's.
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
// - **A hard landing** dips the view, and the weapon a quarter as far again (`q3_land_dip`,
//   `kQ3HeldLandShare`): the fall's dip (8, 16 or 24 units down by how far it fell) is reached
//   evenly over 150 ms, then given back evenly over the next 300.
// - **A step up** run ahead of the server glides the eye up to the new floor over 200 ms (32 units
//   at most behind), and **a crouch** or standing up glides it to the new height over 100 ms
//   (`q3_glide_left`, `q3_step_rise`).
// - **The flash at the muzzle** (`q3_flash_shown`, for any figure's weapon, not the viewer's
//   alone): the lightning gun, the gauntlet and the grapple show it for as long as they fire;
//   every other weapon for the fiftieth of a second after a shot left it.
//
// A sine is taken in double and rounded to float.
//
// ge:summary Quake III Arena's first-person weapon as numbers: the hands' frame, the sway, the drop
// ge:keywords q3 held-weapon first-person view-weapon hands hand-frame sway bob drift fov-drop
// ge:keywords q3_hands_frame q3_held_sway q3_held_drop q3_flash_shown muzzle-flash
// ge:keywords q3_land_dip landing-dip land-change fall-dip q3_glide_left q3_step_rise
// ge:keywords step-glide duck-glide
// ge:skill classic shooter
// ge:test tests/classic_q3_held_test.cpp
#pragma once

#include "shooters_edge/games/q3/defs/q3_built.hpp"

#include <array>
#include <cstdint>

#include "shooters_edge/classic/stride_view.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_figure.hpp"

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
  return stride_gun_sway(floor_speed, bob_cycle, now_ms);
}

// How far below the eye a field of view of `fov` degrees across puts the weapon, units (0 or
// less).
inline float q3_held_drop(float fov) { return fov > 90.0f ? -0.2f * (fov - 90.0f) : 0.0f; }

// How far a landing `since_ms` ago moves the eye up (units: `dip` is the fall's, below 0),
// and how much of that the weapon adds on its own.
inline constexpr int32_t kQ3LandSinkMs = 150, kQ3LandRiseMs = 300;
inline constexpr float kQ3HeldLandShare = 0.25f;
inline float q3_land_dip(float dip, int32_t since_ms) {
  if (since_ms <= 0 || since_ms >= kQ3LandSinkMs + kQ3LandRiseMs) return 0.0f;
  if (since_ms < kQ3LandSinkMs) return dip * float(since_ms) / float(kQ3LandSinkMs);
  return dip * (1.0f - float(since_ms - kQ3LandSinkMs) / float(kQ3LandRiseMs));
}
// The dip of each fall event (`kQ3EvFallShort`, medium, far), units; 0 for any other event.
inline float q3_fall_dip(int32_t event) {
  if (event == kQ3EvFallShort) return -8.0f;
  if (event == kQ3EvFallMedium) return -16.0f;
  return event == kQ3EvFallFar ? -24.0f : 0.0f;
}

// What is left `since_ms` after it began of an eye's glide of `change` units over `span_ms`: all
// of it at once, none from `span_ms` on, evenly between.
inline float q3_glide_left(float change, int32_t since_ms, int32_t span_ms) {
  if (since_ms < 0 || since_ms >= span_ms) return 0.0f;
  return change * float(span_ms - since_ms) / float(span_ms);
}
// A step up run ahead glides the eye up over `kQ3StepGlideMs`: the step's rise (4 to 16 units by
// its event, 0 for any other) joins what is left of the last one, `kQ3StepMost` at most.
inline constexpr int32_t kQ3StepGlideMs = 200;
inline constexpr float kQ3StepMost = 32;
inline float q3_step_rise(int32_t event) {
  if (event < kQ3EvStep4 || event > kQ3EvStep16) return 0.0f;
  return 4.0f * float(event - kQ3EvStep4 + 1);
}
// A crouch or a rise to standing glides the eye to its new height over `kQ3DuckGlideMs`.
inline constexpr int32_t kQ3DuckGlideMs = 100;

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
