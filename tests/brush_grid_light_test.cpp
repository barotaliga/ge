// The light on what moves through a 46 map (kits/brush/app/grid_light.hpp): the light grid
// read at a place (the eight points blended, points in walls left out and made up for, a place
// outside the box, the stored light shifted up, the way the light comes from), an entity's light
// (the fixed least light, the cap, the way turned into its axes, a map with no grid) and a
// vertex's colour from it.
//
// ge:summary Tests the light grid read at a place, an entity's light and a vertex's lit colour
// ge:keywords test brush light-grid grid_light entity_light lit_colour diffuse-light ambient
// ge:skill brush render testing
#include <cmath>

#include "brush/app/grid_light.hpp"
#include "check.hpp"

namespace br = ge::brush;
namespace ba = ge::brush::app;

namespace {

// A box of 2 x 2 x 2 points 64, 64 and 128 units apart from (0, 0, 0). Every point is lit 40
// from all round and 100 from one side, from straight up; the points of the far x layer are
// twice as bright.
br::LightGrid sample_grid() {
  br::LightGrid g;
  g.count[0] = g.count[1] = g.count[2] = 2;
  for (int z = 0; z < 2; ++z) {
    for (int y = 0; y < 2; ++y) {
      for (int x = 0; x < 2; ++x) {
        const auto all = uint8_t(x == 0 ? 20 : 40), side = uint8_t(x == 0 ? 50 : 100);
        const uint8_t point[8] = {all, all, all, side, side, uint8_t(side / 2), 0, 0};
        g.points.insert(g.points.end(), point, point + 8);
      }
    }
  }
  return g;
}

const float kPlain[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};

}  // namespace

TEST(the_grids_light_at_a_place_is_its_eight_points_blended) {
  const br::LightGrid g = sample_grid();
  ba::MaterialLook look;  // the stored light shifted up one bit
  ba::GridLight at;
  const float near_side[3] = {0, 32, 64};
  CHECK(ba::grid_light(g, look, near_side, &at));
  CHECK_BITS(at.ambient[0], 40 * 0.6f);  // 20 stored, doubled, 0.6 of it
  CHECK_BITS(at.directed[0], 100.0f);
  CHECK_BITS(at.directed[2], 50.0f);
  CHECK(std::fabs(at.toward[2] - 1) < 1e-5f && std::fabs(at.toward[0]) < 1e-5f);
  const float between[3] = {16, 32, 64};  // a quarter of the way to the brighter layer
  CHECK(ba::grid_light(g, look, between, &at));
  CHECK_BITS(at.ambient[1], 50 * 0.6f);
  CHECK_BITS(at.directed[1], 125.0f);
  // Outside the box: the nearest layer, weighed as if the place lay inside.
  const float beyond[3] = {96, 32, 64};
  CHECK(ba::grid_light(g, look, beyond, &at));
  CHECK(at.directed[0] > 0);
  // The look's scales: all round and one-sided light counted as it asks.
  look.ambient_scale = 1, look.directed_scale = 0.5f;
  CHECK(ba::grid_light(g, look, near_side, &at));
  CHECK_BITS(at.ambient[0], 40.0f);
  CHECK_BITS(at.directed[0], 50.0f);
  // A map that stores no grid.
  CHECK(!ba::grid_light(br::LightGrid{}, look, near_side, &at));
}

TEST(points_in_walls_are_left_out_and_made_up_for) {
  br::LightGrid g = sample_grid();
  for (int z = 0; z < 2; ++z) {
    for (int y = 0; y < 2; ++y) {
      uint8_t* dark = &g.points[size_t((z * 2 + y) * 2 + 1) * 8];  // the far x layer: in a wall
      dark[0] = dark[1] = dark[2] = 0;
    }
  }
  ba::MaterialLook look;
  ba::GridLight at;
  const float half[3] = {32, 32, 64};
  CHECK(ba::grid_light(g, look, half, &at));
  CHECK_BITS(at.ambient[0], 40 * 0.6f);  // the lit layer alone, at full weight
  CHECK_BITS(at.directed[0], 100.0f);
}

TEST(an_entity_takes_the_least_light_the_cap_and_the_way_in_its_own_axes) {
  const br::LightGrid g = sample_grid();
  ba::MaterialLook look;
  const float place[3] = {0, 0, 0};
  const ba::EntityLight plain = ba::entity_light(g, look, place, kPlain);
  CHECK_BITS(plain.ambient[0], 40 * 0.6f + 16);  // 32 levels at the light scale all round
  CHECK(plain.ambient_bytes[0] == 40 && plain.directed[0] == 100.0f);
  CHECK(std::fabs(plain.toward[2] - 1) < 1e-5f);
  // Without the least light: the map's own alone.
  const ba::EntityLight bare = ba::entity_light(g, look, place, kPlain, {}, 0);
  CHECK_BITS(bare.ambient[0], 40 * 0.6f);
  CHECK(bare.directed[0] == plain.directed[0]);
  // And raised, on a thing the game makes stand out.
  CHECK_BITS(ba::entity_light(g, look, place, kPlain, {}, 4).ambient[0], 40 * 0.6f + 64);
  // An entity lying on its side: the light from above comes along its own left.
  const float lying[3][3] = {{1, 0, 0}, {0, 0, 1}, {0, -1, 0}};
  const ba::EntityLight side = ba::entity_light(g, look, place, lying);
  CHECK(std::fabs(side.toward[1] - 1) < 1e-5f && std::fabs(side.toward[2]) < 1e-5f);
  // The light from all round is capped at white at the light scale.
  br::LightGrid bright = g;
  for (size_t i = 0; i < bright.points.size(); i += 8) bright.points[i] = 200;
  const ba::EntityLight capped = ba::entity_light(bright, look, place, kPlain);
  CHECK(capped.ambient[0] == 127.0f && capped.ambient_bytes[0] == 127);
  // No grid: everything is lit alike from a fixed place in the sky.
  const ba::EntityLight none = ba::entity_light(br::LightGrid{}, look, place, kPlain);
  CHECK_BITS(none.directed[1], 75.0f);
  CHECK_BITS(none.ambient[1], 91.0f);
  CHECK(none.toward[2] > 0.8f && none.toward[0] > 0.4f);
}

TEST(a_moving_light_adds_to_the_one_sided_light_and_pulls_its_way) {
  const br::LightGrid g = sample_grid();
  ba::MaterialLook look;
  const float place[3] = {0, 0, 0};
  const ba::EntityLight plain = ba::entity_light(g, look, place, kPlain);
  // 100 units along x at radius 200: 16 * 200 * 200 / (100 * 100) = 64 levels of its colour.
  ba::MovingLight lamp;
  lamp.origin[0] = 100;
  lamp.radius = 200;
  lamp.colour[0] = 0.25f, lamp.colour[1] = 0.5f, lamp.colour[2] = 1;
  const ba::EntityLight lit = ba::entity_light(g, look, place, kPlain, {&lamp, 1});
  CHECK_BITS(lit.directed[0], plain.directed[0] + 16);
  CHECK_BITS(lit.directed[1], plain.directed[1] + 32);
  CHECK_BITS(lit.directed[2], plain.directed[2] + 64);
  for (int k = 0; k < 3; ++k) CHECK_BITS(lit.ambient[k], plain.ambient[k]);
  // The way leans from straight up toward the lamp: the map's light pulls by its own strength
  // (150 here), the lamp by 64.
  const float strength =
      std::sqrt(plain.directed[0] * plain.directed[0] + plain.directed[1] * plain.directed[1] +
                plain.directed[2] * plain.directed[2]);
  const float whole = std::sqrt(strength * strength + 64.0f * 64.0f);
  CHECK(std::fabs(lit.toward[0] - 64 / whole) < 1e-4f);
  CHECK(std::fabs(lit.toward[2] - strength / whole) < 1e-4f);
  lamp.darkens = true;  // the level's alone: the entity is lit as with no light near it
  const ba::EntityLight dark = ba::entity_light(g, look, place, kPlain, {&lamp, 1});
  for (int k = 0; k < 3; ++k) {
    CHECK_BITS(dark.directed[k], plain.directed[k]);
    CHECK_BITS(dark.toward[k], plain.toward[k]);
  }
  lamp.darkens = false;
  // Where the entity itself stands a light counts as 16 units off (16 * 200 * 200 / 256 = 2500)
  // and leans the way nowhere; one with no radius adds nothing.
  lamp.origin[0] = 0;
  const ba::EntityLight worn = ba::entity_light(g, look, place, kPlain, {&lamp, 1});
  CHECK_BITS(worn.directed[2], plain.directed[2] + 2500);
  CHECK(std::fabs(worn.toward[2] - plain.toward[2]) < 1e-5f);
  lamp.radius = 0;
  const ba::EntityLight none = ba::entity_light(g, look, place, kPlain, {&lamp, 1});
  CHECK_BITS(none.directed[2], plain.directed[2]);
}

TEST(a_vertex_is_lit_by_how_squarely_it_faces_the_light) {
  const br::LightGrid g = sample_grid();
  ba::MaterialLook look;
  const float place[3] = {0, 0, 0};
  const ba::EntityLight light = ba::entity_light(g, look, place, kPlain);
  uint8_t rgba[4];
  const float up[3] = {0, 0, 1}, down[3] = {0, 0, -1}, across[3] = {1, 0, 0};
  ba::lit_colour(light, up, rgba);
  CHECK(rgba[0] == 139 || rgba[0] == 140);  // 40 + all of the 100 (the way is a hair off up)
  CHECK(rgba[2] >= 89 && rgba[2] <= 90 && rgba[3] == 255);
  ba::lit_colour(light, down, rgba);
  CHECK(rgba[0] == 40 && rgba[1] == 40 && rgba[2] == 40 && rgba[3] == 255);
  ba::lit_colour(light, across, rgba);
  CHECK(rgba[0] == 40);
  const float half_up[3] = {0.8660254f, 0, 0.5f};
  ba::lit_colour(light, half_up, rgba);
  CHECK(rgba[0] >= 89 && rgba[0] <= 90);
  // A strong light stops at 255.
  ba::EntityLight strong = light;
  strong.directed[0] = 400;
  ba::lit_colour(strong, up, rgba);
  CHECK(rgba[0] == 255);
}
