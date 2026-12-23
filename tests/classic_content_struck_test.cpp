// What a classic game's textures are made of, for the hit on them
// (shooters_edge/classic/content/struck.hpp): each game's own names, the engine's plain words after
// them, and what most of that game's walls are when a name says nothing.
//
// ge:summary Tests: a classic map's texture by its name is metal, stone, wood or earth
// ge:keywords struck_surface texture-name surface-class metal copper crate
// ge:skill classic
#include "shooters_edge/classic/content/struck.hpp"

#include "check.hpp"

namespace {

using ge::brush::Family;
using ge::classic::content::struck_surface;
using ge::detail::SurfaceClass;

TEST(quakes_copper_and_plate_are_metal_and_its_flagstones_stone) {
  for (const char* metal : {"cop1_1", "wizmet1_2", "metal5_2", "sfloor4_2", "comp1_4", "+0button"})
    CHECK(struck_surface(Family::v29, metal) == SurfaceClass::metal);
  for (const char* stone : {"city2_5", "wbrick1_5", "woodflr1_5", "wall14_5", "azwall1_5"})
    CHECK(struck_surface(Family::v29, stone) == SurfaceClass::stone);
  CHECK(struck_surface(Family::v29, "wizwood1_5") == SurfaceClass::wood);
  CHECK(struck_surface(Family::v29, "dung01_3") == SurfaceClass::wood);
  CHECK(struck_surface(Family::v29, "ground1_6") == SurfaceClass::dirt);
  CHECK(struck_surface(Family::bsp2, "COP1_1") == SurfaceClass::metal);  // any case, big maps too
}

TEST(quake_iis_world_is_steel_but_for_what_its_names_say_is_not) {
  for (const char* steel : {"e1u1/crate1_1", "e1u1/box1_3", "e2u3/floor1_6", "e1u2/troof4_2",
                            "e2u3/blume6_1", "e2u2/mine04_1", "e1u1/ggrat2_1"})
    CHECK(struck_surface(Family::v38, steel) == SurfaceClass::metal);
  for (const char* stone : {"e1u3/cindr2_1", "e2u1/rocks19_1", "e1u3/con_flr1_1", "e3u1/brick1_1"})
    CHECK(struck_surface(Family::v38, stone) == SurfaceClass::stone);
  CHECK(struck_surface(Family::v38, "e1u1/grass1_7") == SurfaceClass::grass);
}

TEST(quake_iiis_folders_say_the_place_and_its_names_the_stuff) {
  for (const char* metal : {"textures/base_trim/pewter", "textures/base_wall/patch10shiny",
                            "textures/base_floor/clangdark", "textures/gothic_floor/metalbridge06"})
    CHECK(struck_surface(Family::v46, metal) == SurfaceClass::metal);
  for (const char* stone : {"textures/gothic_block/blocks18c", "textures/base_floor/concrete",
                            "textures/gothic_trim/stucco7top"})
    CHECK(struck_surface(Family::v46, stone) == SurfaceClass::stone);
}

TEST(a_textures_own_marks_go_before_its_name) {
  ge::brush::Map map;
  map.family = Family::v38;
  ge::brush::Texture t;
  t.name = "e1u1/metal1_1";
  CHECK(struck_surface(map, t) == SurfaceClass::metal);
  t.liquid = ge::brush::Liquid::water;
  CHECK(struck_surface(map, t) == SurfaceClass::liquid);
  t.liquid = ge::brush::Liquid::none;
  t.sky = true;
  CHECK(struck_surface(map, t) == SurfaceClass::sky);
}

}  // namespace
