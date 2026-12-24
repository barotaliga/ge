// The view-model pass (engine/render/viewmodel.hpp), its CPU half: the gun's depth floor is what
// the world at the guard has and never reaches 1; a held point light handed to the frame as a lamp
// puts the same light on white as the held unit says; a packed draw carries the placement, the
// lens, the flags and the light, and the view's basis the frame's camera has.
//
// ge:summary Tests for the view-model pass's CPU half: depth floor, lamp units, the packed draw
// ge:keywords test viewmodel held_depth_floor held_candela lamp_of pack_held_draw basis lens
// ge:skill render testing
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>

#include "check.hpp"
#include "render/lights.hpp"
#include "render/viewmodel.hpp"
#include "viewmodel/light.hpp"

namespace {

using namespace ge::render;
namespace vm = ge::viewmodel;

bool near(double a, double b, double eps = 1e-5) { return std::fabs(a - b) <= eps; }

}  // namespace

TEST(the_depth_floor_is_the_world_at_the_guard) {
  CHECK(near(held_depth_floor(0.1, 0.25), 0.4));
  CHECK(near(held_depth_floor(0.1, 1.0), 0.1));
  CHECK(near(held_depth_floor(0.1, 0.05), 0.9));  // a guard inside the near plane: capped
  CHECK(near(held_depth_floor(0.1, 0.0), 0.9));
}

TEST(a_held_light_as_a_lamp_lights_white_the_same) {
  vm::PointLight p;
  p.position[0] = 0;
  p.position[1] = 0;
  p.position[2] = 2;
  p.intensity = 3;
  p.range_m = 6;
  p.radius_m = 0.1f;
  const double white_lux = 800;
  const LocalLight l = lamp_of(p, white_lux);
  CHECK(near(l.candela, 2400, 1e-3));
  CHECK(l.range_m == p.range_m && l.radius_m == p.radius_m && l.outer_deg == 0);
  const double at[3] = {0, 0, 0};
  const double held = p.intensity * vm::light_falloff(2.0f, p.range_m, p.radius_m);
  CHECK(near(lamp_lux_at(std::span<const LocalLight>(&l, 1), at, 0) / white_lux, held, 1e-5));
}

TEST(a_packed_draw_carries_its_placement_lens_flags_and_light) {
  FrameView view;
  view.heading = 0.7;
  view.pitch = -0.2;
  view.fov_y = 1.1;
  view.near_m = 0.1;
  HeldDraw d;
  d.model = 2;
  d.frame_a = 3;
  d.frame_b = 4;
  d.blend = 0.25f;
  d.now.m[3] = 0.13;
  d.last.m[3] = 0.11;
  d.now.moved_m[1] = 0.05;
  d.last.moved_m[1] = 0.04;
  d.fov_y = 0.9;
  d.outdoor = 0.5f;
  d.lamps = false;
  d.light.count = 1;
  d.light.lights[0] = {{0.1f, 0.2f, 0.3f}, {1, 2, 3}, 5, 0.05f};
  d.light.floor = 0.07f;
  d.light.knee = 0.6f;
  d.light.most = 1.2f;
  const GpuHeldDraw g = pack_held_draw(d, view, 1600, 900, 0.25);
  CHECK(g.now[3] == 0.13f && g.last[3] == 0.11f && g.now[0] == 1 && g.now[5] == 1);
  CHECK(g.moved[1] == 0.05f && g.last_moved[1] == 0.04f && g.moved[0] == 0);
  CHECK(near(g.lens[1], 1 / std::tan(0.45)) && near(g.lens[0], g.lens[1] * 900 / 1600));
  CHECK(near(g.lens[2], kHeldNearM) && near(g.lens[3], 0.4));
  CHECK(g.info[0] == 3 && g.info[1] == 4 && g.info[2] == 2 && g.info[3] == 2u);
  CHECK(g.mix[0] == 0.25f && g.mix[1] == 0.5f && g.mix[3] == 0.07f);
  CHECK(g.tone[0] == 0.6f && g.tone[1] == 1.2f);
  CHECK(g.toward[3] == 1 && g.lights[0][2] == 0.3f && g.lights[0][3] == 5 && g.lights[0][6] == 3 &&
        g.lights[0][7] == 0.05f);
  // The basis: unit, square, forward along the look, and the lens ratio of the two lenses.
  double f[3];
  look_dir(view.heading, view.pitch, f);
  CHECK(near(g.forward[0], f[0]) && near(g.forward[1], f[1]) && near(g.forward[2], f[2]));
  const double ru = g.right[0] * g.up[0] + g.right[1] * g.up[1] + g.right[2] * g.up[2];
  const double rr = g.right[0] * g.right[0] + g.right[1] * g.right[1] + g.right[2] * g.right[2];
  CHECK(near(ru, 0) && near(rr, 1));
  CHECK(near(g.right[1], 0));  // no roll: the right stays level
  CHECK(near(g.right[3], std::tan(0.55) / std::tan(0.45)));
  // No lens of its own: the view's, and the ratio 1.
  d.fov_y = 0;
  CHECK(near(pack_held_draw(d, view, 1600, 900, 0.25).right[3], 1));
}

TEST(a_mirrored_draw_flips_its_lens_and_its_right) {
  FrameView view;
  view.heading = 0.7;
  view.fov_y = 1.1;
  HeldDraw d;
  const GpuHeldDraw r = pack_held_draw(d, view, 1600, 900, 0.25);
  d.now.mirror = true;
  const GpuHeldDraw l = pack_held_draw(d, view, 1600, 900, 0.25);
  CHECK(l.lens[0] == -r.lens[0] && l.lens[1] == r.lens[1]);
  for (int i = 0; i < 3; ++i) CHECK(l.right[i] == -r.right[i] && l.up[i] == r.up[i]);
  CHECK(l.right[3] == r.right[3]);
}

TEST(a_draw_with_no_liquid_packs_none_and_one_with_it_its_level_over_the_eye) {
  FrameView view;
  view.eye[1] = 10.25;
  view.near_m = 0.05;
  HeldDraw d;
  const GpuHeldDraw dry = pack_held_draw(d, view, 1600, 900, 0.25);
  CHECK((dry.info[3] & 8u) == 0);
  for (int k = 0; k < 4; ++k) {
    CHECK(dry.liquid[k] == 0 && dry.liquid_c[k] == 0 && dry.liquid_kd[k] == 0 &&
          dry.liquid_veil[k] == 0 && dry.liquid_through[k] == 0 && dry.liquid_at[k] == 0);
  }
  d.liquid.on = true;
  d.liquid.level = 10.0;
  d.liquid.rise_m = 0.02;
  d.liquid.c[0] = 0.5f;
  d.liquid.kd[1] = 0.25f;
  d.liquid.veil[2] = 0.125f;
  d.liquid.through[1] = 0.75f;
  d.liquid.shimmer = 0.4f;
  d.liquid.surface = 0.3f;
  d.liquid.line = 0.5f;
  d.liquid.bend = 0.2f;
  d.liquid.ripple_m = 0.004f;
  const GpuHeldDraw wet = pack_held_draw(d, view, 1600, 900, 0.25);
  CHECK((wet.info[3] & 8u) != 0 && (wet.info[3] & 7u) == (dry.info[3] & 7u));
  CHECK(near(wet.liquid[0], -0.25) && near(wet.liquid[1], 0.02) && wet.liquid[2] == 0.004f &&
        near(wet.liquid[3], 0.05));
  CHECK(wet.liquid_c[3] == 0.3f);
  CHECK(wet.liquid_c[0] == 0.5f && wet.liquid_through[1] == 0.75f && wet.liquid_through[3] == 0.4f);
  CHECK(near(wet.liquid_at[0], 0) && near(wet.liquid_at[1], 0));
  CHECK(wet.liquid_kd[1] == 0.25f && wet.liquid_kd[3] == 0.5f);
  CHECK(wet.liquid_veil[2] == 0.125f && wet.liquid_veil[3] == 0.2f);
  // Everything else of the draw is the dry draw's.
  for (int k = 0; k < 12; ++k) CHECK(wet.now[k] == dry.now[k]);
  for (int k = 0; k < 4; ++k) CHECK(wet.lens[k] == dry.lens[k] && wet.right[k] == dry.right[k]);
}

TEST(a_cloak_changes_its_own_two_words_alone) {
  const FrameView view;
  HeldDraw d;
  const GpuHeldDraw solid = pack_held_draw(d, view, 1600, 900, 0.25);
  CHECK(solid.tone[2] == 0 && solid.tone[3] == 0);
  d.cloak = 0.5f;
  d.cloak_falter = 2;  // past whole: held to it
  GpuHeldDraw g = pack_held_draw(d, view, 1600, 900, 0.25);
  CHECK(g.tone[2] == 0.5f && g.tone[3] == 1);
  g.tone[2] = g.tone[3] = 0;
  using Words = std::array<uint32_t, sizeof(GpuHeldDraw) / 4>;
  CHECK(std::bit_cast<Words>(g) == std::bit_cast<Words>(solid));
}
