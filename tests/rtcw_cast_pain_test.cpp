// Tests: when Return to Castle Wolfenstein's characters show pain
// (games/shooters_edge/games/rtcw/server/rtcw_cast_pain.hpp).
//
// ge:summary Tests of hits summed into pain shown: thresholds, draining, quiet, near, stuns
// ge:keywords rtcw cast pain damage-quota stunned threshold
// ge:skill shooter testing
#include <string>

#include "check.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_pain.hpp"

namespace {

namespace sv = shooters_edge::server;

// A hit of 20 far from the middle of the map, as it is free to show pain again.
sv::RtcwPainHit hit_of(int32_t take, int32_t now = 5000) {
  sv::RtcwPainHit h;
  h.now = now;
  h.take = take;
  h.at = {2000, 0, 0};
  return h;
}
sv::RtcwPain rested(int32_t since) {
  sv::RtcwPain p;
  p.free_at = since;
  return p;
}
bool shows(sv::RtcwPain p, const sv::RtcwPainHit& h) {
  ge::core::Rng rng = ge::core::make_rng(1);
  return sv::rtcw_cast_feels(p, h, rng).shows;
}

}  // namespace

TEST(one_hit_against_the_threshold) {
  struct Row {
    const char* what;
    int32_t take, free_at;
    bool shows;
    void (*set)(sv::RtcwPainHit&);
  };
  const auto plain = [](sv::RtcwPainHit&) {};
  const Row rows[] = {
      {"at the threshold", 25, 5000, false, plain},
      {"over it", 26, 5000, true, plain},
      {"a tough one", 40, 5000, false, [](sv::RtcwPainHit& h) { h.threshold_scale = 2; }},
      {"two seconds quiet doubles it", 13, 3000, true, plain},
      {"half of that when hardest", 17, 3000, false, [](sv::RtcwPainHit& h) { h.skill = 1; }},
      {"near the middle", 40, 5000, false, [](sv::RtcwPainHit& h) { h.at = {10, 0, 0}; }},
      {"the tesla's anywhere", 1, 5000, true,
       [](sv::RtcwPainHit& h) {
         h.tesla = true;
         h.at = {10, 0, 0};
       }},
      {"the tesla on a tough one", 25, 5000, false,
       [](sv::RtcwPainHit& h) {
         h.tesla = true;
         h.threshold_scale = 2;
       }},
      {"fire", 2, 5000, true, [](sv::RtcwPainHit& h) { h.flame = true; }},
      {"a statue", 0, 5000, true, [](sv::RtcwPainHit& h) { h.statue = true; }},
  };
  for (const Row& r : rows) {
    sv::RtcwPainHit h = hit_of(r.take);
    r.set(h);
    CHECK_MSG(shows(rested(r.free_at), h) == r.shows, std::string(r.what));
  }
}

TEST(hits_add_up_and_drain) {
  ge::core::Rng rng = ge::core::make_rng(1);
  sv::RtcwPain p = rested(5000);
  CHECK(!sv::rtcw_cast_feels(p, hit_of(20), rng).shows && p.sum == 20);
  sv::RtcwPain later = p;
  CHECK(sv::rtcw_cast_feels(p, hit_of(20, 5500), rng).shows);
  CHECK(p.sum == 0 && p.sum_at == 0);
  // 7.5 a second drains; a second and a half on the hits still weigh what they took
  CHECK(!sv::rtcw_cast_feels(later, hit_of(10, 6000), rng).shows && later.sum == 23);
}

TEST(stuns) {
  int stunned = 0;
  constexpr int kTries = 200;
  ge::core::Rng rng = ge::core::make_rng(7);
  for (int i = 0; i < kTries; ++i) {
    sv::RtcwPain p = rested(5000);
    stunned += sv::rtcw_cast_feels(p, hit_of(31), rng).stunned ? 1 : 0;
    p = rested(5000);
    CHECK(!sv::rtcw_cast_feels(p, hit_of(30), rng).stunned);
    sv::RtcwPainHit fire = hit_of(90);
    fire.flame = true;
    p = rested(5000);
    CHECK(!sv::rtcw_cast_feels(p, fire, rng).stunned);
  }
  CHECK(stunned > kTries / 3 && stunned < 2 * kTries / 3);
}
