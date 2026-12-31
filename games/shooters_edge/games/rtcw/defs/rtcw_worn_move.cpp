// Another game's movement and box on this game's players (rtcw_worn_move.hpp).
//
// ge:summary The numbers of Quake's, Quake II's and Quake III Arena's movement, and their boxes
// ge:keywords rtcw classic-remix sv_physics sv_body worn-move movement-rows eye-height
// ge:skill classic shooter move
// ge:test tests/rtcw_worn_move_test.cpp
#include "shooters_edge/games/rtcw/defs/rtcw_worn_move.hpp"

#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"

namespace ge::classic {

namespace {

constexpr RtcwWornMove kMoves[] = {
    {.id = "q1",
     .friction = 4,
     .air_pull = 10,
     .air_wish = 30,
     .swim_share = 0.7f,
     .water_friction = 4,
     .water_pull = 10,
     .water_leap = 310,
     .jump_adds = true},
    {.id = "q2",
     .speed = 300,
     .water_pull = 10,
     .jump_adds = true,
     .lands_ms = 144,
     .hard_ms = 200},
    {.id = "q3"},
};

// How far over the origin that game's player looks from, standing.
float eyes_of(const ge::shooter::BodyBoxes& body) {
  constexpr float kUsual = 22, kThird = 26;
  return body.id == ge::shooter::kQ3Body.id ? kThird : kUsual;
}

}  // namespace

const ge::shooter::CollisionSet& RtcwWornMove::collision() const {
  return *ge::shooter::collision_set(id);
}

const RtcwWornMove* rtcw_worn_move(std::string_view id) {
  for (const RtcwWornMove& m : kMoves)
    if (m.id == id) return &m;
  return nullptr;
}

void rtcw_wear_body(RtcwPlayerState& ps, const ge::shooter::BodyBoxes* body) {
  const float half = body != nullptr ? body->half : kRtcwBoxHalf;
  ps.mins[0] = ps.mins[1] = -half;
  ps.maxs[0] = ps.maxs[1] = half;
  ps.mins[2] = body != nullptr ? body->bottom : kRtcwBoxLow;
  ps.maxs[2] = body != nullptr ? body->stand_top : kRtcwBoxHigh;
  ps.crouch_max_z =
      body != nullptr ? body->crouch_top : kRtcwBoxHigh - (kRtcwViewStand - kRtcwViewCrouch);
  ps.stand_view_height = body != nullptr ? eyes_of(*body) : kRtcwViewStand;
  ps.crouch_view_height =
      body != nullptr ? ps.stand_view_height - body->crouch_eye_drop : kRtcwViewCrouch;
  ps.dead_view_height = kRtcwViewDead;
  ps.view_height = static_cast<int32_t>(ps.stand_view_height);
}

float rtcw_crouched_speed(const ge::shooter::BodyBoxes* body, float speed, float own_share) {
  if (body != nullptr && body->crouch_speed > 0) return body->crouch_speed;
  const bool shares = body != nullptr && body->crouch_share > 0;
  return speed * (shares ? body->crouch_share : own_share);
}

}  // namespace ge::classic
