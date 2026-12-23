// Blasts to come (blast_spots.hpp).
//
// ge:summary Blasts to come: when one is due, the way out of its reach, stopping short of it
// ge:keywords bot-danger blast-spots avoid-blast leave-blast wait-for-blast blast_step
// ge:skill shooterbots bots
// ge:test tests/shooterbots_blast_spots_test.cpp
#include "shooterbots/blast_spots.hpp"

#include <algorithm>
#include <cstddef>

namespace ge::shooterbots {

namespace {

constexpr int kDirections = 16;       // directions tried round a bot
constexpr float kLeastRoom = 24;      // less room than this is a wall
constexpr float kAlong = 24;          // units a way is looked along by
constexpr float kStraightOff = 0.4f;  // of two ways out, the straighter from it
constexpr float kAsWanted = 0.02f;    // the way it wanted is worth this share more

bool reaches(const BlastAsk& ask, const BlastSpot& s, Vec3f place, float margin) {
  if (length(place - s.at) >= s.reach + margin) return false;
  return !ask.sheltered || !ask.sheltered(s, place);
}

// Seconds a run out of the spot takes from `place`.
float run_out(const BlastSpot& s, Vec3f place, const BlastRules& r) {
  return std::max(0.0f, s.reach + r.margin - length(place - s.at)) / r.speed;
}

// How bad standing at `place` is for the bursts to come: for each that reaches it, the share of
// its reach it is inside by.
float heat(const BlastAsk& ask, Vec3f place, const BlastRules& r) {
  float sum = 0;
  for (const BlastSpot& s : ask.spots)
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
bool caught(const BlastAsk& ask, const BlastSpot& s, Vec3f place, float seconds,
            const BlastRules& r) {
  const float left = s.blows_at - ask.now - seconds;
  return left > 0 && reaches(ask, s, place, r.margin) && left < 2 * s.reach / r.speed + r.spare;
}

}  // namespace

BlastStep blast_step(const BlastAsk& ask, const BlastRules& r) {
  BlastStep step;
  // Inside one that goes off soon: out, by the way that ends coolest.
  const BlastSpot* soonest = nullptr;
  for (const BlastSpot& s : ask.spots) {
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
    for (int n = 0; n < kDirections; ++n) {
      const Vec3f dir = angle_vectors({0, 360.0f * static_cast<float>(n) / kDirections, 0}).forward;
      const float room = ask.room ? std::min(ask.room(dir, most), most) : most;
      if (room < kLeastRoom) continue;
      const Vec3f place = ask.at + dir * room;
      const float off = length(place - soonest->at) / (soonest->reach + r.margin);
      const float there = heat(ask, place, r) - kStraightOff * off - kAsWanted * dot(dir, want);
      if (there >= best) continue;
      best = there;
      step.what = BlastStep::Do::leave;
      step.dir = dir;
      step.spot = soonest->id;
    }
    return step;
  }
  if (want.x == 0 && want.y == 0) return step;
  // Outside: the next steps, as far as it runs in `ahead`.
  const float far = r.speed * r.ahead;
  for (int32_t n = 1; static_cast<float>(n) * kAlong <= far; ++n) {
    const float d = static_cast<float>(n) * kAlong;
    for (const BlastSpot& s : ask.spots)
      if (!reaches(ask, s, ask.at, r.margin) && caught(ask, s, ask.at + want * d, d / r.speed, r)) {
        step.what = BlastStep::Do::wait;
        step.spot = s.id;
        return step;
      }
  }
  return step;
}

int32_t blast_on_route(const BlastAsk& ask, std::span<const Vec3f> way, const BlastRules& r) {
  float gone = 0;
  for (size_t n = 1; n < way.size(); ++n) {
    const Vec3f leg = way[n] - way[n - 1];
    const float len = length(leg);
    for (int32_t k = 0; static_cast<float>(k) * kAlong < len; ++k) {
      const float d = static_cast<float>(k) * kAlong;
      const Vec3f place = way[n - 1] + leg * (d / len);
      for (size_t s = 0; s < ask.spots.size(); ++s)
        if (caught(ask, ask.spots[s], place, (gone + d) / r.speed, r))
          return static_cast<int32_t>(s);
    }
    gone += len;
  }
  return -1;
}

int32_t blast_reaching(std::span<const BlastSpot> spots, Vec3f place, float now, float soon) {
  for (size_t n = 0; n < spots.size(); ++n) {
    const float left = spots[n].blows_at - now;
    if (left > 0 && left <= soon && length(place - spots[n].at) < spots[n].reach)
      return static_cast<int32_t>(n);
  }
  return -1;
}

Refuge blast_refuge(const RefugeAsk& ask) {
  constexpr float kRings[] = {1.1f, 1.6f};
  Refuge best;
  if (ask.from < 0 || static_cast<size_t>(ask.from) >= ask.spots.size() || !ask.way) return best;
  const BlastSpot& run_from = ask.spots[static_cast<size_t>(ask.from)];
  const float left = run_from.blows_at - ask.now;
  bool best_in_time = false;
  for (const float ring : ask.rings.empty() ? std::span<const float>(kRings) : ask.rings)
    for (int32_t n = 0; n < ask.directions; ++n) {
      const float yaw = 360.0f * static_cast<float>(n) / static_cast<float>(ask.directions);
      Vec3f place = run_from.at + angle_vectors({0, yaw, 0}).forward * (ring * run_from.reach);
      if (ask.ground && !ask.ground(place)) continue;
      if (blast_reaching(ask.spots, place, ask.now, ask.soon) >= 0) continue;
      const float seconds = ask.way(place);
      if (seconds < 0) continue;
      const bool in_time = !ask.in_time || seconds < left;
      if (best.found && (in_time != best_in_time ? !in_time : seconds >= best.seconds)) continue;
      best = {true, place, seconds};
      best_in_time = in_time;
    }
  return best;
}

}  // namespace ge::shooterbots
