// Steps as events (footfalls.hpp).
//
// ge:summary Watches each body's feet from frame to frame and says which landed
// ge:keywords footfalls step_footfalls on_foot stride hysteresis landing airborne
// ge:skill shooter
// ge:test tests/shooter_footfalls_test.cpp
#include "shooter/footfalls.hpp"

#include <algorithm>
#include <cmath>

#include "core/libm/libm.hpp"
#include "core/math.hpp"

namespace ge::shooter {

namespace {

// Of the height: a foot lifted this far is off the ground, and down again under the other.
constexpr double kUpShare = 0.045, kDownShare = 0.022;
constexpr double kMovesMs = 0.3;   // slower than this it stands: a shifted foot is no step
constexpr double kAgainS = 0.12;   // the soonest one foot comes down again
constexpr double kEaseS = 0.08;    // the speed's easing
constexpr double kLevelM = 0.004;  // a height within this has not changed
constexpr double kLevelS = 0.12;   // and for this long: it stands on something
constexpr double kAirS = 0.1;      // in the air for less, it came down a stair, not from a jump
constexpr double kLandsMs = 1.2;   // a softer landing is a step
constexpr double kLongestS = 0.5;  // a longer frame tells no speed
constexpr double kFastestMs = 60;  // faster, it was put somewhere else
constexpr double kToldS = 0.7;     // the game's word holds this long after its last step
constexpr double kPosedS = 0.3;    // the pose is believed this long after it lifted a foot
constexpr double kStrideM = 0.55, kStrideS = 0.23;  // a person's stride: at rest, and a m/s

using Track = Footfalls::Track;

Footfall fall_of(const WalkingBody& b, const Track& k, double speed) {
  Footfall f{.id = b.id, .speed = speed};
  std::copy(b.at, b.at + 3, f.at);
  if (speed > 1e-6) f.way[0] = k.v[0] / speed, f.way[1] = k.v[1] / speed;
  return f;
}

// A step of a person whose feet show none (or who has none to show): beside his middle, half a foot
// ahead of it.
void own_stride(const WalkingBody& b, Track& k, double speed, std::vector<Footfall>& out) {
  constexpr double kAheadM = 0.15;
  Footfall f = fall_of(b, k, speed);
  const double side = 0.5 * b.across * k.side;
  f.at[0] += kAheadM * f.way[0] - side * f.way[1];
  f.at[2] += kAheadM * f.way[1] + side * f.way[0];
  k.side = -k.side;
  k.stride = 0;
  out.push_back(f);
}

// Whether it stands; a landing when it does again after a fall.
bool stands(const WalkingBody& b, Track& k, double down, double speed, double t_s,
            std::vector<Footfall>& out) {
  if (std::abs(b.at[1] - k.level) > kLevelM) k.level = b.at[1], k.level_t = t_s;
  if (!b.floor && t_s - k.level_t < kLevelS) {
    if (k.air_t < 0) k.air_t = t_s, k.fall = 0;
    k.fall = std::max(k.fall, down);
    return false;
  }
  if (k.air_t < 0) return true;
  const bool lands = t_s - k.air_t >= kAirS && k.fall >= kLandsMs;
  k.air_t = -1;
  if (!lands) return true;
  Footfall f = fall_of(b, k, speed);
  f.fall = k.fall;
  out.push_back(f);
  k.up.fill(false);
  k.last.fill(t_s);
  k.stride = 0;
  return true;
}

void steps(const WalkingBody& b, Track& k, double speed, double dt, double t_s,
           std::vector<Footfall>& out) {
  const bool moves = speed >= kMovesMs;
  const bool told = b.told >= 0 && k.told >= 0 && b.told != k.told;
  if (told) k.told_t = t_s;
  const bool by_word = t_s - k.told_t < kToldS;
  if (told && moves) own_stride(b, k, speed, out);
  const size_t feet = std::min(b.feet.size(), kMostBodyFeet);
  for (size_t i = 0; i < feet; ++i) {
    const BodyFoot& foot = b.feet[i];
    if (double(foot.lift) > kUpShare * b.height) k.up[i] = true, k.posed_t = t_s;
    if (!k.up[i] || double(foot.lift) > kDownShare * b.height) continue;
    k.up[i] = false;
    if (!moves || by_word || t_s - k.last[i] < kAgainS) continue;
    k.last[i] = t_s;
    Footfall f = fall_of(b, k, speed);
    for (int c = 0; c < 3; ++c) f.at[c] = double(foot.at[c]);
    out.push_back(f);
  }
  if (!moves) k.stride = 0.5;  // setting off, the first foot is down half a stride on
  if (!moves || !b.person || by_word || t_s - k.posed_t < kPosedS) return;
  k.stride += speed * dt / (kStrideM + kStrideS * speed);
  if (k.stride >= 1) own_stride(b, k, speed, out);
}

}  // namespace

void step_footfalls(Footfalls& s, std::span<const WalkingBody> bodies, double t_s,
                    std::vector<Footfall>& out) {
  out.clear();
  for (Track& k : s.tracks) k.seen = false;
  for (const WalkingBody& b : bodies) {
    auto at = std::ranges::find(s.tracks, b.id, &Track::id);
    const bool fresh = at == s.tracks.end();
    if (fresh) at = s.tracks.insert(at, Track{.id = b.id});
    Track& k = *at;
    const double dt = t_s - k.t;
    const double moved = core::hypot3(b.at[0] - k.at[0], b.at[1] - k.at[1], b.at[2] - k.at[2]);
    if (fresh || dt < 0 || dt > kLongestS || (dt > 0 && moved > kFastestMs * dt)) {
      k = Track{.id = b.id, .level_t = t_s, .level = b.at[1]};
    } else if (dt > 0) {
      const double ease = 1 - core::libm::exp(-dt / kEaseS);
      k.v[0] += ((b.at[0] - k.at[0]) / dt - k.v[0]) * ease;
      k.v[1] += ((b.at[2] - k.at[2]) / dt - k.v[1]) * ease;
      const double speed = core::hypot(k.v[0], k.v[1]);
      if (stands(b, k, (k.at[1] - b.at[1]) / dt, speed, t_s, out)) steps(b, k, speed, dt, t_s, out);
    }
    k.seen = true;
    k.t = t_s;
    k.told = b.told;
    std::copy(b.at, b.at + 3, k.at);
  }
  std::erase_if(s.tracks, [](const Track& k) { return !k.seen; });
}

bool on_foot(const Footfalls& s, int id) {
  const auto at = std::ranges::find(s.tracks, id, &Track::id);
  return at != s.tracks.end() && at->air_t < 0;
}

}  // namespace ge::shooter
