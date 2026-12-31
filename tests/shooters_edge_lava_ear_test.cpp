// games/shooters_edge/client/sound/lava_ear.hpp: a lake heard on a map: loud beside it, quieter
// past a wall, gone out of hearing; a paused clock falls silent, a jump in a recording plays none
// of what the lake did meanwhile, and hushing tears the beds down.
//
// ge:summary Tests for the lava heard on a map: near, behind a wall, far, a pause, the hush
// ge:keywords test lava_ear lava_through hear_lava_world hush_lava pause rumble
// ge:skill audio shooter testing
#include <cmath>
#include <string>
#include <vector>

#include "audio/meter.hpp"
#include "bsp/map.hpp"
#include "check.hpp"
#include "shooters_edge/client/sound/lava_ear.hpp"

namespace {

namespace a = ge::audio;
namespace br = ge::bsp;
namespace cl = shooters_edge::client;
namespace w = ge::water;

// Lava under z = 0 everywhere, air over it; a slab of wall x 0..16 units standing in the air.
br::Map lake_map() {
  br::Map m;
  m.family = br::Family::v29;
  br::Plane up, west, east;
  up.n[2] = 1, up.type = 2;
  west.n[0] = 1, west.type = 0;
  east.n[0] = 1, east.d = 16, east.type = 0;
  m.planes = {up, west, east};
  br::Leaf solid, air, lava;
  solid.contents = -2, air.contents = -1, lava.contents = -5;
  m.leaves = {solid, air, lava};
  m.nodes.resize(3);
  m.nodes[0] = {0, {1, -3}};
  m.nodes[1] = {1, {2, -2}};
  m.nodes[2] = {2, {-2, -1}};
  m.models.resize(1);
  return m;
}

cl::AcidPool pool(float x0, float x1) {
  return {.body = 0, .box = {x0, -20, x1, 20}, .level = 0, .floor = -5};
}

struct Stage {
  br::Map map = lake_map();
  cl::AcidPool west = pool(-20, -1);
  w::LavaLake lake = w::make_lava({});
  std::vector<cl::LavaHeardLake> lakes;
  cl::LavaHeard h;
  a::Synth synth{1};
  cl::LavaEars ears;
  Stage() {
    lakes.push_back({&lake, {{.box = {-20, -20, -1, 20}, .level = 0, .floor = -5}}});
    h.map = &map;
    h.pools = {&west, 1};
    h.lakes = lakes;
    h.eye[0] = -5, h.eye[1] = 1.6;
  }
  a::Meter heard(double from, double seconds, bool runs = true) {
    std::vector<float> out;
    for (int i = 0; i < int(seconds * 60); ++i) {
      h.dt = 1.0 / 60;
      h.now_s = runs ? from + i * h.dt : from;
      if (runs && i % 2 == 0) w::step_lava(lake);
      cl::hear_lava_world(ears, synth, h);
      std::vector<float> chunk(2 * size_t(a::kRate / 60));
      synth.render(chunk.data(), a::kRate / 60);
      out.insert(out.end(), chunk.begin(), chunk.end());
    }
    return a::measure(std::span<const float>(out).last(out.size() / 2));
  }
};

}  // namespace

TEST(a_wall_and_the_distance_take_the_lavas_sound) {
  Stage s;
  const double over[3] = {-5, 2, 0}, high[3] = {-5, 40, 0}, far[3] = {-5, 25, 0};
  CHECK(cl::lava_through(s.map, {&s.west, 1}, over) == 1);
  CHECK(cl::lava_through(s.map, {&s.west, 1}, high) == 0);
  const double fades = cl::lava_through(s.map, {&s.west, 1}, far);
  CHECK(fades > 0.3 && fades < 0.7);
  const cl::AcidPool east = pool(1, 20);
  const double by[3] = {-1, 0.5, 0};  // the slab between
  const double walled = cl::lava_through(s.map, {&east, 1}, by);
  CHECK(walled > 0.2 && walled < 0.6);
  CHECK(cl::lava_through(s.map, {}, over) == 0);
}

TEST(a_lake_rumbles_pauses_and_hushes) {
  Stage s;
  const a::Meter runs = s.heard(1, 1);
  CHECK_MSG(runs.loudest_db > -60, std::to_string(runs.loudest_db) + " dB beside it");
  const a::Meter paused = s.heard(2, 3, false);
  CHECK_MSG(paused.loudest_db < runs.loudest_db - 20,
            std::to_string(paused.loudest_db) + " dB on a paused clock");
  s.heard(6, 0.5);
  cl::hush_lava(s.ears);
  CHECK(s.ears.synth == nullptr && s.ears.beds.empty());
  std::vector<float> after(size_t{4} * a::kRate);
  s.synth.render(after.data(), 2 * a::kRate);
  const a::Meter end = a::measure(std::span<const float>(after).last(size_t(a::kRate)));
  CHECK_MSG(end.loudest_db < -90, std::to_string(end.loudest_db) + " dB after the hush");
  cl::hush_lava(s.ears);  // again is nothing
}

TEST(a_jump_in_a_recording_plays_none_of_what_happened_meanwhile) {
  Stage s;
  s.heard(1, 0.5);
  w::LavaTouch blow{.x = 3, .z = 3, .radius = 0.5, .hit = true};
  w::touch_lava(s.lake, blow);
  CHECK(s.ears.beds[0].heard < s.lake.happened);
  s.h.now_s = 60, s.h.dt = 1.0 / 60;
  cl::hear_lava_world(s.ears, s.synth, s.h);
  CHECK(s.ears.beds[0].heard == s.lake.happened);
}
