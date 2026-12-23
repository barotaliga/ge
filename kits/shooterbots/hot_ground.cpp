// Ground about to blow (hot_ground.hpp).
//
// ge:summary Ground about to blow: when a spot is hot, the way out of it, stopping short of it
// ge:keywords bot-danger hot-ground avoid-blast leave-blast wait-for-blast hot_step
// ge:skill shooterbots bots
// ge:test tests/shooterbots_hot_ground_test.cpp
#include "shooterbots/hot_ground.hpp"

#include <algorithm>
#include <cstddef>

namespace ge::shooterbots {

namespace {

constexpr int kWays = 16;             // directions tried round a bot
constexpr float kLeastRoom = 24;      // less room than this is a wall
constexpr float kAlong = 24;          // units a way is looked along by
constexpr float kStraightOff = 0.4f;  // of two ways out, the straighter from it
constexpr float kAsWanted = 0.02f;    // the way it wanted is worth this share more

bool reaches(const HotAsk& ask, const HotSpot& s, Vec3f place, float margin) {
  if (length(place - s.at) >= s.reach + margin) return false;
  return !ask.sheltered || !ask.sheltered(s, place);
}

// Seconds a run out of the spot takes from `place`.
float run_out(const HotSpot& s, Vec3f place, const HotRules& r) {
  return std::max(0.0f, s.reach + r.margin - length(place - s.at)) / r.speed;
}

// How bad standing at `place` is for the bursts to come: for each that reaches it, the share of
// its reach it is inside by.
float heat(const HotAsk& ask, Vec3f place, const HotRules& r) {
  float sum = 0;
  for (const HotSpot& s : ask.spots)
    if (s.blows_at > ask.now && reaches(ask, s, place, r.margin))
      sum += 1 + (s.reach + r.margin - length(place - s.at)) / (s.reach + r.margin);
  return sum;
}

Vec3f flat_unit(Vec3f v) {
  v.z = 0;
  const float len = length(v);
  return len > 0 ? v * (1 / len) : Vec3f{};
}

// Whether a body at `place` after `seconds` is caught: the burst comes before it is through.
bool caught(const HotAsk& ask, const HotSpot& s, Vec3f place, float seconds, const HotRules& r) {
  const float left = s.blows_at - ask.now - seconds;
  return left > 0 && reaches(ask, s, place, r.margin) && left < 2 * s.reach / r.speed + r.spare;
}

}  // namespace

HotStep hot_step(const HotAsk& ask, const HotRules& r) {
  HotStep step;
  // Inside one that goes off soon: out, by the way that ends coolest.
  const HotSpot* soonest = nullptr;
  for (const HotSpot& s : ask.spots) {
    const float left = s.blows_at - ask.now;
    if (left <= 0 || left > run_out(s, ask.at, r) + r.spare) continue;
    if (!reaches(ask, s, ask.at, r.margin)) continue;
    if (soonest == nullptr || s.blows_at < soonest->blows_at) soonest = &s;
  }
  const Vec3f want = flat_unit(ask.want);
  if (soonest != nullptr) {
    const float here = heat(ask, ask.at, r);
    const float most = std::min(soonest->reach + r.margin,
                                std::max(kLeastRoom, (soonest->blows_at - ask.now) * r.speed));
    float best = here;
    for (int n = 0; n < kWays; ++n) {
      const Vec3f dir = angle_vectors({0, 360.0f * static_cast<float>(n) / kWays, 0}).forward;
      const float room = ask.room ? std::min(ask.room(dir, most), most) : most;
      if (room < kLeastRoom) continue;
      const Vec3f place = ask.at + dir * room;
      const float off = length(place - soonest->at) / (soonest->reach + r.margin);
      const float there = heat(ask, place, r) - kStraightOff * off - kAsWanted * dot(dir, want);
      if (there >= best) continue;
      best = there;
      step.what = HotStep::Do::leave;
      step.dir = dir;
      step.spot = soonest->id;
    }
    return step;
  }
  if (want.x == 0 && want.y == 0) return step;
  // Outside: the next steps, as far as it runs in `ahead`.
  const float far = r.speed * r.ahead;
  for (float d = kAlong; d <= far; d += kAlong)
    for (const HotSpot& s : ask.spots)
      if (!reaches(ask, s, ask.at, r.margin) && caught(ask, s, ask.at + want * d, d / r.speed, r)) {
        step.what = HotStep::Do::wait;
        step.spot = s.id;
        return step;
      }
  return step;
}

int32_t hot_on_way(const HotAsk& ask, std::span<const Vec3f> way, const HotRules& r) {
  float gone = 0;
  for (size_t n = 1; n < way.size(); ++n) {
    const Vec3f leg = way[n] - way[n - 1];
    const float len = length(leg);
    for (float d = 0; d < len; d += kAlong) {
      const Vec3f place = way[n - 1] + leg * (d / len);
      for (size_t s = 0; s < ask.spots.size(); ++s)
        if (caught(ask, ask.spots[s], place, (gone + d) / r.speed, r))
          return static_cast<int32_t>(s);
    }
    gone += len;
  }
  return -1;
}

}  // namespace ge::shooterbots
