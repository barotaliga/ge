// The acid's bed and bursts on a map (acid_ear.hpp).
//
// ge:summary hear_acid_world, slime_distance, hush_acid
// ge:keywords acid-ear slime sound pool-distance simmer
// ge:skill audio shooter water
// ge:test tests/shooters_edge_acid_ear_test.cpp
#include "shooters_edge/client/acid_ear.hpp"

#include <algorithm>
#include <cmath>

#include "audio/faders.hpp"
#include "brush/survey.hpp"
#include "shooters_edge/client/room_ear.hpp"

namespace shooters_edge::client {

namespace {

constexpr double kReachM = 10;    // a pool past this is not heard (its simmer is gone by then)
constexpr double kStepM = 1.25;   // the places over a pool looked at
constexpr double kBehind = 1.5;   // a pool behind a wall sounds this much farther
constexpr double kUnderM = 0.5;   // this deep the ear is wholly under
constexpr double kPauseS = 0.12;  // a clock that stands this long is a pause

bool slime_at(const ge::brush::Map& map, double x, double y, double z) {
  const float p[3] = {float(x / ge::brush::kUnitM), float(z / ge::brush::kUnitM),
                      float(y / ge::brush::kUnitM)};
  return ge::brush::cell_at(map, p) == ge::brush::Cell::slime;
}

}  // namespace

double slime_distance(const ge::brush::Map& map, std::span<const AcidPool> pools,
                      const double eye[3]) {
  double best = 1e9, at[3] = {0, 0, 0};
  for (const AcidPool& p : pools) {
    const double dy = eye[1] - p.level;
    if (dy < 0 && eye[1] > p.floor && slime_at(map, eye[0], eye[1], eye[2])) return 0;
    if (std::abs(dy) >= std::min(best, kReachM)) continue;
    // Every place of a grid round the ear that lies over the pool, and its nearest edge.
    const auto look = [&](double x, double z) {
      const double d = std::hypot(x - eye[0], dy, z - eye[2]);
      if (d >= best || d > kReachM || !slime_at(map, x, p.level - 0.05, z)) return;
      best = d;
      at[0] = x, at[1] = p.level + 0.05, at[2] = z;
    };
    look(std::clamp(eye[0], p.box[0] + 0.05, p.box[2] - 0.05),
         std::clamp(eye[2], p.box[1] + 0.05, p.box[3] - 0.05));
    const int n = int(kReachM / kStepM);
    for (int i = -n; i <= n; ++i)
      for (int j = -n; j <= n; ++j) {
        const double x = eye[0] + i * kStepM, z = eye[2] + j * kStepM;
        if (x > p.box[0] && x < p.box[2] && z > p.box[1] && z < p.box[3]) look(x, z);
      }
  }
  if (best > kReachM) return 1e9;
  const double way[3] = {(at[0] - eye[0]) / std::max(best, 1e-6),
                         (at[1] - eye[1]) / std::max(best, 1e-6),
                         (at[2] - eye[2]) / std::max(best, 1e-6)};
  const ge::audio::RayHit hit = bsp_ray(map, eye, way, best);
  return hit.hit && hit.distance_m < best - 0.2 ? best * kBehind : best;
}

void hear_acid_world(AcidEars& ears, ge::audio::Synth& synth, const AcidHeard& h) {
  if (ears.synth != &synth) {
    hush_acid(ears);
    ears.bed = ge::water::make_acid_bed(ge::audio::kBusEffects);
    ears.synth = &synth;
  }
  const double step = h.now_s - ears.now_s;
  ears.now_s = h.now_s;
  if (h.now_s < ears.probe_s || h.now_s - ears.probe_s >= kProbeEveryS) {
    ears.probe_s = h.now_s;
    ears.pool = h.map != nullptr ? slime_distance(*h.map, h.pools, h.eye) : 1e9;
  }
  ge::water::AcidEar ear;
  ear.x = h.eye[0], ear.y = h.eye[1], ear.z = h.eye[2];
  ear.heading = h.heading;
  ear.pool = ears.pool;
  if (ears.pool <= 0)
    for (const AcidPool& p : h.pools)
      if (h.eye[1] < p.level && h.eye[1] > p.floor && h.eye[0] > p.box[0] && h.eye[0] < p.box[2] &&
          h.eye[2] > p.box[1] && h.eye[2] < p.box[3])
        ear.under = std::clamp((p.level - h.eye[1]) / kUnderM, 0.0, 1.0);
  // The clock standing: the same frame again, whose bites have been heard; long enough, a pause.
  ears.still_s = step == 0 ? ears.still_s + h.dt : 0;
  if (step == 0 && ears.still_s <= kPauseS) return;
  if (step == 0) {
    ge::water::acid_bed_update(ears.bed, synth, {}, ear, 0, h.acid, 0);
    return;
  }
  const double dt = step > 0 && step < 0.5 ? step : 0;  // else a jump in a recording
  ge::water::acid_bed_update(ears.bed, synth, h.contacts, ear, float(dt), h.acid, h.level);
  if (dt <= 0) return;
  for (const AcidBurst& b : h.bursts)
    ge::water::play_acid_burst(synth, ears.rng, ear, b.at[0], b.at[1], b.at[2], b.radius,
                               ge::audio::kBusEffects, h.level);
}

void hush_acid(AcidEars& ears) {
  if (ears.synth == nullptr) return;
  ge::audio::rack_stop(ears.bed.rack, *ears.synth);
  ears = {};
}

}  // namespace shooters_edge::client
