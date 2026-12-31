// games/shooters_edge/client/figures/things_living.hpp: which of a frame's meshes are one figure of
// the living light. A caster is one, by its entity's number; a second thing of one entity (the body
// he left) is another; the gun before the viewer's eyes is its own and throws no shadow; loose
// meshes are taken together where they stand about one place; and what asks for no light is none.
//
// ge:summary Tests of a game's things grouped into the living light's figures, their keys and boxes
// ge:keywords test living-light things lit_things thing_key held-gun caster grouping r_living
// ge:skill render shooter testing
#include "shooters_edge/client/figures/things_living.hpp"

#include <array>
#include <cmath>
#include <string>
#include <vector>

#include "assets/image.hpp"
#include "bsp/app/material_scene.hpp"
#include "bsp/map.hpp"
#include "bsp/material.hpp"
#include "check.hpp"

namespace cl = shooters_edge::client;
namespace ba = ge::bsp::app;
namespace br = ge::bsp;

namespace {

bool near(float got, double want) { return std::fabs(double{got} - want) < 1e-4; }

// Two materials: one lit by the light grid, one that glows.
struct Stage {
  ba::MaterialScene scene = ba::things_scene(br::Map{}, {});
  uint32_t lit = 0, glow = 0;
  std::array<ba::SceneVertex, 3> corners{};
  std::array<uint32_t, 3> order{0, 1, 2};
  std::vector<ba::PlacedMesh> meshes;

  Stage() {
    const br::ScriptFile file{"t.shader",
                              "t/lit\n{\n{\nmap t/lit.tga\nrgbGen lightingDiffuse\n}\n}\n"
                              "t/glow\n{\n{\nmap t/glow.tga\n}\n}\n"};
    const br::MaterialBook book = br::read_materials({&file, 1});
    const ba::PictureSource pictures = [](std::string_view, ge::assets::Image* out) {
      out->width = out->height = 1;
      out->rgba = {200, 100, 50, 255};
      return true;
    };
    lit = ba::add_entity_material(scene, book, pictures, "t/lit");
    glow = ba::add_entity_material(scene, book, pictures, "t/glow");
    corners[1].pos[0] = 40;
    corners[2].pos[2] = 80;
  }
  // A triangle 40 units along x and 80 high at `x`, `y`.
  void add(uint32_t material, float x, float y) {
    ba::PlacedMesh m;
    m.material = material;
    m.vertices = corners;
    m.indices = order;
    m.place.origin[0] = x;
    m.place.origin[1] = y;
    meshes.push_back(m);
  }
};

}  // namespace

TEST(each_thing_is_one_figure_and_keeps_its_number) {
  Stage s;
  s.add(s.lit, 0, 0);      // 0: the gun before his eyes, its barrel a little ahead
  s.add(s.lit, 30, 0);     // 1
  s.add(s.lit, 400, 200);  // 2, 3: a player and what he holds
  s.add(s.lit, 420, 200);
  s.add(s.lit, 800, 0);  // 4: the body he left
  s.add(s.lit, 100, 0);  // 5, 6: a banner's cloth and its pole
  s.add(s.lit, 110, 0);
  s.add(s.lit, 900, 0);  // 7: a piece of somebody
  const std::vector<cl::ThingsCaster> casters{{.first = 2, .count = 2, .entity = 5},
                                              {.first = 4, .count = 1, .entity = 5}};
  cl::ThingsDrawn drawn;
  drawn.meshes = s.meshes;
  drawn.casters = casters;
  drawn.held_first = 0, drawn.held_count = 2;
  std::vector<cl::LitThing> out;
  cl::lit_things(drawn, s.scene, out);
  CHECK(out.size() == 5u);
  if (out.size() != 5) return;
  CHECK(out[0].held && !out[0].casts && out[0].key == cl::kHeldKey && out[0].count == 2);
  CHECK(out[1].casts && out[1].key == cl::kThingKeys + 5 && out[1].first == 2 && out[1].count == 2);
  CHECK(out[2].casts && out[2].key != out[1].key && out[2].first == 4);
  CHECK(out[2].key == cl::thing_key(casters, 1));
  CHECK(!out[3].casts && !out[3].held && out[3].first == 5 && out[3].count == 2);
  CHECK(out[4].first == 7 && out[4].count == 1 && out[4].key != out[3].key);
  // The player's box, the engine's metres: the map's y is its z, the map's z its height.
  CHECK(near(out[1].lo[0], 400 * br::kUnitM) && near(out[1].hi[0], 460 * br::kUnitM));
  CHECK(near(out[1].lo[1], 0) && near(out[1].hi[1], 80 * br::kUnitM));
  CHECK(near(out[1].lo[2], 200 * br::kUnitM) && near(out[1].hi[2], 200 * br::kUnitM));
}

TEST(what_asks_for_no_light_is_no_figure) {
  Stage s;
  s.add(s.glow, 0, 0);
  s.add(s.glow, 500, 0);
  s.add(s.lit, 510, 0);
  s.add(s.lit, 900, 0);
  s.meshes.back().vertices = {};
  const std::vector<cl::ThingsCaster> casters{{.first = 0, .count = 1, .thing = 3},
                                              {.first = 9, .count = 1, .thing = 4}};
  cl::ThingsDrawn drawn;
  drawn.meshes = s.meshes;
  drawn.casters = casters;
  std::vector<cl::LitThing> out;
  cl::lit_things(drawn, s.scene, out);
  // The lit mesh beside the glowing one: one thing, its box round what is lit alone.
  CHECK(out.size() == 1u);
  if (out.size() != 1) return;
  CHECK(out[0].first == 1 && out[0].count == 2);
  CHECK(near(out[0].lo[0], 510 * br::kUnitM));
}

// A thing the game lights by itself is nobody's figure; one that throws a shadow still stands in
// the lamps for that.
TEST(what_keeps_its_games_light_stands_only_for_its_shadow) {
  Stage s;
  s.add(s.lit, 0, 0);  // 0: a soldier in a night sight
  s.meshes.back().keeps_light = true;
  s.add(s.lit, 500, 0);  // 1: an item that shines
  s.meshes.back().keeps_light = true;
  s.add(s.lit, 520, 0);  // 2: one beside it that does not
  s.meshes.back().least_light = 3;
  const std::vector<cl::ThingsCaster> casters{{.first = 0, .count = 1, .entity = 2}};
  cl::ThingsDrawn drawn;
  drawn.meshes = s.meshes;
  drawn.casters = casters;
  std::vector<cl::LitThing> out;
  cl::lit_things(drawn, s.scene, out);
  CHECK(out.size() == 2u);
  if (out.size() != 2) return;
  CHECK(out[0].casts && out[0].first == 0);
  CHECK(out[1].first == 2 && out[1].count == 1 && near(out[1].least_light, 3));
}

// The game's own light at a thing's middle: brighter toward the grid's bright end, and what a value
// shows once the display has raised it, as light.
TEST(a_thing_knows_the_light_its_game_gives_it) {
  br::LightGrid grid;  // two points along x, the far one three times the near one
  for (int k = 0; k < 3; ++k) grid.cell[k] = 64;
  grid.count[0] = 2, grid.count[1] = grid.count[2] = 1;
  grid.points = {20, 20, 20, 40, 20, 0, 0, 0, 60, 60, 60, 120, 60, 0, 0, 0};
  const ba::MaterialLook look;
  cl::LitThing dim, lit;
  lit.lo[0] = 0, lit.hi[0] = float(128 * br::kUnitM);  // its middle at the far point
  cl::own_light(grid, look, dim);
  cl::own_light(grid, look, lit);
  // All round 20 stored, doubled, 0.6 of it, and 16; the side turned to the light (up: the engine's
  // +y) the one-sided 80 more; twice that is shown. No side is turned from it further than away.
  const auto shows = [](double stored) { return std::pow(stored * 2 / 255.0, 2.2); };
  constexpr size_t kUp = 2, kDown = 3;
  CHECK(near(dim.own[kUp][0], shows(40 + 80)));
  CHECK(near(dim.own[kDown][0], shows(40)));
  CHECK(near(dim.own[kUp][2], shows(40)));
  CHECK(lit.own[kUp][0] > 2 * dim.own[kUp][0] && lit.own[kUp][0] <= 2);
  // A game that adds twice the small even light to it is given no less, on every side.
  cl::LitThing shines;
  shines.least_light = 2;
  cl::own_light(grid, look, shines);
  CHECK(near(shines.own[kDown][0], shows(56)));
  CHECK(shines.own[kUp][0] > dim.own[kUp][0]);
}
