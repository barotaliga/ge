// See crowd.hpp.
//
// ge:summary How much a corpse would be missed, whose place is given up, who is stepped coarser
// ge:keywords ragdoll corpse crowd budget evict substeps
// ge:skill assets
// ge:test tests/ragdoll_crowd_test.cpp
#include "ragdoll/crowd.hpp"

#include <algorithm>

namespace ge::ragdoll {

namespace {

constexpr double kNear = 12;       // heights from the eye: every detail of a fall shows
constexpr double kFar = 36;        // and past this only that it falls
constexpr double kUnseen = 1.0 / 16;
constexpr double kStill = 0.25;
constexpr double kOldS = 6;        // the age at which half the interest is gone

double missed(const Lying& l) {
  return (l.seen ? 1 : kUnseen) * (l.resting ? kStill : 1) /
         ((1 + std::max(l.age, 0.0) / kOldS) * (1 + std::max(l.away, 0.0) / kNear));
}

int32_t wanted(const Lying& l) {
  if (!l.used || l.resting) return 0;
  if (!l.seen || l.away > kFar) return kCoarseSteps;
  return l.away > kNear ? kFineSteps / 2 : kFineSteps;
}

}  // namespace

int32_t room_for(std::span<const Lying> places) {
  int32_t least = -1;
  for (size_t i = 0; i < places.size(); ++i) {
    if (!places[i].used) return static_cast<int32_t>(i);
    if (least < 0 || missed(places[i]) < missed(places[static_cast<size_t>(least)]))
      least = static_cast<int32_t>(i);
  }
  return least;
}

void share_steps(std::span<const Lying> places, int32_t budget, std::span<int32_t> small) {
  const size_t n = std::min(places.size(), small.size());
  int32_t sum = 0;
  for (size_t i = 0; i < n; ++i) {
    small[i] = wanted(places[i]);
    sum += small[i];
  }
  // Coarser, the least missed first, one halving each time round.
  while (sum > budget) {
    size_t least = n;
    for (size_t i = 0; i < n; ++i)
      if (small[i] > kCoarseSteps && (least == n || missed(places[i]) * small[least] <
                                                        missed(places[least]) * small[i]))
        least = i;
    if (least == n) break;
    sum -= small[least] / 2;
    small[least] /= 2;
  }
  // Then those nobody sees wait, the longest dead first: a new body must leave the place it died.
  while (sum > budget) {
    size_t least = n;
    for (size_t i = 0; i < n; ++i)
      if (small[i] > 0 && !places[i].seen &&
          (least == n || places[i].age > places[least].age))
        least = i;
    if (least == n) break;
    sum -= small[least];
    small[least] = 0;
  }
}

}  // namespace ge::ragdoll
