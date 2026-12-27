// The games' map rows (map_look.hpp).
//
// ge:summary kMapLooks: each classic game's maps' light, lamps, sky, air and models' light
// ge:keywords map-look map_look kmaplooks lamps_foundry lamps_gothic lamps_works
// ge:skill classic render
// ge:test tests/classic_map_look_test.cpp
#include "shooters_edge/classic/map_look.hpp"

#include "shooters_edge/classic/rtcw_map.hpp"

namespace ge::classic {

namespace {

using brush::Family;

// A castle's textures: the third family's sets are named for what they are.
constexpr std::string_view kStone[] = {"gothic", "stone", "castle", "church", "medieval"};
// Return to Castle Wolfenstein's castles name their walls by the place too; the snow round one is
// no wall.
constexpr std::string_view kStonePlaces[] = {"gothic", "stone",   "castle",    "church", "medieval",
                                             "crypt",  "cathedr", "graveyard", "chat"};
constexpr std::string_view kSnowGround[] = {"snow", "terrain"};

// The third family's light, both games': its lamps learn a little from the painted light.
constexpr LivingLook kThirdLiving = {
    .learn = 0.03, .mood = 1, .bright = 2.6, .dark = 0.7, .shadows = 1, .fog = 0.35, .sky = 46};
// The same over open ground painted dark: it takes far less of the sky, and its painted light is
// left as it is.
constexpr LivingLook dark_ground(LivingLook look) {
  look.sky = 5;
  look.shadows = 0;
  return look;
}
constexpr double kThirdFieldGlow = 0.9;

constexpr double kDiagonal = 0.70710678118654752;

constexpr MapLook kMapLooks[] = {
    {
        .game = "q1",
        .first = Family::v29,
        .last = Family::bsp2,
        .lamps = {.set = "lamps", .suit = LampSuit::told, .own_torch = true},
        .first_colours = FirstColours::lit_file,
        .light_by_row = true,
    },
    {
        .game = "q2",
        .first = Family::v38,
        .last = Family::v38,
        .living = {.learn = 0.03,
                   .mood = 1,
                   .bright = 3,
                   .dark = 2,
                   .shadows = 1,
                   .fog = 0.35,
                   .sky = 40},
        .lamps = {.set = "lamps_foundry", .suit = LampSuit::always},
        // The floor's light in full from every side, as much again toward a light fixed 45 degrees
        // above the map's +x, and a face turned away from it losing 0.3 of that.
        .models = {.ambient = 1,
                   .shade = 1,
                   .back = 0.3f,
                   .reach = 8192,
                   .fixed_way = true,
                   .way = {kDiagonal, kDiagonal, 0},
                   .soft_by_tree = true,
                   .soft_glow = false,
                   .sprites_fade = true,
                   .fixed_shadow = false,
                   .powers_told = true},
        .first_colours = FirstColours::hardware,
        .light_by_row = true,
        .sky_last = true,
        .sky_by_box = true,
        .texture_rate = 2,
    },
    {
        .game = "q3",
        .first = Family::v46,
        .last = Family::v46,
        .living = kThirdLiving,
        .lamps = {.set = "lamps_gothic", .suit = LampSuit::walls, .stone = kStone},
        .sky_in_materials = true,
        .field_glow = kThirdFieldGlow,
        .teleports_by_target = true,
    },
    {
        .game = "rtcw",
        .first = Family::v46,
        .last = Family::v46,
        .version = kRtcwMapVersion,
        .living = dark_ground(kThirdLiving),
        .lamps = {.set = "lamps_works",
                  .suit = LampSuit::walls,
                  .stone = kStonePlaces,
                  .ground = kSnowGround},
        .sky_in_materials = true,
        .own_air = true,
        .field_glow = kThirdFieldGlow,
        .teleports_by_target = true,
    },
};

}  // namespace

std::span<const MapLook> map_looks() { return kMapLooks; }

const MapLook& map_look(brush::Family family, int32_t version) {
  const MapLook* found = &kMapLooks[0];
  for (const MapLook& row : kMapLooks) {
    if (family < row.first || family > row.last) continue;
    if (row.version != 0 && row.version != version) continue;
    found = &row;  // a row that names a version stands after the one that takes any
  }
  return *found;
}

const MapLook& map_look(const brush::Map& map) { return map_look(map.family, map.version); }

}  // namespace ge::classic
