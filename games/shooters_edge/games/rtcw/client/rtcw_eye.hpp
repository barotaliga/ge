// THE PLAYER'S EYE IN RETURN TO CASTLE WOLFENSTEIN: where the view stands and which way it looks
// each frame, once everything that moves it is counted.
//
//   RtcwEye eye;                                        // once a level
//   rtcw_eye_land(eye, RtcwFall::kSoft, ps.origin, now_ms);   // as the events come
//   rtcw_eye_step(eye, 8, now_ms);
//   rtcw_eye_shot(eye, ps.weapon, ps.origin, rng, now_ms, single);
//   const RtcwEyeView view = rtcw_eye_view(eye, feel, {.ps = &ps, .now_ms = now_ms}, rng);
//   rtcw_held_place(ps.weapon, view.weapon);            // the held weapon follows it
//
// In the order they count:
// - **A shot's kick** turns the view at once and a spring brings it back, slowly; never past 10
//   degrees. A blast near by does the same, harder the nearer.
// - **A blow** tips and rolls the view away from where it came from, for half a second, and leaves
//   blood on the eye there (`rtcw_eye_blood`); a fall's only tips it.
// - **The stride and the run** (classic/stride_view.hpp).
// - **Crouching, steps up and landings** move the eye over a tenth, a fifth and nearly half a
// second.
// - **A scope's drift** comes from the zoom (rtcw_zoom.hpp), then **the lean**: the eye goes that
// far
//   to the side and rolls half as much.
// - **A gun that holds the view** (a mounted one) turns it its own way and keeps the eye behind it.
// - **A shake**: of up to four at once the strongest counts, weaker with distance and time.
// - **A match's shake**, told by the server when a shell lands: one at a time, the newest; a harder
//   one lasts longer, and it swings less and less until it ends.
//
// With v_jolt on (`RtcwEyeNow::jolted`) the shared jolt tips the head at a blow and dips it at a
// landing (client/view/view_jolt.hpp), so this eye leaves both out; the blood, the red and the held
// weapon's own dip stay.
//
// Dead, the view lies on its side and looks at who did it; with the level over it stands still.
//
// ge:summary Return to Castle Wolfenstein's first-person view: kick, blow, stride, landing, shake
// ge:keywords rtcw rtcw_eye first-person view view-kick recoil damage-kick view-blood landing-dip
// ge:keywords step-smoothing crouch lean camera-shake rumble concussion dead-view
// ge:skill camera classic shooter
// ge:test tests/rtcw_eye_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"

#include <array>
#include <cstdint>
#include <vector>

#include "core/prng.hpp"
#include "gen3/figure.hpp"
#include "shooters_edge/classic/stride_view.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_held.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_state.hpp"

namespace shooters_edge::client {

struct RtcwShake {
  float strength = 0;  // 1 at most counts
  int32_t from_ms = 0, for_ms = 0;
  float at[3] = {};
  float radius = 0;
};

struct RtcwRocking {
  float strength = 0, phase = 0;
  int32_t from_ms = 0;
};

// Blood on the eye from one blow.
struct RtcwSplat {
  int32_t from_ms = 0, for_ms = 0;
  float right = 0, up = 0;  // -1 .. 1 across the view; both 0: no place, only the red
  float size = 0;           // 5 .. 10; 0: none
};

struct RtcwEye {
  float kick[3] = {}, kick_speed[3] = {};  // pitch, yaw, roll: degrees, and a second
  float blow_pitch = 0, blow_roll = 0;
  int32_t blow_ms = -1;  // when; below 0: none
  std::array<RtcwSplat, 8> splats;
  float landing = 0, step = 0, crouch = 0;  // the eye's height still to make up
  int32_t landed_ms = -100000, stepped_ms = -100000, crouched_ms = -100000;
  std::array<RtcwShake, 4> shakes;
  float shake_phase = 0;
  RtcwRocking rocking;
  bool seen = false;  // a state has been seen: the next ones are compared with it
  int32_t damage_event = 0, view_height = 0;
  ge::gen3::FigureAxes axes{{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};  // the last view's
};

// How hard the ground was hit (the player's fall events, in their order).
enum class RtcwFall : uint8_t { kSoft, kHurt10, kHurt15, kHurt25, kHurt50 };

// `shakes`: a hard one also trembles the view.
void rtcw_eye_land(RtcwEye& eye, RtcwFall fall, const float (&at)[3], int32_t now_ms,
                   bool shakes = true);
void rtcw_eye_step(RtcwEye& eye, float height, int32_t now_ms);
// `rocks`: the campaign's rocket launcher also shakes who fires it; a match's does not.
void rtcw_eye_shot(RtcwEye& eye, int32_t weapon, const float (&at)[3], ge::core::Rng& rng,
                   int32_t now_ms, bool rocks = true);
// A blast that shakes the player `distance` units off; none past 1024.
void rtcw_eye_blast(RtcwEye& eye, float distance, ge::core::Rng& rng);
// A rumble the level sends: the view jumps up or down by up to `pitch` and to a side by up to `yaw`
// (its place's own numbers, 1 .. 10).
void rtcw_eye_rattle(RtcwEye& eye, float pitch, float yaw, ge::core::Rng& rng);
// A shake felt within `radius` of `at`; with four running, it is dropped.
void rtcw_eye_shake(RtcwEye& eye, float strength, int32_t for_ms, const float (&at)[3],
                    float radius, int32_t now_ms);

// A match's shake, 1 at its hardest: it lasts a second then.
void rtcw_eye_rock(RtcwEye& eye, float strength, ge::core::Rng& rng, int32_t now_ms);

struct RtcwEyeNow {
  const ge::classic::RtcwPlayerState* ps = nullptr;
  int32_t now_ms = 0, frame_ms = 0;
  float slip[3] = {};                    // what the prediction was off by, still fading
  float sway_pitch = 0, sway_yaw = 0;    // the scope's (RtcwZoomView)
  float rumble = 0;                      // the strongest rumble the level's own things make
  const float* holder_at = nullptr;      // the entity that locks the view: its place
  const float* holder_angles = nullptr;  // and its angles
  bool jolted = false;                   // v_jolt moves the head at blows and landings
};

// The way the last blow travelled (unit); false: it came from no place (a fall, a drowning).
bool rtcw_blow_way(const ge::classic::RtcwPlayerState& ps, float (&way)[3]);

struct RtcwEyeView {
  float origin[3] = {};
  float angles[3] = {};
  ge::gen3::FigureAxes axes{};
  RtcwHeldSway weapon;  // all but the player's own width and offsets
};

// A frame of it.
RtcwEyeView rtcw_eye_view(RtcwEye& eye, const ge::classic::StrideFeel& feel, const RtcwEyeNow& now,
                          ge::core::Rng& rng);

// A blow's blood, a picture facing the eye.
struct RtcwBlood {
  float at[3] = {};
  float radius = 0;
  int32_t picture = 0;  // 0 .. 4, as it runs down
};
std::vector<RtcwBlood> rtcw_eye_blood(const RtcwEye& eye, const RtcwEyeView& view, int32_t now_ms);

}  // namespace shooters_edge::client
