// games/shooters_edge/client/acid_ear.hpp: how far the ear is from a map's slime (0 in it, its
// height over it, farther behind a wall, out of reach none); a pool near by simmers and what it
// eats is louder; a paused clock falls silent and hushing tears the bed down.
//
// ge:summary Tests for the slime heard on a map: its distance, the bed, a pause, the hush
// ge:keywords test acid_ear slime_distance hear_acid_world hush_acid pause simmer
// ge:skill audio shooter testing
#include <cmath>
#include <string>
#include <vector>

#include "audio/meter.hpp"
#include "brush/map.hpp"
#include "check.hpp"
#include "shooters_edge/client/acid_ear.hpp"

namespace {

namespace a = ge::audio;
namespace br = ge::brush;
namespace cl = shooters_edge::client;

const double kM = br::kUnitM;

// Slime under z = 0 everywhere, air over it; a slab of wall x 0..16 units standing in the air.
br::Map pool_map() {
  br::Map m;
  m.family = br::Family::v29;
  br::Plane up, west, east;
  up.n[2] = 1, up.type = 2;
  west.n[0] = 1, west.type = 0;
  east.n[0] = 1, east.d = 16, east.type = 0;
  m.planes = {up, west, east};
  br::Leaf solid, air, slime;
  solid.contents = -2, air.contents = -1, slime.contents = -4;
  m.leaves = {solid, air, slime};
  m.nodes.resize(3);
  m.nodes[0] = {0, {1, -3}};   // over the surface, or the slime
  m.nodes[1] = {1, {2, -2}};   // past the slab's west face, or air
  m.nodes[2] = {2, {-2, -1}};  // past its east face air, or the slab
  m.models.resize(1);
  return m;
}

cl::AcidPool pool(float x0, float x1) {
  return {.body = 0, .box = {x0, -20, x1, 20}, .level = 0, .floor = -5};
}

a::Meter heard(a::Synth& s, cl::AcidEars& ears, cl::AcidHeard h, double from, double seconds,
               bool runs = true) {
  std::vector<float> out;
  for (int i = 0; i < int(seconds * 60); ++i) {
    h.dt = 1.0 / 60;
    h.now_s = runs ? from + i * h.dt : from;
    cl::hear_acid_world(ears, s, h);
    std::vector<float> chunk(2 * size_t(a::kRate / 60));
    s.render(chunk.data(), a::kRate / 60);
    out.insert(out.end(), chunk.begin(), chunk.end());
  }
  return a::measure(std::span<const float>(out).last(out.size() / 2));
}

}  // namespace

TEST(the_ear_finds_the_nearest_slime) {
  const br::Map m = pool_map();
  const cl::AcidPool west = pool(-20, -1), east = pool(1, 20);
  const double over[3] = {-5, 2, 0}, in[3] = {-5, -1, 0}, high[3] = {-5, 40, 0};
  CHECK(std::fabs(cl::slime_distance(m, {&west, 1}, over) - 2) < 0.1);
  CHECK(cl::slime_distance(m, {&west, 1}, in) == 0);
  CHECK(cl::slime_distance(m, {&west, 1}, high) > 1e8);
  CHECK(cl::slime_distance(m, {}, over) > 1e8);
  // The same way off, the slab between.
  const double by[3] = {-1, 0.5, 0};
  const double far = std::hypot(2.05, 0.5);
  const double d = cl::slime_distance(m, {&east, 1}, by);
  CHECK_MSG(d > 1.3 * far, std::to_string(d) + " m, straight " + std::to_string(far));
}

TEST(a_pool_simmers_eats_pauses_and_hushes) {
  const br::Map m = pool_map();
  const cl::AcidPool west = pool(-20, -1);
  a::Synth s(1);
  cl::AcidEars ears;
  cl::AcidHeard h;
  h.map = &m;
  h.pools = {&west, 1};
  h.eye[0] = -5, h.eye[1] = 1.6;
  const a::Meter simmer = heard(s, ears, h, 1, 1);
  ge::water::Contact c;
  c.id = 2, c.body = 0, c.x = -5, c.z = 1.5, c.depth = 0.5, c.soaked = 0.2;
  h.contacts = {&c, 1};
  const a::Meter eats = heard(s, ears, h, 2, 1);
  const a::Meter paused = heard(s, ears, h, 3, 2, false);
  CHECK_MSG(simmer.loudest_db > -70 && eats.loudest_db > simmer.loudest_db + 6,
            std::to_string(simmer.loudest_db) + " then " + std::to_string(eats.loudest_db) + " dB");
  CHECK_MSG(paused.loudest_db < simmer.loudest_db - 20,
            std::to_string(paused.loudest_db) + " dB on a paused clock");
  heard(s, ears, h, 6, 0.5);
  cl::hush_acid(ears);
  CHECK(ears.synth == nullptr);
  std::vector<float> after(2 * a::kRate);
  s.render(after.data(), a::kRate);
  const a::Meter end = a::measure(std::span<const float>(after).last(size_t(a::kRate)));
  CHECK_MSG(end.loudest_db < -90, std::to_string(end.loudest_db) + " dB after the hush");
  cl::hush_acid(ears);  // again is nothing
}
