// What a texture of a classic game is made of (struck.hpp).
//
// ge:summary Each classic game's words for metal, stone, wood and earth, for the hit on a wall
// ge:keywords struck_surface texture-name words table
// ge:skill classic
// ge:test tests/classic_content_struck_test.cpp
#include "shooters_edge/classic/content/struck.hpp"

#include <span>
#include <string>

namespace ge::classic::content {
namespace {

using detail::SurfaceClass;

struct Word {
  std::string_view word;  // lower case, matched anywhere in the lower-cased name
  SurfaceClass cls;
};

// Quake: rusted and copper plate, its bases' panels and lifts; the dungeon's boards. "woodflr" is
// a floor of dark flagstones.
constexpr Word kV29[] = {
    {"woodflr", SurfaceClass::stone}, {"dung", SurfaceClass::wood},
    {"met", SurfaceClass::metal},     {"cop", SurfaceClass::metal},
    {"sfloor", SurfaceClass::metal},  {"comp", SurfaceClass::metal},
    {"plat", SurfaceClass::metal},    {"slip", SurfaceClass::metal},
    {"twall", SurfaceClass::metal},   {"light", SurfaceClass::metal},
    {"button", SurfaceClass::metal},  {"door", SurfaceClass::metal},
    {"m5_", SurfaceClass::metal},     {"grnd", SurfaceClass::dirt},
    {"box", SurfaceClass::wood},
};

// Quake II: everything built is steel, its crates too, so only what is not has a word.
constexpr Word kV38[] = {
    {"rock", SurfaceClass::stone},  {"cin", SurfaceClass::stone},
    {"con1_", SurfaceClass::stone}, {"con_", SurfaceClass::stone},
    {"brick", SurfaceClass::stone}, {"geowal_", SurfaceClass::stone},
    {"crys", SurfaceClass::stone},  {"blbk", SurfaceClass::stone},
    {"hall", SurfaceClass::stone},  {"grass", SurfaceClass::grass},
    {"mud", SurfaceClass::dirt},    {"dirt", SurfaceClass::dirt},
    {"sand", SurfaceClass::sand},   {"wood", SurfaceClass::wood},
    {"crate", SurfaceClass::metal},
};

// Quake III Arena: its folders say the place ("base_wall/", "gothic_block/"). A tech base's wall
// with no word of stone in its name is plate.
constexpr Word kV46[] = {
    {"concrete", SurfaceClass::stone}, {"tile", SurfaceClass::tile},
    {"dirt", SurfaceClass::dirt},      {"pewter", SurfaceClass::metal},
    {"chrome", SurfaceClass::metal},   {"bronze", SurfaceClass::metal},
    {"zinc", SurfaceClass::metal},     {"clang", SurfaceClass::metal},
    {"pipe", SurfaceClass::metal},     {"met5", SurfaceClass::metal},
    {"met2", SurfaceClass::metal},     {"rivet", SurfaceClass::metal},
    {"girder", SurfaceClass::metal},   {"lamp", SurfaceClass::metal},
    {"torch", SurfaceClass::metal},    {"block", SurfaceClass::stone},
    {"base_", SurfaceClass::metal},
};

struct Game {
  std::span<const Word> words;
  SurfaceClass otherwise;
};

Game game_of(brush::Family family) {
  switch (family) {
    case brush::Family::v38:
      return {kV38, SurfaceClass::metal};
    case brush::Family::v46:
      return {kV46, SurfaceClass::stone};
    case brush::Family::v29:
    case brush::Family::bsp2:
      break;
  }
  return {kV29, SurfaceClass::stone};
}

}  // namespace

SurfaceClass struck_surface(brush::Family family, std::string_view name) {
  std::string low(name);
  for (char& ch : low)
    if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
  const Game game = game_of(family);
  for (const Word& w : game.words)
    if (low.find(w.word) != std::string::npos) return w.cls;
  const SurfaceClass plain = detail::classify_name(low);
  return plain == SurfaceClass::unknown ? game.otherwise : plain;
}

SurfaceClass struck_surface(const brush::Map& map, const brush::Texture& texture) {
  if (texture.sky) return SurfaceClass::sky;
  if (texture.liquid != brush::Liquid::none) return SurfaceClass::liquid;
  return struck_surface(map.family, texture.name);
}

}  // namespace ge::classic::content
