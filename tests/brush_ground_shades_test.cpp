// The shade on the ground under a figure (kits/brush/app/ground_shades.hpp): who has one, where its
// tile lies among the lamps', and what that tile sees of him.
//
// ge:summary Tests for ground shades: nearest in sight, tiles the lamps leave, the sole from below
// ge:keywords ground-shade contact-shadow plan_ground_shades relight-pair shade-atlas tile
// ge:skill brush render testing
#include "brush/app/ground_shades.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

#include "check.hpp"

namespace ba = ge::brush::app;
namespace gr = ge::render;

namespace {

// An eye at the origin that sees what lies ahead (+z) of it.
gr::FrameUniforms frame_ahead() {
  gr::FrameUniforms f{};
  f.planes[0][2] = 1;
  return f;
}

gr::RelightFigure figure_at(float x, float y, float z, float radius = 1) {
  gr::RelightFigure f;
  f.centre[0] = x;
  f.centre[1] = y;
  f.centre[2] = z;
  f.radius = radius;
  return f;
}

struct Plan {
  std::vector<gr::RelightPair> pairs;
  std::vector<ba::GroundShade> shades;
};

Plan plan(const std::vector<gr::RelightFigure>& figures, size_t lamps = 0, float strength = 1,
          std::span<const gr::RelightGuest> moving = {}) {
  Plan p;
  p.pairs.resize(lamps);
  std::vector<float> feet;
  feet.reserve(figures.size());
  for (const gr::RelightFigure& f : figures) feet.push_back(f.centre[1] - 0.5f * f.radius);
  ba::plan_ground_shades(figures, feet, 10, frame_ahead(), {.strength = strength, .reach_m = 0.5f},
                         moving, p.pairs, p.shades);
  return p;
}

// Where a world point falls in a pair's tile: x, y and the depth.
void through(const gr::RelightPair& p, const float at[3], float to[3]) {
  for (int row = 0; row < 3; ++row)
    to[row] =
        p.view[row] * at[0] + p.view[4 + row] * at[1] + p.view[8 + row] * at[2] + p.view[12 + row];
}

bool apart(const gr::RelightPair& a, const gr::RelightPair& b) {
  return a.x + a.side <= b.x || b.x + b.side <= a.x || a.y + a.side <= b.y || b.y + b.side <= a.y;
}

}  // namespace

TEST(the_nearest_in_sight_and_large_enough_have_one) {
  const Plan p = plan({figure_at(0, 0, 20), figure_at(0, 0, 5), figure_at(0, 0, -5),
                       figure_at(0, 0, 50), figure_at(0, 0, 3, 0.1f), figure_at(0, 0, 30)});
  CHECK(p.shades.size() == 3 && p.pairs.size() == 3);
  CHECK(p.pairs[0].figure == 11 && p.pairs[1].figure == 10 && p.pairs[2].figure == 15);
  CHECK(p.shades[0].tile[3] == 1 && p.shades[1].tile[3] == 1);
  CHECK(p.shades[2].tile[3] > 0 && p.shades[2].tile[3] < 1);  // going with the distance
}

TEST(the_strength_off_asks_for_no_tile) {
  const Plan p = plan({figure_at(0, 0, 5)}, 3, 0);
  CHECK(p.shades.empty() && p.pairs.size() == 3);
}

TEST(tiles_lie_where_no_lamp_has_one) {
  const std::vector<gr::RelightFigure> many(40, figure_at(0, 0, 5));
  constexpr uint32_t across = gr::kRelightShadeSide / gr::kRelightShadeTile;
  for (const size_t lamps : {size_t{0}, size_t{50}, size_t{gr::kRelightPairs}}) {
    Plan p = plan(many, lamps);
    CHECK(p.shades.size() == std::min<size_t>(ba::kGroundShades, gr::kRelightPairs - lamps));
    CHECK(p.pairs.size() == lamps + p.shades.size());
    for (size_t i = 0; i < lamps; ++i) {
      p.pairs[i].x = static_cast<uint32_t>(i) % across * gr::kRelightShadeTile;
      p.pairs[i].y = static_cast<uint32_t>(i) / across * gr::kRelightShadeTile;
      p.pairs[i].side = gr::kRelightShadeTile;
    }
    for (size_t a = lamps; a < p.pairs.size(); ++a) {
      CHECK(p.pairs[a].x + p.pairs[a].side <= gr::kRelightShadeSide);
      CHECK(p.pairs[a].y + p.pairs[a].side <= gr::kRelightShadeSide);
      for (size_t b = 0; b < a; ++b) CHECK(apart(p.pairs[a], p.pairs[b]));
    }
  }
}

TEST(a_tile_sees_the_figure_from_below) {
  const Plan p = plan({figure_at(3, 2, 8, 2)});
  CHECK(p.pairs.size() == 1 && p.shades[0].foot[0] == -1);
  float to[3];
  const float sole[3] = {3, 0, 8}, head[3] = {3, 4, 8}, hand[3] = {5, 2, 8}, back[3] = {3, 2, 10};
  through(p.pairs[0], sole, to);
  CHECK(std::fabs(to[0]) < 1e-5f && std::fabs(to[1]) < 1e-5f && std::fabs(to[2]) < 1e-5f);
  through(p.pairs[0], head, to);  // hidden behind the sole: farther from below
  CHECK(std::fabs(to[2] - 1) < 1e-5f);
  through(p.pairs[0], hand, to);
  CHECK(std::fabs(to[0] - 1) < 1e-5f && std::fabs(to[1]) < 1e-5f);
  through(p.pairs[0], back, to);
  CHECK(std::fabs(to[0]) < 1e-5f && std::fabs(to[1] - 1) < 1e-5f);
}

TEST(a_shade_knows_whose_light_it_is_weighed_by) {
  // Three abreast: one lit by the room, one with his own gun's flash by him, one whose light is not
  // known.
  ge::relight::BodyLight light;
  std::vector<gr::RelightFigure> f = {figure_at(-4, 0, 5), figure_at(0, 0, 5), figure_at(4, 0, 5)};
  f[0].light = f[1].light = &light;
  std::vector<gr::RelightGuest> moving(gr::kRelightGuests);
  moving[7].here = true;
  moving[7].pos[0] = 0.5f;
  moving[7].pos[2] = 5.9f;
  moving[3].pos[0] = -4;  // one that has gone out
  moving[3].pos[2] = 5;
  const Plan p = plan(f, 0, 1, moving);
  CHECK(p.shades.size() == 3);
  for (const ba::GroundShade& s : p.shades) {
    const int who = s.at[0] < -1 ? 0 : s.at[0] < 1 ? 1 : 2;
    CHECK(s.foot[1] == (who == 2 ? -1.0f : 10.0f + static_cast<float>(who)));
    CHECK(s.foot[2] == (who == 1 ? 128.0f : 0.0f));
  }
}
