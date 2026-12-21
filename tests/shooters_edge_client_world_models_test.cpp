// Tests: the modern look's light on a brush item (Quake's health and ammo boxes) is never under
// the classic look's own light, so a box in a dark corner does not go black at r_quality 1-10,
// and one in a bright place keeps the light it stands in (client/world_models.hpp).
//
// ge:summary Tests: a brush item in the modern look is lit at least by its own map's light
// ge:keywords test brush-item own-light health-box modern-look model-light lift_to_own_light
// ge:skill render testing
#include <cmath>

#include "check.hpp"
#include "render/morph.hpp"
#include "shooters_edge/client/world_models.hpp"

namespace cl = shooters_edge::client;

TEST(a_brush_item_in_a_dark_corner_is_lifted_to_its_own_light) {
  ge::render::MorphDraw g;
  for (int c = 0; c < 3; c++) g.ambient[c] = 0.03f, g.shade[c] = 0.024f;  // 0.04 of the floor's
  const float own[3] = {0.8f, 0.8f, 0.8f};
  cl::lift_to_own_light(g, own);
  for (int c = 0; c < 3; c++) {
    CHECK(std::abs((g.ambient[c] + g.shade[c]) - (0.8f)) < 1e-5);  // its brightest face
    CHECK(std::abs((g.shade[c] / g.ambient[c]) - (0.8f)) < 1e-5);  // the form kept
  }
}

TEST(a_brush_item_in_the_dark_takes_its_own_light_whole) {
  ge::render::MorphDraw g;
  for (int c = 0; c < 3; c++) g.ambient[c] = 0, g.shade[c] = 0;
  const float own[3] = {0.5f, 0.4f, 0.3f};
  cl::lift_to_own_light(g, own);
  for (int c = 0; c < 3; c++) {
    CHECK(g.ambient[c] > 0);
    CHECK(g.shade[c] > 0);
  }
}

TEST(a_brush_item_in_a_bright_place_keeps_the_light_it_stands_in) {
  ge::render::MorphDraw g;
  for (int c = 0; c < 3; c++) g.ambient[c] = 1.5f, g.shade[c] = 1.2f;
  const float own[3] = {0.8f, 0.8f, 0.8f};
  cl::lift_to_own_light(g, own);
  for (int c = 0; c < 3; c++) {
    CHECK(std::abs((g.ambient[c]) - (1.5f)) < 1e-6);
    CHECK(std::abs((g.shade[c]) - (1.2f)) < 1e-6);
  }
}
