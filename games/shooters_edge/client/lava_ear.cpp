// The lava's beds and events on a map (lava_ear.hpp).
//
// ge:summary hear_lava_world, lava_through, hush_lava
// ge:keywords lava-ear lava sound wall-between far-fade pause
// ge:skill audio shooter water
// ge:test tests/shooters_edge_lava_ear_test.cpp
#include "shooters_edge/client/lava_ear.hpp"

#include <algorithm>
#include <cmath>

#include "audio/faders.hpp"
#include "brush/survey.hpp"
#include "shooters_edge/client/acid_ear.hpp"
#include "shooters_edge/client/room_ear.hpp"

namespace shooters_edge::client {

namespace {

constexpr double kReachM = 32;    // a pool past this is not heard
constexpr double kFadeM = 14;     // the last of the way there it fades over
constexpr double kBehind = 0.4;   // what a wall lets through
constexpr double kPauseS = 0.12;  // a clock that stands this long is a pause
constexpr double kGlideS = 0.35;  // a corner turned opens the sound over this long

}  // namespace

double lava_through(const ge::brush::Map& map, std::span<const AcidPool> pools,
                    const double eye[3]) {
  const PoolSound s = pool_sound(map, pools, ge::brush::Cell::lava, eye, kReachM);
  const double near = std::clamp((kReachM - s.distance) / kFadeM, 0.0, 1.0);
  return near * (s.behind ? kBehind : 1);
}

void hear_lava_world(LavaEars& ears, ge::audio::Synth& synth, const LavaHeard& h) {
  if (ears.synth != &synth) {
    hush_lava(ears);
    ears.synth = &synth;
  }
  while (ears.beds.size() < h.lakes.size())
    ears.beds.push_back(
        ge::water::make_lava_bed(ge::audio::kBusEffects, uint32_t(ears.beds.size()) + 1));
  const double step = h.now_s - ears.now_s;
  const bool jumped = step < 0 || step >= 0.5;  // a recording sought in, the first frame
  ears.now_s = h.now_s;
  if (jumped || h.now_s - ears.probe_s >= kProbeEveryS) {
    ears.probe_s = h.now_s;
    ears.want = h.map != nullptr ? lava_through(*h.map, h.pools, h.eye) : 0;
  }
  // The clock standing: the same frame again; long enough, a pause.
  ears.still_s = step == 0 ? ears.still_s + h.dt : 0;
  if (step == 0 && ears.still_s <= kPauseS) return;
  const double dt = step > 0 && !jumped ? step : 0;
  ears.gain =
      jumped ? ears.want : ears.gain + (ears.want - ears.gain) * std::min(1.0, dt / kGlideS);
  ge::water::LavaEar ear;
  ear.x = h.eye[0], ear.y = h.eye[1], ear.z = h.eye[2];
  ear.heading = h.heading;
  const double gain = step == 0 ? 0 : ears.gain * double(h.level);
  for (size_t i = 0; i < h.lakes.size(); ++i) {
    if (h.lakes[i].lake == nullptr) continue;
    if (jumped) ears.beds[i].started = false;  // what the lake did meanwhile is not played at once
    ge::water::lava_bed_update(ears.beds[i], synth, *h.lakes[i].lake, h.lakes[i].places, ear,
                               float(dt), float(gain));
  }
}

void hush_lava(LavaEars& ears) {
  if (ears.synth == nullptr) return;
  for (ge::water::LavaBed& bed : ears.beds) ge::audio::rack_stop(bed.rack, *ears.synth);
  ears = {};
}

}  // namespace shooters_edge::client
