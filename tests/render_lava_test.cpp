// engine/render/lava.hpp: the uniform rows are laid out as the shaders read them; a body's offset
// on the tile repeats with its flow; looks that ask for the same crust share a lake; and on a
// device a pool draws with no GPU error and no pipeline after the load, a frame prepared and never
// encoded loses nothing, its picture moves by itself, a blow lights it up where it struck, and an
// eye inside it sees hot melt all round; a puddle lies flat.
//
// ge:summary Test: lava on the GPU: the shared lakes, the moving surface, a blow, the inside view
// ge:keywords test render lava lake lava_offset touch_lava_body crust rafts gpu eye_under
// ge:skill render water testing
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

#include "check.hpp"
#include "gpu_support.hpp"
#include "lab/labs/liquid_scene.hpp"
#include "render/lava.hpp"
#include "render/liquid.hpp"

namespace {

namespace r = ge::render;
namespace gw = ge::water;
namespace ls = ge::lab::liquid_scene;

constexpr uint32_t kW = 96, kH = 54;

struct Mean {
  double r = 0, g = 0, b = 0;
};
Mean mean_of(const ge::lab::Picture& p, int x0, int y0, int x1, int y1) {
  Mean m;
  const double n = (x1 - x0) * (y1 - y0);
  for (int y = y0; y < y1; ++y) {
    for (int x = x0; x < x1; ++x) {
      const size_t i = (static_cast<size_t>(y) * p.width + x) * 4;
      m.r += p.rgba[i] / n;
      m.g += p.rgba[i + 1] / n;
      m.b += p.rgba[i + 2] / n;
    }
  }
  return m;
}

}  // namespace

TEST(the_rows_are_laid_out_as_the_shaders_read_them) {
  CHECK(sizeof(r::LavaGpuLake) == 32);
  CHECK(sizeof(r::LavaGpuBlob) == 48);
  CHECK(r::kLavaBlobVertices == 8 * 14 * 6);
}

TEST(a_bodys_place_on_the_tile_goes_with_its_flow) {
  const auto still = r::lava_offset(3.5, 0, 0, 0), later = r::lava_offset(3.5, 0, 0, 900);
  CHECK(still == later);
  CHECK(r::lava_offset(3.5, 0, 0, 0) != r::lava_offset(4.5, 0, 0, 0));
  // Its rafts drift downstream: the tile's point under a place in the world falls back.
  const auto flown = r::lava_offset(3.5, 0.5, 0, 2);
  CHECK(std::fabs(gw::tile_gap(still[0], flown[0]) - 1) < 1e-9);
  // Half an hour on it is still on the tile.
  const auto far = r::lava_offset(3.5, 0.5, -0.25, 1800);
  for (const double v : far) CHECK(v >= 0 && v < gw::kRaftTile);
}

// A floor 0.4 m over half a pool: a drop under it is gone once it has met the floor and never comes
// back, one thrown low stays, one that flies in from the open half stops at the floor's edge.
TEST(a_drop_never_comes_through_a_floor) {
  const std::vector<uint8_t> tops = {8, r::kAirOpen};
  r::LavaPool pool;
  pool.box = {0, 0, 4, 4};
  const auto thrown = [](double up, double along) {
    gw::LavaDrop d;
    d.vy = up;
    d.vx = along;
    d.down = 2 * up / gw::kLavaGravity;
    d.size = 0.03;
    return d;
  };
  const auto highest = [&](const gw::LavaDrop& d, double x, double frame) {
    double most = -1;
    bool gone = false;
    for (int k = 0; k * frame <= d.down; ++k) {
      const double s = k * frame;
      const bool flies = r::lava_drop_flies(pool, d, x, 2, s);
      CHECK(!flies || !gone);
      gone = !flies;
      const double y = d.vy * s - 0.5 * gw::kLavaGravity * s * s;
      if (flies && x + d.vx * s < 2) most = std::max(most, y + d.size);
    }
    return gone ? -most : most;  // less than 0: it was stopped
  };
  const gw::LavaDrop high = thrown(6, 0), low = thrown(1.5, 0), over = thrown(4, -2);
  CHECK(highest(high, 1, 0.01) > 1.8);  // nothing over it
  pool.tops = tops.data();
  pool.tops_x = 2;
  pool.tops_z = 1;
  CHECK(r::lava_room(pool, 1, 1) == 0.4 && r::lava_room(pool, 3, 1) > 100);
  for (const double frame : {0.002, 0.011, 0.05}) {
    const double under = highest(high, 1, frame);
    CHECK_MSG(under < 0 && under >= -0.4, "it got to " + std::to_string(-under));
    CHECK(highest(low, 1, frame) > 0);
    CHECK(highest(high, 3, frame) == -1);  // in the open half it flies and lands
    const double edge = highest(over, 2.4, frame);
    CHECK(edge <= 1 && edge >= -1);
    CHECK(!r::lava_drop_flies(pool, over, 2.4, 2, 0.4));
  }
}

TEST(a_pool_moves_takes_a_blow_and_surrounds_the_eye) {
  auto device = ge::test::test_device();
  if (!device) return;
  ge::gpu::Device& d = *device;
  const uint8_t rock[3] = {58, 54, 52};
  ls::Scene s;
  CHECK(ls::make_scene(d, s, rock, kW, kH));
  r::LiquidLook look = *r::find_liquid_look("lava");
  look.open_sky = 0;
  look.room = 0.02;
  const gw::World world = ls::pit_world("lava", 0);
  const int body = r::add_liquid_body(d, s.liquids, world.bodies[0], look);
  // A second pool of the same crust shares its lake; a heavier crust has its own.
  r::add_liquid_body(d, s.liquids, world.bodies[0], look);
  CHECK(s.liquids.lava.lakes.size() == 1);
  r::add_liquid_body(d, s.liquids, world.bodies[0], *r::find_liquid_look("lava-crusted"));
  CHECK(s.liquids.lava.lakes.size() == 2);
  s.liquids.bodies[1].hidden = s.liquids.bodies[2].hidden = true;
  s.liquids.fumes = false;

  const auto view = [&](double t) {
    r::FrameView v = ls::view_at(ls::kPitX, 14, ls::kPitZ - 6, 0, -0.75, -0.4, 2.4, t);
    v.adapt_cd = r::adapt_for(look, 1.5);
    return v;
  };
  // Prepared and never encoded: the first frame drawn still has its skins and its heat.
  r::prepare_liquid(d, s.liquids, view(4));
  CHECK(!s.liquids.lava.skins_made && s.liquids.lava.lakes[0].cold);
  const ge::lab::Picture first = ls::draw(d, s, view(4));
  CHECK(s.liquids.lava.skins_made && !s.liquids.lava.lakes[0].cold);
  const Mean pool = mean_of(first, 0, 0, kW, kH);
  CHECK(pool.r > pool.g && pool.g > pool.b && pool.r > 30);
  // The same frame again is the same picture; two seconds on it has moved.
  CHECK(ls::changed(first, ls::draw(d, s, view(4))) == 0);
  ge::lab::Picture last = first;
  for (int k = 1; k <= 20; ++k) last = ls::draw(d, s, view(4 + 0.1 * k));
  CHECK_MSG(ls::changed(first, last) > 0.1,
            "the lava stands still: see step_to in render/lava.cpp");

  // Where the view's middle meets the lava.
  const double z = ls::kPitZ - 6 + (14 - ls::kLevel) / std::tan(0.75);
  const Mean before = mean_of(last, kW / 2 - 8, kH / 2 - 6, kW / 2 + 8, kH / 2 + 6);
  r::touch_lava_body(s.liquids, body, {.x = ls::kPitX, .z = z, .radius = 1.2, .hit = true});
  for (int k = 1; k <= 5; ++k) last = ls::draw(d, s, view(6 + 0.1 * k));
  const Mean after = mean_of(last, kW / 2 - 8, kH / 2 - 6, kW / 2 + 8, kH / 2 + 6);
  CHECK_MSG(after.g > before.g + 3,
            "a blow lit nothing: " + std::to_string(before.g) + " to " + std::to_string(after.g));
  const double level = r::lava_lamp_level(s.liquids, body, ls::kPitX, z, 4);
  CHECK(level >= 0.4 && level <= 2.2);

  // Under it: a goo a few metres deep, and opaque with no reach.
  for (const double reach : {0.0, 4.0}) {
    s.liquids.under_reach = reach;
    r::FrameView v = ls::view_at(ls::kPitX, 7.6, ls::kPitZ - 8, 0.2, 0.3, -0.4, 2.4, 6.6);
    v.adapt_cd = r::adapt_for(look, 1.5);
    const Mean round = mean_of(ls::draw(d, s, v), 0, 0, kW, kH);
    CHECK(s.liquids.eye_under == body);
    CHECK_MSG(round.r > 60 && round.r > 1.5 * round.g && round.g > round.b,
              "from inside: " + std::to_string(round.r) + " " + std::to_string(round.g) + " " +
                  std::to_string(round.b));
  }
  CHECK(d.errors.load() == 0);
  CHECK(d.pipelines_after_load == 0);
}

// The hot air over the near pool bends what lies past it, never the pool beside it: the copy it
// reads holds the bed under that one. The same with that pool cut into as many pieces as a level's
// maps have, and a pool the air does not stand before is not asked about.
void check_the_far_pool_stands(size_t pieces) {
  auto device = ge::test::test_device();
  if (!device) return;
  ge::gpu::Device& d = *device;
  const uint8_t rock[3] = {58, 54, 52};
  ls::Scene s;
  CHECK(ls::make_scene(d, s, rock, kW, kH));
  const gw::World world = ls::pit_world("lava", 0);
  gw::Body near = world.bodies[0], far = near;
  near.box[3] = far.box[1] = ls::kPitZ - 6;
  r::LiquidLook look = *r::find_liquid_look("lava");
  look.lava.shimmer = 0.02;
  r::add_liquid_body(d, s.liquids, near, look);
  look.lava.shimmer = 0;  // its own surface bends no ray of its own
  const double from = far.box[1], deep = (far.box[3] - from) / static_cast<double>(pieces);
  for (size_t i = 0; i < pieces; ++i) {
    far.box[1] = from + deep * static_cast<double>(i);
    far.box[3] = far.box[1] + deep;
    r::add_liquid_body(d, s.liquids, far, look);
  }
  s.liquids.fumes = false;
  r::FrameView v = ls::view_at(ls::kPitX, 11, ls::kPitZ - 19, 0, -0.1, -0.4, 2.4, 4);
  v.adapt_cd = r::adapt_for(look, 1.5);
  const ge::lab::Picture bent = ls::draw(d, s, v);
  CHECK(s.liquids.bodies[0].staged.lava_tile[2] == static_cast<float>(pieces));
  s.liquids.shimmer = false;
  const ge::lab::Picture still = ls::draw(d, s, v);
  // The rows whose rays land on the far pool: 2 m over the melt, from 13 m to 39 m on.
  const int top = static_cast<int>(kH * 0.46) + 1, bottom = static_cast<int>(kH * 0.55);
  int most = 0;
  for (int y = top; y < bottom; ++y)
    for (size_t x = 0; x < kW * size_t{4}; ++x) {
      const size_t i = static_cast<size_t>(y) * kW * 4 + x;
      most = std::max(most, std::abs(bent.rgba[i] - still.rgba[i]));
    }
  CHECK_MSG(most < 6, "the far pool, in " + std::to_string(pieces) + ", changed by " +
                          std::to_string(most) +
                          ": see meets_melt in render/liquid.wgsl and list_others in liquid.cpp");
}
TEST(the_air_over_a_pool_leaves_the_pool_beside_it) { check_the_far_pool_stands(1); }
TEST(the_air_over_a_pool_leaves_forty_pieces_beside_it) { check_the_far_pool_stands(40); }

TEST(a_pools_air_asks_only_about_the_pools_seen_through_it) {
  auto device = ge::test::test_device();
  if (!device) return;
  ge::gpu::Device& d = *device;
  const uint8_t rock[3] = {58, 54, 52};
  ls::Scene s;
  CHECK(ls::make_scene(d, s, rock, kW, kH));
  const r::LiquidLook look = *r::find_liquid_look("lava");
  gw::Body b = ls::pit_world("lava", 0).bodies[0];
  // Three pools of 2 m: one before the eye, one behind it, one well to the side of both.
  const double at[3][2] = {{0, -8}, {0, 2}, {6, -8}};
  for (const auto& p : at) {
    b.box[0] = ls::kPitX + p[0] - 1;
    b.box[2] = ls::kPitX + p[0] + 1;
    b.box[1] = ls::kPitZ + p[1] - 1;
    b.box[3] = ls::kPitZ + p[1] + 1;
    r::add_liquid_body(d, s.liquids, b, look);
  }
  ls::draw(d, s, ls::view_at(ls::kPitX, 11, ls::kPitZ - 19, 0, -0.1, -0.4, 2.4, 4));
  const auto asks = [&](size_t i) { return s.liquids.bodies[i].staged.lava_tile[2]; };
  const std::string got = std::to_string(asks(0)) + " " + std::to_string(asks(2));
  CHECK_MSG(
      asks(0) == 1 && s.liquids.bodies[0].staged.others[0][1] == static_cast<float>(ls::kPitZ + 1),
      got);
  CHECK_MSG(asks(2) == 0, got);
}

// A puddle lies flat under a blow that heaves the melt: an eye 2 cm over it sees none of it above
// its own height. Heaved, all but its outermost quads rise, and those stand as a dark step round
// it.
TEST(a_puddle_lies_flat) {
  auto device = ge::test::test_device();
  if (!device) return;
  ge::gpu::Device& d = *device;
  const uint8_t rock[3] = {58, 54, 52};
  ls::Scene s;
  CHECK(ls::make_scene(d, s, rock, kW, kH));
  r::LiquidLook look = *r::find_liquid_look("lava");
  look.lava.shimmer = 0;
  s.liquids.fumes = false;
  gw::Body puddle = ls::pit_world("lava", 0).bodies[0];
  puddle.box[0] = ls::kPitX - 0.225;
  puddle.box[1] = ls::kPitZ;
  puddle.box[2] = ls::kPitX + 0.225;
  puddle.box[3] = ls::kPitZ + 0.45;
  const int body = r::add_liquid_body(d, s.liquids, puddle, look);
  const auto frame = [&](double t) {
    r::FrameView v =
        ls::view_at(ls::kPitX, ls::kLevel + 0.02, ls::kPitZ - 0.12, 0, 0, -0.4, 2.4, t);
    v.adapt_cd = r::adapt_for(look, 1.5);
    return ls::draw(d, s, v);
  };
  // One blow lays the melt bare, so that it glows; the next, past the puddle's far edge so that its
  // own drops stay out of the picture, heaves it.
  double t = 4;
  const auto strike = [&](double past, double radius) {
    r::touch_lava_body(s.liquids, body,
                       {.x = ls::kPitX, .z = ls::kPitZ + past, .radius = radius, .hit = true});
  };
  frame(t);
  strike(0.2, 1.0);
  for (int k = 0; k < 40; ++k) frame(t += 0.05);
  strike(0.7, 0.3);
  int above = 0, below = 0;
  for (int k = 0; k < 8; ++k) {
    const ge::lab::Picture p = frame(t += 0.05);
    for (size_t y = 0; y < kH; ++y)
      for (size_t x = 0; x < kW; ++x)
        if (p.rgba[(y * kW + x) * 4] > 90) (y < kH / 2 ? above : below) += 1;
  }
  CHECK_MSG(below > 200, "the puddle is not in the picture: " + std::to_string(below));
  CHECK_MSG(above == 0, "the puddle stands " + std::to_string(above) +
                            " pixels over its level: see kPuddle in render/lava.wgsl");
}
