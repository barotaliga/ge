// HOW A GAME'S MAPS ARE LIT AND DRESSED: one row a classic game for what the shared picture code
// needs to know of the maps it was made for, so that code asks the row and never which game it is.
//
// The row is the MAP's game's, not the played one's: another game's map played by remix keeps the
// light it was built for. `map_look` finds it by the map's own marks (its family and its version);
// the next game's maps are a row in `kMapLooks`, and nothing that draws is touched.
//
// A question about the file's FORM (how its light is packed, whether it has clip hulls or brushes)
// is not here: that is the family's to say, wherever it is read.
//
// ge:summary A classic game's maps' look as a row: living light, lamps, sky, air, model light
// ge:keywords map-look map_look kmaplooks map-row living-light lamp-set lamp-suits sky-last
// ge:keywords own-air field-glow texture-rate model-light teleports-by-target lights-coloured
// ge:skill classic render
// ge:test tests/classic_map_look_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "brush/map.hpp"

namespace ge::classic {

// How a map is lit by the living light (r_living).
struct LivingLook {
  double learn = 0;     // relight::Spec::learn: how far its lamps learn from its painted light
  double mood = 0;      // r_living_mood
  double bright = 1.2;  // r_living_bright: a version 29 map halfway to how it was first shown
  double dark = 0;      // r_living_dark
  double shadows = 0;   // r_living_shadows: brush::LivingInput::lean
  // The share of that light a fog in the air gives back (render::FlatFog::tint): as bright as the
  // walls it hides look by it, so a lit hall's fog glows and a dark one's stays dark.
  double fog = 0.24;
  // How much light our sky gives as the map's lamp (Options::living_sky), before `bright`: about
  // 120 over it in the later families. A version 29 map's yards dim with its rooms.
  double sky = 60;
};

// Which maps want caged electric lamps where their lights are unseen, and not torches.
enum class LampSuit : uint8_t {
  told,    // the map says: its `worldtype`, else tubes and no torch among its things
  always,  // every one is a base
  walls,   // the ones not built of a castle's textures (`stone`)
};
struct LampRow {
  const char* set = "";  // ours, in the game's style: content/models/<set>/
  LampSuit suit = LampSuit::told;
  // `walls`: the words of a castle's textures' names, and those of ground that is no wall.
  std::span<const std::string_view> stone = {}, ground = {};
  bool own_torch = false;  // its files hold a torch of its own (client/hung_lamps.hpp's kGameTorch)
};

// What r_colored_lights 2 ("as the game's own renderer first drew it") shows of a light's colour.
enum class FirstColours : uint8_t {
  lit_file,  // grey, unless a file beside the map colours it
  hardware,  // the 3D-card renderer's in colour, the software one's grey
  always,
};

// A model's light off the floor under it, in every look but the materials'.
struct ModelLight {
  float ambient = 0.75f;   // the floor's light from every side
  float shade = 0.6f;      // and from above and ahead
  float back = 0;          // of the shade, what a face turned away from it loses
  float reach = 512;       // how far down the floor is looked for, units
  bool fixed_way = false;  // the shade comes down `way` whoever looks (else a little from the eye)
  double way[3] = {0, 0, 0};
  // The software renderer's: read down the tree from the model's own origin by a luxel's brightest
  // channel, a moment's light in its shade too, and no texel of its skin glowing.
  bool soft_by_tree = false;
  bool soft_glow = true;
  bool sprites_fade = false;  // a see-through sprite blends (else it adds its light)
  bool fixed_shadow = true;   // r_shadows' flat shadow falls one way (else toward the turned model)
  // Its things carry their powers' look themselves (power_shells.hpp's PowerIn::q2).
  bool powers_told = false;
};

struct MapLook {  // NOLINT(clang-analyzer-optin.performance.Padding): a row a game, by subject
  std::string_view game;  // the content row's id (content/profile.hpp)
  // The maps that are its own: of these families and, where two games share a family, this
  // version (0: any).
  brush::Family first = brush::Family::v29, last = brush::Family::v29;
  int32_t version = 0;

  LivingLook living{};
  LampRow lamps{};
  ModelLight models{};
  FirstColours first_colours = FirstColours::always;

  // Its software and 3D-card renderers' light is the content row's (else its materials').
  bool light_by_row = false;
  // THE SKY. Drawn last, behind all the map's visibility let through; ours in its place picked by
  // what its sky box shows; kept, it is played off the map's materials.
  bool sky_last = false;
  bool sky_by_box = false;
  bool sky_in_materials = false;
  // THE AIR ends in the very colour the map gives it, dark on a dark night: no light is added.
  bool own_air = false;
  // Its teleporter fields' share of the picture: a see-through glow, never the server's to keep
  // solid (0: a liquid as any other).
  double field_glow = 0;
  double texture_rate = 0;  // its animated textures' frames a second (0: the renderer's own)
  // Its teleporters are brushes that name where they lead (else classic/teleporters.hpp reads
  // them).
  bool teleports_by_target = false;
};

// Every game's row, in the order of their families.
std::span<const MapLook> map_looks();
// The row of the game whose map is of `family` and `version` (its header's).
const MapLook& map_look(brush::Family family, int32_t version);
const MapLook& map_look(const brush::Map& map);

}  // namespace ge::classic
