// WHAT A TEXTURE IS MADE OF, and what that does to it up close. A small texture's grain says how
// much a surface varies, never how: the same speckle is pits in stone, scuffs on steel, flakes in
// rust, blades in grass. The material says how. It comes from the texture's name where the name
// tells, else from the picture, and one texture may hold several: rust and verdigris on a metal,
// moss on a stone, told apart by their colour a texel at a time.
//
// ge:summary The materials a texture is made of, from its name and its colours, and how each
// ge:summary breaks up
// ge:keywords material kind classify name rust verdigris moss metal stone wood grass blueprint
// ge:skill textures
// ge:test tests/blueprint_grow_test.cpp
#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

#include "blueprint/colour.hpp"

namespace ge::blueprint {

struct Reading;  // reader.hpp

enum class Kind : uint8_t {
  unknown,
  stone,
  brick,
  plaster,
  metal,
  wood,
  dirt,
  grass,
  glass,
  fluid,
  cloth,
  count
};
std::string_view kind_name(Kind k);
Kind kind_of_name(std::string_view texture_name);

// How a material looks closer than its source shows.
struct Habit {
  float drawn = 0.0f;  // how far all that is painted on it is shape, none of it grain
  // The flakes a texel's grain breaks into.
  float ragged = 0.5f;   // how far a flake's outline strays, texels
  float crisp = 6.0f;    // how hard a flake's edge is
  float stretch = 1.0f;  // how much longer than wide, along the fibres
  // The finer grain nobody drew: its strength against the grain that was, and its shape.
  float fine = 0.5f;
  float pits = 0.0f;       // -1 raised grit .. 1 pits
  float fibre = 0.0f;      // 0 even .. 1 all along the fibres
  float facet = 0.0f;      // how steeply a flake leans, a slope: stone breaks into planes
  float scratches = 0.0f;  // long thin cuts across the grain
  float square = 0.0f;     // how flat its faces are and how short its bevels, 0 round .. 1
  float wear = 0.0f;       // how much a proud edge is rubbed bright and smooth
  float lamp = 0.05f;      // how strongly the painter's lamp lights the marks in the colour map
  // Depth, texels a unit of lightness, for the flakes and for the fine grain.
  float flake_relief = 2.0f;
  float fine_relief = 2.0f;
  float rough = 0.8f;
  float metal = 0.0f;
  float rough_swing = 0.5f;  // how the grain moves the roughness: + dark is rougher
};
const Habit& habit_of(Kind k);

// What stands where: a texture may hold several materials, and each texel has its own habit.
struct Makeup {
  Kind kind = Kind::unknown;  // what most of it is
  int w = 0, h = 0;           // texels
  std::vector<Habit> habit;   // a texel each, mixed by how likely it is each material
  Plane blades;               // 0..1 a texel: where grass grows
  // What the name says beyond what was read, added to the roughness and the metal: a texel each.
  Plane rougher, metaller;
  Plane fibre_x, fibre_y;  // the way the fibres run, a texel each, unit
};
Makeup makeup_of(const LabPlanes& source, const Reading& r, Kind hint);

}  // namespace ge::blueprint
