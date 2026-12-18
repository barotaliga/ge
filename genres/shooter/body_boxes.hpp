// THE BODIES' BOXES THE KIT CARRIES: the box a player stands in, crouches in and lies dead in, by
// game. A game's rules give their players their own game's; a server may hand them another
// game's (classic remix's `cr_player_collision`, the server line `sv_body`), so a remixed player
// fits through the gaps and under the ceilings the other game's player would.
//
// | | Quake (`q1`) | Quake II (`q2`) | Quake III Arena (`q3`) |
// | --- | --- | --- | --- |
// | Across | 32 | 32 | 30 |
// | Standing | -24 to 32 | -24 to 32 | -24 to 32 |
// | Crouched | no crouch | -24 to 4 | -24 to 16 |
// | Dead | -24 to 32 | -24 to -8 | -24 to -8 |
//
// THE CROUCH goes with the box (a crouch is a smaller box): where the body may crouch (Quake II's
// only on the ground, Quake III Arena's in the air too), how fast a crouched player may wish to
// go (Quake II's at most 100 units/s, in the air too; Quake III Arena's a quarter of the player's
// top speed, on the ground), and how far the eye drops (Quake II's 24, Quake III Arena's 14).
// The standing view's height stays the rules' own.
//
// ge:summary The classic games' player boxes by id: standing, crouched and dead
// ge:keywords body-boxes player-box crouch dead-box cr_player_collision sv_body remix q1 q2 q3
// ge:keywords body_boxes q1_body q2_body q3_body hit-box duck crouch-speed eye-drop
// ge:skill shooter move
// ge:test tests/classic_collision_sets_test.cpp
#pragma once

#include <string_view>

namespace ge::shooter {

struct BodyBoxes {
  std::string_view id;  // the game's: "q1", "q2", "q3"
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

// The body of the game `id` ("q1", "q2", "q3"), or null ("" and any other: the rules' own).
constexpr const BodyBoxes* body_boxes(std::string_view id) {
  if (id == kQ1Body.id) return &kQ1Body;
  if (id == kQ2Body.id) return &kQ2Body;
  if (id == kQ3Body.id) return &kQ3Body;
  return nullptr;
}

// The body by its number (1 Quake's, 2 Quake II's, 3 Quake III Arena's: the form a wire carries),
// or null; and a body's number, 0 for null.
constexpr const BodyBoxes* body_by_number(int number) {
  return number == 1 ? &kQ1Body : number == 2 ? &kQ2Body : number == 3 ? &kQ3Body : nullptr;
}
constexpr int body_number(const BodyBoxes* body) {
  for (int n = 1; n <= 3; ++n)
    if (body_by_number(n) == body) return n;
  return 0;
}

}  // namespace ge::shooter
