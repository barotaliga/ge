// See q2_own_kick.hpp.
//
// ge:summary Quake II's hit kick and landing dip told apart in the view its server sends
// ge:keywords q2 kick-angles hit-kick fall-kick landing-dip v_jolt step_q2_own_kick
// ge:skill classic shooter camera
// ge:test tests/shooters_edge_view_jolt_test.cpp
#include "shooters_edge/games/q2/client/q2_own_kick.hpp"

#include <algorithm>
#include <cmath>

namespace shooters_edge::client {

namespace sh = ge::shooter;

namespace {

constexpr double kBlowFades = 0.5, kFallFades = 0.3;  // s
constexpr float kKickShare = 0.3f;                    // of a blow's kick tips the view
constexpr float kLeastTip = 1.2f;                     // degrees: less is the run or the bob
constexpr float kHardFall = 15;                       // the severity that dips the view
constexpr float kLeastDip = 3;                        // degrees: less is a fall the water took
constexpr float kDipOfPitch = 0.4f;                   // units the eye drops a degree
constexpr double kMostGap = 0.45;                     // s: frames further apart are not compared

float left_of(double t0, double t, double fades) {
  return t0 < 0 ? 0.0f : static_cast<float>(std::clamp(1 - (t - t0) / fades, 0.0, 1.0));
}

}  // namespace

Q2OwnShare step_q2_own_kick(Q2OwnKick& k, const Q2SentView& now, HeadKnocks& knocks) {
  if (!now.alive) {
    k = Q2OwnKick{};
    return {};
  }
  const double gap = now.time - k.was.time;
  if (!k.known || gap < 0 || gap > kMostGap) {
    k = Q2OwnKick{};
    k.known = true;
    k.was = now;
    k.rest = now.kick;
    return {};
  }
  if (gap == 0) {  // the same frame told again
    const float blow = left_of(k.blow_t, now.time, kBlowFades);
    const float fall = k.fall * left_of(k.fall_t, now.time, kFallFades);
    return {{k.pitch * blow + fall, 0, k.roll * blow}, -fall * kDipOfPitch};
  }
  const float fall_left = k.fall * left_of(k.fall_t, now.time, kFallFades);
  const float blow_left = left_of(k.blow_t, now.time, kBlowFades);
  // The landing first: a fall that hurts flashes the view too, but pushes nobody.
  const float lost = now.velocity.z - k.was.velocity.z;
  const bool landed = now.on_ground && !k.was.on_ground && k.was.velocity.z < 0 && lost > 0;
  const bool hard = landed && lost * lost * 0.0001f >= kHardFall;
  const float dip = now.kick.x - k.rest.x - k.pitch * blow_left;
  if (landed) knock_landing(knocks, lost);
  if (hard && dip >= kLeastDip) {
    k.fall = dip;
    k.fall_t = now.time;
  } else if (now.hurt) {
    const float pitch = now.kick.x - k.rest.x - fall_left, roll = now.kick.z - k.rest.z;
    const float tip = std::sqrt(pitch * pitch + roll * roll);
    if (tip >= kLeastTip) {
      k.pitch = pitch;
      k.roll = roll;
      k.blow_t = now.time;
      // The source stood to the side he rolls to, ahead when he looks up.
      const sh::ViewAxes ax = sh::angle_vectors({0, now.view_angles.y, 0});
      const sh::Vec3f source = ax.right * roll - ax.forward * pitch;
      const int points = k.was.stock - now.stock;
      knock_blow(knocks, source * -1.0f, points > 0 ? float(points) : tip / kKickShare);
    }
  }
  const float blow = left_of(k.blow_t, now.time, kBlowFades);
  const float fall = k.fall * left_of(k.fall_t, now.time, kFallFades);
  const Q2OwnShare out{{k.pitch * blow + fall, 0, k.roll * blow}, -fall * kDipOfPitch};
  k.rest = now.kick - out.kick;
  k.was = now;
  return out;
}

Q2OwnKick& q2_own_kick_in(std::shared_ptr<void>& slot) {
  // A recording copied to read ahead of the picture goes on by itself from here.
  if (!slot)
    slot = std::make_shared<Q2OwnKick>();
  else if (slot.use_count() > 1)
    slot = std::make_shared<Q2OwnKick>(*static_cast<const Q2OwnKick*>(slot.get()));
  return *static_cast<Q2OwnKick*>(slot.get());
}

}  // namespace shooters_edge::client
