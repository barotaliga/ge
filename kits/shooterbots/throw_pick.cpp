// A throw picked by flying it first (throw_pick.hpp).
//
// ge:summary A throw picked by flying each height to its burst, the best refined, wrong ones refused
// ge:keywords bot-throw grenade throw-pick foresee-flight burst fuse pick_throw
// ge:skill shooterbots bots
// ge:test tests/shooterbots_throw_pick_test.cpp
#include "shooterbots/throw_pick.hpp"

#include <algorithm>
#include <array>
#include <cstddef>

namespace ge::shooterbots {

namespace {

constexpr size_t kKept = 3;         // tries looked round again
constexpr int kFiner = 3;           // times, each at half the step before
constexpr float kPitchMost = 89;
constexpr float kLastStep = 10;     // the step beside a list of one

struct Try {
  float pitch = 0, step = 0;
  float score = 0;  // lower is better
  ThrowPick pick;
};

struct Thrower {
  const ThrowAsk& ask;
  float yaw = 0;
  int32_t flown = 0;

  Try fly(float pitch, float step) {
    Try t;
    t.pitch = pitch;
    t.step = step;
    ThrowPick& p = t.pick;
    p.angles = {pitch, yaw, 0};
    float fuse = ask.fuse;
    p.flight = ask.fly(p.angles, fuse);
    ++flown;
    if (ask.burns && p.flight.lands > 0) {
      const float wanted = std::max(p.flight.lands + ask.after_land, ask.least_fuse);
      if (wanted < fuse) {
        p.hold = fuse - wanted;
        p.flight = ask.fly(p.angles, wanted);
        ++flown;
      }
    }
    if (!p.flight.bursts) {
      t.score = 1e9f;
      return t;
    }
    const float air = p.hold + p.flight.seconds;
    const Vec3f there = ask.target + ask.target_rate * std::min(air, ask.lead_most);
    p.off = length(p.flight.at - there);
    p.no = judge(p, there);
    t.score = p.off + air * ask.per_second;
    return t;
  }

  ThrowNo judge(const ThrowPick& p, Vec3f there) const {
    const float worth = ask.worth_within > 0 ? ask.worth_within : ask.blast * 0.5f;
    if (p.off > worth) return ThrowNo::far_off;
    if (length(p.flight.at - ask.self) < ask.blast + ask.self_spare) return ThrowNo::own_blast;
    for (const Vec3f& mate : ask.mates)
      if (length(p.flight.at - mate) < ask.blast + ask.mate_spare) return ThrowNo::mates;
    if (ask.clear && !ask.clear(p.flight.at, there)) return ThrowNo::walled;
    return ThrowNo::none;
  }
};

// A throw before one that is not; then the nearer, the sooner.
bool better(const Try& a, const Try& b) {
  const bool ga = a.pick.no == ThrowNo::none, gb = b.pick.no == ThrowNo::none;
  return ga != gb ? ga : a.score < b.score;
}

}  // namespace

const char* throw_no_name(ThrowNo no) {
  constexpr const char* kNames[] = {"a throw",       "never bursts", "lands far off",
                                    "own blast",     "team mate in the blast",
                                    "behind a wall"};
  return kNames[static_cast<size_t>(no)];
}

ThrowPick pick_throw(const ThrowAsk& ask) {
  if (!ask.fly) return {};
  Thrower thrower{ask};
  float straight = 0;  // the pitch at the target itself, no use to a lob
  aim_angles(ask.from, ask.target, thrower.yaw, straight);
  const std::span<const float> pitches = ask.pitches.empty() ? std::span<const float>(kThrowPitches)
                                                             : ask.pitches;
  std::array<Try, kKept> kept;
  size_t count = 0;
  const auto keep = [&](const Try& t) {
    size_t at = 0;
    while (at < count && !better(t, kept[at])) ++at;
    if (at >= kKept) return;
    count = std::min(count + 1, kKept);
    for (size_t k = count - 1; k > at; --k) kept[k] = kept[k - 1];
    kept[at] = t;
  };
  for (size_t n = 0; n < pitches.size(); ++n) {
    // The wider of the gaps to its neighbours, so the finer looks meet the next try's.
    float step = n > 0 ? pitches[n] - pitches[n - 1] : 0;
    if (n + 1 < pitches.size()) step = std::max(step, pitches[n + 1] - pitches[n]);
    keep(thrower.fly(pitches[n], step > 0 ? step : kLastStep));
  }
  for (int round = 0; round < kFiner; ++round) {
    const std::array<Try, kKept> now = kept;
    const size_t had = count;
    count = 0;
    for (size_t n = 0; n < had; ++n) {
      const float step = now[n].step * 0.5f;
      Try same = now[n];
      same.step = step;
      keep(same);
      for (const float pitch : {now[n].pitch - step, now[n].pitch + step})
        if (pitch > -kPitchMost && pitch < kPitchMost) keep(thrower.fly(pitch, step));
    }
  }
  ThrowPick best = count > 0 ? kept[0].pick : ThrowPick{};
  best.flown = thrower.flown;
  return best;
}

}  // namespace ge::shooterbots
