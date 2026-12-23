// THE NOISE A MATERIAL'S SCRIPT NAMES: its tables hold what GNU's generator gives for the game's
// seed, whichever machine this runs on; the field passes through its points and blends between
// them; and a flickering light reads it.
//
// ge:summary The scripted noise: its tables' values, the field between its points, a flicker
// ge:keywords lattice-noise noise_at lattice_noise wave-noise flicker rgbgen permutation
// ge:skill brush testing
#include <cmath>

#include "brush/app/lattice_noise.hpp"
#include "brush/app/material_scene.hpp"
#include "check.hpp"

namespace ba = ge::brush::app;
namespace br = ge::brush;

TEST(the_noise_tables_are_the_seeds_own) {
  const ba::LatticeNoise& n = ba::lattice_noise();
  CHECK(n.value[0] == -0.562880099f && n.value[1] == -0.146895528f);
  CHECK(n.value[254] == -0.0953755379f && n.value[255] == -0.38692528f);
  CHECK(n.order[0] == 246 && n.order[1] == 230 && n.order[254] == 33 && n.order[255] == 79);
}

TEST(the_noise_goes_straight_from_point_to_point_and_repeats) {
  const float low = ba::noise_at(3, 4, 5, 6), high = ba::noise_at(3, 4, 5, 7);
  CHECK(low != high);
  CHECK(std::fabs(ba::noise_at(3, 4, 5, 6.25f) - (low * 0.75f + high * 0.25f)) < 1e-6f);
  CHECK(ba::noise_at(3, 4, 5, 6 + 256) == low && ba::noise_at(3 - 256, 4, 5, 6) == low);
  // At the origin the walk is order of order of order of order[0].
  const ba::LatticeNoise& n = ba::lattice_noise();
  CHECK(ba::noise_at(0, 0, 0, 0) == n.value[n.order[n.order[n.order[n.order[0]]]]]);
}

TEST(a_flickering_light_reads_the_noise_at_full_white) {
  br::Material m;
  br::Stage& s = m.stages.emplace_back();
  s.active = true;
  s.colour = br::ColourFrom::wave;
  s.colour_wave = {.cycle = br::Cycle::noise, .base = 0.75f, .amplitude = 0.25f, .frequency = 10};
  ba::MaterialLook look;
  look.light_scale = 0.5f;
  for (const float at_s : {0.0f, 1.0f, 2.37f}) {
    const float glow = 0.75f + 0.25f * ba::noise_at(0, 0, 0, at_s * 10);
    CHECK(ba::fill_stage(m, 0, at_s, look).add[0] == float(int(255.0f * glow)));
  }
}
