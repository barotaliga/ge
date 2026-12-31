// ANOTHER GAME'S MOVEMENT IN THIS GAME'S BODY (classic remix, the server's `sv_physics` and
// `sv_body`): a player runs, jumps, swims and collides as Quake's, Quake II's or Quake III Arena's
// player does, or stands in that game's box. Either is set without the other.
//
// WHOSE PHYSICS (`RtcwWornMove`), the players' alone; the campaign's characters keep their own:
//
//   goes, the other game has none      the run's and the sprint's share of the speed, the heavy
//                                      weapons' slower walk, the server's `g_speed`, the wait
//                                      between two jumps and what a jump and a sprint tire
//   becomes the other game's           the running speed, friction, the pull on the ground, in the
//                                      air and in water, the jump on a rise, the pause after a
//                                      landing, the leap out of water, the slide, the step and the
//                                      ground check (shooter/collision_sets.hpp)
//   stays                              the lean, the ladder, the crouch and its share of the speed,
//                                      the walk key, gravity, what a fall hurts, every sound and
//                                      animation; flying, watching and noclip
//
// The sprint key does nothing under another game's physics, so the stamina stays full.
//
// WHOSE BOX (shooter/body_boxes.hpp): its width and heights, and with them where one may crouch and
// how fast one goes crouched. The eyes stand as far under the box's top as that game has them, or
// they would look over a ceiling the box fits under; the figure others see keeps its size.
//
// ge:summary Quake's, Quake II's and Quake III Arena's movement and box on this game's players
// ge:keywords rtcw classic-remix sv_physics sv_body cr_physics cr_player_collision worn-move
// ge:keywords rtcwwornmove rtcw_worn_move rtcw_wear_body air-control bunny-hop landing-pause
// ge:skill classic shooter move
// ge:test tests/rtcw_worn_move_test.cpp
#pragma once

#include <cstdint>
#include <string_view>

#include "shooter/body_boxes.hpp"
#include "shooter/collision_sets.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_state.hpp"

namespace ge::classic {

struct RtcwWornMove {
  std::string_view id;  // what `sv_physics` holds
  int32_t speed = 320;  // units a second, at a full run
  float friction = 6, stop_speed = 100;
  float ground_pull = 10;
  float air_pull = 1, air_wish = 0;  // the wish the gain is held against (0: the whole of it)
  float swim_share = 0.5f, water_friction = 1, water_pull = 4;
  float water_leap = 350;
  bool jump_adds = false;             // to a rise the body already had
  int32_t lands_ms = 0, hard_ms = 0;  // no jump this long after a fall, and after a hard one

  const ge::shooter::CollisionSet& collision() const;
};

// The movement `sv_physics` names, or null: the game's own.
const RtcwWornMove* rtcw_worn_move(std::string_view id);

// The player put into `body`, or into the game's own (null): standing, with the eyes' heights.
void rtcw_wear_body(RtcwPlayerState& ps, const ge::shooter::BodyBoxes* body);

// The most a crouched player on `body` may wish for, at a full speed of `speed`; the game's own
// share of it (`own_share`) where the body sets none.
float rtcw_crouched_speed(const ge::shooter::BodyBoxes* body, float speed, float own_share);

}  // namespace ge::classic
