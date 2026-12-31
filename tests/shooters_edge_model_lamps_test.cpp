// Tests: the map's lamps on a model (games/shooters_edge/client/figures/model_lamps.hpp): a lamp
// within reach pulls the model's light toward it and takes its share of the floor light (at most
// kLampMost); a lamp out of reach, behind a wall, a moment's light or one throwing no figure's
// shadow gives none; the shade keeps the lit side as bright as the classic split and leaves the
// side turned away the bounce alone; with no share the classic's shade unchanged; every light the
// map placed shades a model, a fill light (no source seen) too, a glowing pool's not.
//
// ge:summary Tests: the map's lamps on a model: the share, the way, the self-shading split
// ge:keywords test model-light self-shadow lamps_on_model shade_by_lamps bounce
// ge:skill render shooter testing
// ge:test tests/shooters_edge_model_lamps_test.cpp
#include <cmath>
#include <vector>

#include "bsp/map.hpp"
#include "check.hpp"
#include "shooters_edge/client/figures/model_lamps.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace ba = ge::bsp::app;

// A torch of value 200 at `x` m along +x of the origin, 1 m up: reach 1.5 times its light's end.
ba::GpuLight torch(double x) {
  ba::GpuLight g{};
  const double end = 200 * ge::bsp::kUnitM;
  g.pos[0] = float(x);
  g.pos[1] = 1;
  g.pos[3] = float(1.5 * end);
  g.colour[0] = g.colour[1] = g.colour[2] = 1;
  g.more[2] = 1;
  return g;
}

const double kMid[3] = {0, 1, 0};

TEST(a_near_lamp_pulls_the_light_toward_it_and_takes_its_share) {
  const std::vector<ba::GpuLight> lamps{torch(2)};
  // 2 m is 80 units: the torch gives (200 - 80) / 255 there.
  const cl::LampsOnModel on = cl::lamps_on_model(lamps, kMid, 1.0, nullptr);
  CHECK(std::abs(on.share - 120.0 / 255) < 1e-6);
  CHECK(std::abs(on.toward[0] - 1) < 1e-9);
  const cl::LampsOnModel dim = cl::lamps_on_model(lamps, kMid, 0.1, nullptr);
  CHECK(dim.share == cl::kLampMost);
}

TEST(no_share_from_a_far_lamp_a_wall_a_moment_or_a_lamp_throwing_no_shadow) {
  CHECK(cl::lamps_on_model(std::vector{torch(6)}, kMid, 1.0, nullptr).share == 0);
  const cl::LampClear wall = [](const double*, const double*) { return false; };
  CHECK(cl::lamps_on_model(std::vector{torch(2)}, kMid, 1.0, wall).share == 0);
  ba::GpuLight moment = torch(2);
  moment.info[2] = 1;
  CHECK(cl::lamps_on_model(std::vector{moment}, kMid, 1.0, nullptr).share == 0);
  ba::GpuLight none = torch(2);
  none.more[2] = 0;
  CHECK(cl::lamps_on_model(std::vector{none}, kMid, 1.0, nullptr).share == 0);
}

TEST(the_lit_side_keeps_its_light_and_the_far_side_the_bounce) {
  cl::LampsOnModel on;
  on.share = 0.8;
  on.toward[0] = 1;
  const float l[3] = {1, 1, 1}, up[3] = {0, 1, 0};
  const cl::ModelShade s = cl::shade_by_lamps(on, l, 0.75f, 0.6f, up);
  // The far side (turned from the lamp and from above): the ambient alone, the classic's left of
  // it and the lamps' bounce, under the classic's 0.75.
  CHECK(std::abs(s.ambient[0] - (0.75f * 0.2f + float(cl::kLampBounce) * 1.35f * 0.8f)) < 1e-5f);
  CHECK(s.ambient[0] < 0.75f * 0.75f);
  // The side toward the lamp: about the classic's lit side.
  const float toward = s.ambient[0] + s.shade[0] * s.dir[0];
  CHECK(std::abs(toward - 1.35f) < 0.15f);
  CHECK(s.dir[0] > 0.8f);
  // Its own shadow: the lamps' part of the shade, (1 - bounce) * 1.35 * 0.8 against 0.6 * 0.2 left
  // of the classic's.
  const float lamps = (1 - float(cl::kLampBounce)) * 1.35f * 0.8f;
  CHECK(std::abs(s.self_shadow - lamps / (lamps + 0.6f * 0.2f)) < 1e-5f);
}

TEST(a_fill_light_shades_a_model_and_a_pool_light_does_not) {
  // A light entity alone in the air over the model (e1m1's are): it throws no figure's shadow, so
  // the frame's lights leave it out, but its light still comes from above.
  ba::PointLight fill;
  fill.value = 180;
  fill.reach = 180 * ge::bsp::kUnitM;
  fill.pos[1] = 2.5;
  ba::PointLight pool = fill;
  pool.physical = true;
  std::vector<cl::Lamp> lamps;
  cl::lamps_of(std::vector{fill, pool}, lamps);
  CHECK(lamps.size() == 1);
  const cl::LampsOnModel on =
      cl::lamps_on_model(std::span<const cl::Lamp>(lamps), kMid, 1.0, nullptr);
  CHECK(on.share > 0);
  CHECK(on.toward[1] > 0.99);
}

TEST(no_share_leaves_the_classic_shade) {
  const cl::LampsOnModel on;
  const float l[3] = {0.5f, 0.4f, 0.3f}, up[3] = {0, 1, 0};
  const cl::ModelShade s = cl::shade_by_lamps(on, l, 0.75f, 0.6f, up);
  for (int c = 0; c < 3; c++) {
    CHECK(std::abs(s.ambient[c] - 0.75f * l[c]) < 1e-6f);
    CHECK(std::abs(s.shade[c] - 0.6f * l[c]) < 1e-6f);
    CHECK(s.dir[c] == up[c]);
  }
  CHECK(s.self_shadow == 0);  // no lamp, no part hides another from it
}

}  // namespace
