// engine/water/acid_sound.hpp: nothing is heard far from slime; flesh going in sears, and its
// hiss falls and darkens as it lies there; metal is quieter than flesh and stone quieter still; a
// bite twice as far is quieter and on its side; under the surface the hiss is dull; a big dome
// bursts lower, longer and louder than a small one; the same seed gives the same bytes.
//
// ge:summary Tests for the acid's sound: what is heard, the sear's fall, bursts, bites, repeats
// ge:keywords test slime acid sound hear_acid hiss sear burst bite muffle repeat
// ge:skill water audio testing
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

#include "audio/meter.hpp"
#include "audio/synth.hpp"
#include "check.hpp"
#include "water/acid_sound.hpp"

namespace {

namespace a = ge::audio;
namespace gw = ge::water;

gw::Contact body(double x, double z, double soaked, gw::Matter matter = gw::Matter::flesh) {
  gw::Contact c;
  c.id = 4;
  c.body = 0;
  c.x = x;
  c.z = z;
  c.depth = 0.5;
  c.matter = matter;
  c.soaked = soaked;
  c.entered = soaked == 0;
  return c;
}

std::vector<float> render(a::Synth& s, double seconds) {
  std::vector<float> out(2 * static_cast<size_t>(seconds * a::kRate));
  s.render(out.data(), static_cast<int>(out.size() / 2));
  return out;
}

a::Meter burst(double radius) {
  a::Synth s;
  ge::core::Rng rng = ge::core::make_rng(5);
  gw::play_acid_burst(s, rng, {}, 0, 0, 2, radius);
  return a::measure(render(s, 2));
}

std::string two(double x, double y) { return std::to_string(x) + " and " + std::to_string(y); }

}  // namespace

TEST(nothing_is_heard_far_from_slime) {
  const gw::AcidHearing h = gw::hear_acid({}, {});
  CHECK(h.simmer == 0 && h.bite == 0 && h.sear == 0);
  for (const a::LayerTarget& t : gw::acid_targets(h)) CHECK(t.level == 0);
  CHECK(gw::hear_acid({}, {.pool = 1}).simmer > gw::hear_acid({}, {.pool = 5}).simmer);
}

TEST(flesh_sears_going_in_and_sizzles_on) {
  const gw::Contact in = body(0, 2, 0), later = body(0, 2, 8);
  const gw::AcidHearing first = gw::hear_acid({&in, 1}, {}), held = gw::hear_acid({&later, 1}, {});
  CHECK_MSG(first.bite > 2 * held.bite && held.bite > 0, two(first.bite, held.bite));
  CHECK(first.sear > 0.2 && held.sear < 0.05f);
  CHECK(gw::acid_targets(first)[gw::kHiss].cutoff > gw::acid_targets(held)[gw::kHiss].cutoff);
}

TEST(metal_is_quieter_than_flesh_and_stone_than_metal) {
  const gw::Contact f = body(0, 2, 1), m = body(0, 2, 1, gw::Matter::metal),
                    s = body(0, 2, 1, gw::Matter::stone);
  const float bf = gw::hear_acid({&f, 1}, {}).bite, bm = gw::hear_acid({&m, 1}, {}).bite,
              bs = gw::hear_acid({&s, 1}, {}).bite;
  CHECK_MSG(bf > bm && bm > bs, two(bf, bm) + ", " + std::to_string(bs));
  CHECK(gw::hear_acid({&f, 1}, {}, 0.12).bite < 0.2f * bf);  // a tar hardly bites
}

TEST(a_bite_is_quieter_far_off_and_on_its_side) {
  const gw::Contact near = body(3, 0, 1), far = body(6, 0, 1);
  const gw::AcidHearing n = gw::hear_acid({&near, 1}, {}), f = gw::hear_acid({&far, 1}, {});
  CHECK_MSG(f.bite < 0.5f * n.bite, two(n.bite, f.bite));
  CHECK(n.pan > 0.5f);                                                    // facing +z, +x is right
  CHECK(gw::hear_acid({&near, 1}, {.heading = 3.14159265}).pan < -0.5f);  // turned about
}

TEST(under_the_slime_the_hiss_is_dull) {
  const gw::Contact c = body(0, 1, 0.5);
  const auto over = gw::acid_targets(gw::hear_acid({&c, 1}, {.pool = 0}));
  const auto under = gw::acid_targets(gw::hear_acid({&c, 1}, {.pool = 0, .under = 1}));
  CHECK(under[gw::kHiss].cutoff <= 501 && under[gw::kFizz].cutoff <= 501);
  CHECK(under[gw::kHiss].level < over[gw::kHiss].level);
  CHECK(under[gw::kBoil].level > over[gw::kBoil].level);
}

TEST(a_big_dome_bursts_lower_longer_and_louder) {
  const a::Meter small = burst(0.05), big = burst(0.35);
  CHECK_MSG(big.centroid_hz < small.centroid_hz, two(big.centroid_hz, small.centroid_hz));
  CHECK_MSG(big.length_s > small.length_s, two(big.length_s, small.length_s));
  CHECK_MSG(big.loudest_db > small.loudest_db + 4, two(big.loudest_db, small.loudest_db));
}

TEST(a_leap_in_is_heard_over_the_pool_and_repeats) {
  std::vector<float> out[2];
  for (std::vector<float>& o : out) {
    a::Synth s;
    gw::AcidBed bed = gw::make_acid_bed(0, 9);
    for (int i = 0; i < 120; ++i) {
      const gw::Contact c = body(0, 2, (i - 60) / 60.0);
      gw::acid_bed_update(bed, s, i < 60 ? std::span<const gw::Contact>{} : std::span(&c, 1),
                          {.pool = 1}, 1.0f / 60);
      const std::vector<float> chunk = render(s, 1.0 / 60);
      o.insert(o.end(), chunk.begin(), chunk.end());
    }
  }
  CHECK(out[0].size() == out[1].size());
  CHECK(std::memcmp(out[0].data(), out[1].data(), out[0].size() * sizeof(float)) == 0);
  const std::span<const float> all(out[0]);
  const a::Meter pool = a::measure(all.first(all.size() / 2)),
                 bite = a::measure(all.last(all.size() / 2));
  CHECK_MSG(pool.loudest_db > -60 && bite.loudest_db > pool.loudest_db + 8 &&
                bite.loudest_db < -8 && bite.peak_db < 0,
            two(pool.loudest_db, bite.loudest_db));
  CHECK_MSG(bite.centroid_hz > 2 * pool.centroid_hz, two(pool.centroid_hz, bite.centroid_hz));
}
