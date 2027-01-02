// THE BODIES' BOXES THE KIT CARRIES: the box a player stands in, crouches in and lies dead in, by
// game. A game's rules give their players their own game's; a server may hand them another
// game's (classic remix's `cr_player_collision`, the server line `sv_body`), so a remixed player
// fits through the gaps and under the ceilings the other game's player would.
//
// | | Quake (`q1`) | Quake II (`q2`) | Quake III Arena (`q3`) | Return to Castle Wolfenstein
// (`rtcw`) | | --- | --- | --- | --- | --- | | Across | 32 | 32 | 30 | 36 | | Standing | -24 to 32
// | -24 to 32 | -24 to 32 | -24 to 48 | | Crouched | no crouch | -24 to 4 | -24 to 16 | -24 to 24 |
// | Dead | -24 to 32 | -24 to -8 | -24 to -8 | -24 to -8 |
//
// THE CROUCH goes with the box (a crouch is a smaller box): where the body may crouch (Quake II's
// only on the ground, the two later games' in the air too), how fast a crouched player may wish to
// go (Quake II's at most 100 units/s, in the air too; Quake III Arena's a quarter of the player's
// top speed, on the ground; Return to Castle Wolfenstein's 80 of its 256), and how far the eye
// drops (Quake II's 24, Quake III Arena's 14, Return to Castle Wolfenstein's with its box, 24).
// The standing view's height stays the rules' own. Return to Castle Wolfenstein's boxes and speeds
// are read off the running game, its player's box and velocity frame by frame; its dead box is
// taken as the others' and was not seen.
//
// Doom's body (`doom`) is 32 across and 56 tall, -24 to 32 here, never crouches, and its
// dead box is taken as its standing one: its own rules keep their corpses themselves.
//
// ge:summary The classic games' player boxes by id: standing, crouched and dead
// ge:keywords body-boxes player-box crouch dead-box cr_player_collision sv_body remix q1 q2 q3 rtcw
// ge:keywords body_boxes q1_body q2_body q3_body rtcw_body hit-box duck crouch-speed eye-drop doom
// ge:skill shooter move
// ge:test tests/classic_collision_sets_test.cpp
#pragma once

#include <string_view>

namespace ge::shooter {

struct BodyBoxes {
  std::string_view id;  // the game's: "q1", "q2", "q3", "rtcw", "doom"
  float half;           // half the box's width and depth
  float bottom;         // the box's floor under the origin
  float stand_top;
  float crouch_top;  // the same as `stand_top` for a body that never crouches
  float dead_top;
  bool crouches;
  // The crouch's rules (zero for a body that never crouches): ducking off the ground; the wish
  // speed's cap in units/s (0 none) and as a share of the player's top speed (0 none); whether
  // the cap holds in the air; the eye's drop.
  bool crouch_in_air = false;
  float crouch_speed = 0;
  float crouch_share = 0;
  bool crouch_speed_in_air = false;
  float crouch_eye_drop = 0;

  constexpr float top(bool dead, bool crouched) const {
    return dead ? dead_top : crouched && crouches ? crouch_top : stand_top;
  }
};

inline constexpr BodyBoxes kQ1Body{"q1", 16, -24, 32, 32, 32, false};
inline constexpr BodyBoxes kQ2Body{"q2", 16, -24, 32, 4, -8, true, false, 100, 0, true, 24};
inline constexpr BodyBoxes kQ3Body{"q3", 15, -24, 32, 16, -8, true, true, 0, 0.25f, false, 14};
inline constexpr BodyBoxes kRtcwBody{"rtcw", 18,   -24, 48,      24,    -8,
                                     true,   true, 0,   0.3125f, false, 24};
inline constexpr BodyBoxes kDoomBody{"doom", 16, -24, 32, 32, 32, false};

// The body of the game `id` ("q1", "q2", "q3", "rtcw", "doom"), or null ("" and any other: the
// rules' own).
constexpr const BodyBoxes* body_boxes(std::string_view id) {
  if (id == kQ1Body.id) return &kQ1Body;
  if (id == kQ2Body.id) return &kQ2Body;
  if (id == kQ3Body.id) return &kQ3Body;
  if (id == kRtcwBody.id) return &kRtcwBody;
  if (id == kDoomBody.id) return &kDoomBody;
  return nullptr;
}

// The body by its number (1 Quake's, 2 Quake II's, 3 Quake III Arena's, 4 Return to Castle
// Wolfenstein's, 5 Doom's: the form a wire carries), or null; and a body's number, 0 for null.
constexpr const BodyBoxes* body_by_number(int number) {
  constexpr const BodyBoxes* kBodies[] = {nullptr,  &kQ1Body,   &kQ2Body,
                                          &kQ3Body, &kRtcwBody, &kDoomBody};
  return number > 0 && number < 6 ? kBodies[number] : nullptr;
}
constexpr int body_number(const BodyBoxes* body) {
  for (int n = 1; n <= 5; ++n)
    if (body_by_number(n) == body) return n;
  return 0;
}

}  // namespace ge::shooter
