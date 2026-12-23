// kits/brush/app/distance_fog.hpp: a material's fog words as a fog, its share by distance in both
// forms, which stages of a material take it, and what each view of a frame takes. No device: the
// shader's half is pictured by the look labs.
//
// ge:summary Test: distance fog by its words, its share, its stages, each view's
// ge:keywords test brush flat_distance_fog distance-fog
// ge:keywords fog_share distance_fog stage_takes_fog view_fog nofog
// ge:skill brush testing
#include <algorithm>
#include <cmath>
#include <string>

#include "brush/app/distance_fog.hpp"
#include "brush/map.hpp"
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

TEST(the_air_lies_over_a_sky_with_no_fog_of_its_own_when_the_frame_asks) {
  ba::FrameFog frame;
  frame.air_over_sky = true;
  frame.air = {ba::FogForm::exponential, {0.1f, 0.1f, 0.1f}, 0, 0, 0.001f};
  ba::ViewFog view = ba::view_fog(frame, false);
  CHECK(view.sky.density == 0.001f && !view.sky_near);
  CHECK(near(ba::sky_share(view, 2000), 1 - std::exp(-2.0)));  // by how far off its clouds hang
  CHECK(near(ba::flat_distance_fog(frame, 1, 2000).sky, 1 - std::exp(-2.0)));
  // A scene behind the map with no fog of its own keeps its sky clear, one with some does not
  // (below).
  frame.scene.on = true;
  CHECK(!ba::view_fog(frame, true).sky.on());
  // A scene of near and far fog under exponential air: its sky lies in the air.
  frame.scene.fog = {ba::FogForm::linear, {}, 100, 200, 0};
  CHECK(ba::view_fog(frame, true).sky.density == 0.001f);
  frame.scene = {};
  // The sky's own fog stands in the air's place, on its small cube.
  frame.sky = {ba::FogForm::exponential, {}, 0, 0, 0.1f};
  view = ba::view_fog(frame, false);
  CHECK(view.sky.density == 0.1f && view.sky_near);
  CHECK(near(ba::sky_share(view, 2000), 1 - std::exp(-0.8)));
  frame.air.form = ba::FogForm::linear;  // hidden whole
  CHECK(ba::sky_share(ba::view_fog(frame, false), 2000) == 1);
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

TEST(the_other_looks_take_the_nearest_flat_fog) {
  ba::FrameFog frame;
  CHECK(ba::flat_distance_fog(frame, 2).density == 0);
  const auto share = [](const ge::render::FlatFog& f, double units) {
    const double t = std::max(f.density * units * br::kUnitM - f.bias, 0.0);
    return 1 - std::exp(-t * t);
  };
  frame.air = {ba::FogForm::linear, {0.25f, 0.1f, 1}, 500, 2500, 0};
  const ge::render::FlatFog flat = ba::flat_distance_fog(frame, 2);
  CHECK(std::abs(share(flat, 1500) - 0.5) < 1e-6 && std::abs(share(flat, 2300) - 0.9) < 1e-6);
  CHECK(share(flat, 400) < 0.01 && flat.sky == 1);
  // the colour as the display brightens it, no further than its white
  CHECK(std::abs(flat.colour[0] - 0.214) < 0.001 && flat.colour[2] == 1);
  frame.air = {ba::FogForm::exponential, {0.1f, 0.1f, 0.1f}, 0, 0, 0.001f};
  const ge::render::FlatFog thin = ba::flat_distance_fog(frame, 1);
  CHECK(std::abs(share(thin, std::log(2.0) / 0.001) - 0.5) < 1e-4);
  CHECK(thin.sky == 0);  // the sky has no fog of its own
  // A sky with one stands in it, but behind a scene that has none it is clear (view_fog).
  frame.sky = {ba::FogForm::exponential, {0.1f, 0.1f, 0.1f}, 0, 0, 1};
  CHECK(ba::flat_distance_fog(frame, 1).sky > 0.99);
  frame.scene.on = true;
  CHECK(ba::flat_distance_fog(frame, 1).sky == 0);
  frame.scene.fog = frame.sky;
  CHECK(ba::flat_distance_fog(frame, 1).sky > 0.99);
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
