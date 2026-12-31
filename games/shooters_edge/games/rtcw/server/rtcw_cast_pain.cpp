// When a character shows pain (rtcw_cast_pain.hpp).
//
// ge:summary Return to Castle Wolfenstein's hits weighed and summed into shown pain
// ge:keywords rtcw cast pain damage-quota stunned threshold
// ge:skill shooter
// ge:test tests/rtcw_cast_pain_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_cast_pain.hpp"

#include <algorithm>

namespace shooters_edge::server {

namespace {

namespace sh = ge::shooter;

constexpr int32_t kPastAny = 99999;  // over every threshold
constexpr float kMs = 1000;

float seconds(int32_t ms) { return static_cast<float>(ms) / kMs; }

int32_t part_of(int32_t whole, float share) {
  return static_cast<int32_t>(static_cast<float>(whole) * share);
}

// The hit's weight in the sum.
int32_t weigh(const RtcwPain& pain, const RtcwPainHit& hit) {
  constexpr float kMostQuiet = 4, kNear = 384, kHalf = 0.5F;
  constexpr int32_t kQuietMs = 1000;
  if (hit.statue) return kPastAny;
  int32_t weight = hit.take;
  if (hit.tesla) weight = hit.threshold_scale <= 1 ? kPastAny : 2 * weight;
  const int32_t quiet = hit.now - pain.free_at - kQuietMs;
  if (quiet > 0)
    weight = part_of(weight, 1 + std::min(seconds(quiet), kMostQuiet) * (1 - kHalf * hit.skill));
  const float apart = sh::length(hit.at - hit.attacker_turns);
  if (!hit.tesla && apart < kNear)
    weight -= part_of(weight, (1 - apart / kNear) * (kHalf + kHalf * hit.skill));
  return weight;
}

void drain(RtcwPain& pain, const RtcwPainHit& hit) {
  constexpr float kSlowest = 7.5F, kPerSkill = 10;
  if (pain.sum_at == 0 || pain.sum <= 0) return;
  const float a_second = (1 + hit.skill) * (kSlowest + hit.attack_skill * kPerSkill);
  const auto drained = static_cast<int32_t>(a_second * seconds(hit.now - pain.sum_at));
  pain.sum = std::max(pain.sum - drained, 0);
}

}  // namespace

RtcwPainShown rtcw_cast_feels(RtcwPain& pain, const RtcwPainHit& hit, ge::core::Rng& rng) {
  constexpr float kShowsOver = 25, kStunsOver = 30;
  const float shows_over = hit.flame ? 1 : kShowsOver * hit.threshold_scale;
  const float stuns_over =
      hit.flame ? static_cast<float>(kPastAny) : kStunsOver * hit.threshold_scale;
  const int32_t weight = weigh(pain, hit);
  drain(pain, hit);
  pain.sum += weight;
  pain.sum_at = hit.now;
  RtcwPainShown shown;
  shown.shows = hit.statue || static_cast<float>(pain.sum) > shows_over;
  if (!shown.shows) return shown;
  shown.stunned =
      hit.statue || (static_cast<float>(weight) > stuns_over && ge::core::int_in(rng, 0, 1) != 0);
  pain.sum = pain.sum_at = 0;
  return shown;
}

}  // namespace shooters_edge::server
