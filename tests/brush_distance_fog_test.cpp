// kits/brush/app/distance_fog.hpp: a material's fog words as a fog, its share by distance in both
// forms, which stages of a material take it, and what each view of a frame takes. No device: the
// shader's half is pictured by the look labs.
//
// ge:summary Test: distance fog by its words, its share, its stages, each view's
// ge:keywords test brush distance-fog fog_share distance_fog stage_takes_fog view_fog nofog
// ge:skill brush testing
#include <algorithm>
#include <cmath>
#include <string>

#include "brush/app/distance_fog.hpp"
#include "brush/material.hpp"
#include "check.hpp"

namespace {

namespace br = ge::brush;
namespace ba = ge::brush::app;

bool near(double a, double b) { return std::abs(a - b) < 1e-4 * std::max(1.0, std::abs(b)); }

TEST(a_materials_fog_words_make_a_linear_or_an_exponential_fog) {
  br::FogVars words;
  CHECK(!ba::distance_fog(words).on());
  words = {.set = true, .colour = {0.4f, 0.5f, 0.6f}, .value = 2700, .linear = true};
  const ba::DistanceFog far = ba::distance_fog(words);
  CHECK(far.form == ba::FogForm::linear && far.start == 0 && far.end == 2700);
  CHECK(far.colour[0] == 0.4f && far.colour[2] == 0.6f);
  words.linear = false;
  words.value = 0.001f;
  const ba::DistanceFog thick = ba::distance_fog(words);
  CHECK(thick.form == ba::FogForm::exponential && thick.density == 0.001f);
  words.value = 0;
  CHECK(!ba::distance_fog(words).on());
}

TEST(a_linear_fog_is_whole_at_its_end_and_an_exponential_one_never) {
  ba::DistanceFog fog;
  CHECK(ba::fog_share(fog, 1000) == 0);
  fog.form = ba::FogForm::linear;
  fog.start = 100;
  fog.end = 300;
  CHECK(ba::fog_share(fog, 50) == 0);
  CHECK(near(ba::fog_share(fog, 200), 0.5));
  CHECK(ba::fog_share(fog, 301) == 1);
  fog.form = ba::FogForm::exponential;
  fog.density = 0.001f;
  CHECK(ba::fog_share(fog, 0) == 0);
  CHECK(near(ba::fog_share(fog, 1000), 1 - std::exp(-1.0)));
  CHECK(ba::fog_share(fog, 5000) < 1);
}

TEST(linear_air_hides_the_sky_and_exponential_air_leaves_it_its_own_fog) {
  ba::FrameFog frame;
  CHECK(ba::view_fog(frame, false).draws_sky);
  frame.sky.form = ba::FogForm::exponential;
  CHECK(!ba::view_fog(frame, false).sky.on());  // only while the air has one
  frame.air.form = ba::FogForm::exponential;
  frame.air.density = 0.5f;
  CHECK(ba::view_fog(frame, false).sky.on());
  frame.sky = {};
  CHECK(!ba::view_fog(frame, false).sky.on());  // the air's never lies over the sky
  frame.air.form = ba::FogForm::linear;
  CHECK(!ba::view_fog(frame, false).draws_sky && ba::view_fog(frame, false).air.on());
}

TEST(a_sky_scene_has_the_sky_to_itself_in_a_fog_of_its_own) {
  ba::FrameFog frame;
  frame.air.form = ba::FogForm::exponential;
  frame.air.density = 0.5f;
  frame.scene.on = true;
  CHECK(!ba::view_fog(frame, false).draws_sky && ba::view_fog(frame, false).air.on());
  // No fog of its own: nothing in it is fogged, its sky neither.
  CHECK(ba::view_fog(frame, true).draws_sky);
  CHECK(!ba::view_fog(frame, true).air.on() && !ba::view_fog(frame, true).sky.on());
  frame.scene.fog.form = ba::FogForm::linear;
  frame.scene.fog.end = 512;
  const ba::ViewFog own = ba::view_fog(frame, true);
  CHECK(own.air.end == 512 && !own.sky.on());
  frame.sky.form = ba::FogForm::exponential;
  frame.sky.density = 0.1f;
  CHECK(ba::view_fog(frame, true).sky.density == 0.1f);
  frame.air.form = ba::FogForm::linear;
  CHECK(!ba::view_fog(frame, true).draws_sky);
}

TEST(a_material_without_fog_keeps_it_for_the_stages_that_ask) {
  br::Material m;
  m.stages.resize(2);
  m.stages[1].fog_on = true;
  CHECK(ba::stage_takes_fog(m, 0) && ba::stage_takes_fog(m, 1));
  m.no_fog = true;
  CHECK(!ba::stage_takes_fog(m, 0) && ba::stage_takes_fog(m, 1));
  CHECK(!ba::stage_takes_fog(m, 2));
}

}  // namespace
