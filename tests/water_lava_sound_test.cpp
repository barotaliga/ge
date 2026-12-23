// engine/water/lava_sound.hpp: a pool is louder near than far, wide than small, and heard on the
// side it lies; an ear inside it is under and hears no hiss; a burst is played where it happened,
// once, and what the lake did before the bed began is not; a blast outweighs a plop; the same lake
// sounds the same to the byte.
//
// ge:summary Tests for lava's sound: a pool heard, the ear inside it, the lake's events played
// ge:keywords test lava sound hear_lava lava_bed_update burst blast crack plunge crackle
// ge:skill water audio testing
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <vector>

#include "audio/meter.hpp"
#include "audio/synth.hpp"
#include "check.hpp"
#include "water/lava_sound.hpp"

namespace {

namespace a = ge::audio;
namespace gw = ge::water;

// A pool `half` m each way round the origin, its lava at 0 and 3 m deep.
gw::LavaPlace pool(double half) {
  return {.box = {-half, -half, half, half}, .level = 0, .floor = -3, .offset = {20, 20}};
}

std::vector<float> render(a::Synth& s, double seconds) {
  std::vector<float> out(2 * static_cast<size_t>(seconds * a::kRate));
  s.render(out.data(), static_cast<int>(out.size() / 2));
  return out;
}

std::vector<float> play(gw::LavaLake lake, const gw::LavaEar& ear, double seconds) {
  a::Synth s;
  gw::LavaBed bed = gw::make_lava_bed(0, 3);
  const gw::LavaPlace p = pool(12);
  std::vector<float> all;
  for (int k = 0; k < static_cast<int>(seconds * 30); ++k) {
    gw::step_lava(lake);
    gw::lava_bed_update(bed, s, lake, {&p, 1}, ear, 1.0f / 30);
    const std::vector<float> some = render(s, 1.0 / 30);
    all.insert(all.end(), some.begin(), some.end());
  }
  return all;
}

}  // namespace

TEST(a_pool_is_heard_by_its_nearness_its_width_and_its_side) {
  const gw::LavaLake lake = gw::make_lava({});
  const gw::LavaPlace wide = pool(12), small = pool(1);
  const auto at = [&](const gw::LavaPlace& p, double x, double y, double z, double heading = 0) {
    return gw::hear_lava(lake, {&p, 1}, {x, y, z, heading});
  };
  CHECK(at(wide, 14, 1.7, 0).level > 1.5 * at(wide, 40, 1.7, 0).level);
  CHECK(at(wide, 14, 1.7, 0).level > at(small, 3, 1.7, 0).level);
  // It lies to the west: on the left facing north, on the right facing south.
  CHECK(at(wide, 20, 1.7, 0).pan < -0.5);
  CHECK(at(wide, 20, 1.7, 0, 3.14159265).pan > 0.5);
  CHECK(at(wide, 0, 1.7, 0).under == 0);
  CHECK(at(wide, 0, -1, 0).under == 1);
  CHECK(at(wide, 0, -5, 0).under == 0);  // a cellar under it
  CHECK(gw::hear_lava(lake, {}, {}).level == 0);
  const auto out = gw::lava_targets(at(wide, 0, 1.7, 0), 1);
  const auto in = gw::lava_targets(at(wide, 0, -1, 0), 1);
  CHECK(in[gw::kLavaRumble].level > 0.9 * out[gw::kLavaRumble].level);
  CHECK(in[gw::kLavaHiss].level < 0.7 * out[gw::kLavaHiss].level);
}

TEST(what_the_lake_did_is_played_once_and_where_it_was) {
  gw::LavaLake lake = gw::make_lava({.temper = 0});
  const gw::LavaPlace p = pool(12);
  a::Synth quiet, loud;
  gw::LavaBed before = gw::make_lava_bed(0);
  gw::touch_lava(lake, {.x = 20, .z = 20, .radius = 0.5, .hit = true});
  CHECK(lake.happened > 0);
  gw::lava_bed_update(before, quiet, lake, {&p, 1}, {0, 1.7, 0, 0}, 1.0f / 60);
  CHECK(before.heard == lake.happened);
  // Another, at the bed's next frame: on the right of an ear to its west.
  gw::LavaBed bed = before;
  gw::touch_lava(lake, {.x = 28, .z = 20, .radius = 0.7, .hit = true});
  gw::lava_bed_update(bed, loud, lake, {&p, 1}, {4, 1.7, 0, 0}, 1.0f / 60);
  CHECK(bed.heard == lake.happened);
  const std::vector<float> got = render(loud, 0.5);
  double left = 0, right = 0;
  for (size_t i = 0; i + 1 < got.size(); i += 2) {
    left += double{got[i]} * got[i];
    right += double{got[i + 1]} * got[i + 1];
  }
  CHECK(right > 1.5 * left && left > 0);
}

TEST(a_blast_outweighs_a_plop) {
  const auto meter = [](double size) {
    a::Synth s;
    gw::play_lava_event(s, {.size = size, .seed = 5}, 2, 0);
    return a::measure(render(s, 1.5));
  };
  const a::Meter plop = meter(0.15), blast = meter(0.5);
  CHECK(blast.loudest_db > plop.loudest_db + 3);
  CHECK(blast.loudest_db < -3);
  CHECK(blast.centroid_hz < plop.centroid_hz);
}

TEST(the_same_lake_sounds_the_same) {
  const gw::LavaLake lake = gw::make_lava({});
  const std::vector<float> one = play(lake, {6, 1.7, 0, 0}, 2), two = play(lake, {6, 1.7, 0, 0}, 2);
  CHECK(one.size() == two.size() &&
        std::memcmp(one.data(), two.data(), one.size() * sizeof(float)) == 0);
  double peak = 0;
  for (const float v : one) peak = std::max(peak, std::fabs(double{v}));
  CHECK(peak > 0.02 && peak < 0.9);
}
