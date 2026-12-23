// WHAT A CREATURE THROWS IS MADE OF: a substance as numbers, the same in the air (render/glob.hpp),
// in the drops it sheds and where it lands (render/splat.hpp), so the acid on the wall is the acid
// that flew there. The shader's half is wgsl/goo.wgsl.
//
// A substance is lit by the room like anything else and adds what it is on top of that:
// - `clear_m`: how far light goes into it. Acid is bright where it is thin and deep where it is
//   thick, and what is behind it shows through; meat and lava hide it.
// - `gloss`: how wet its skin is: a hard glint of the light on it and the room mirrored at its rim.
// - `glow`: its own light, from all through it.
// - `heat_k`: how hot it is: it glows as anything that hot does, and where it cools a black crust
//   closes over it with the heat left in the cracks.
// - `dark`: how much light it swallows: a body of nothing, with its light only at its rim.
//
// ge:summary Substances creatures throw: acid, lava, flesh, void, phlegm, as numbers for the GPU
// ge:keywords render goo substance material acid lava flesh blood void phlegm wet translucent glow
// ge:keywords crust monster projectile goo_kinds goo_kind goo-table
// ge:skill render
// ge:test tests/render_glob_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "render/blackbody.hpp"

namespace ge::render {

struct Goo {
  std::string_view id;
  float body[3] = {0.5f, 0.5f, 0.5f};  // its own colour in white light, linear
  float clear_m = 0.05f;
  float glow[3] = {0, 0, 0};
  float glow_keys = 0;  // whites the eye is adapted to
  float gloss = 1;      // 0 matt .. 1 wet
  float heat_k = 0;     // 0 cold
  float dark = 0;       // 0..1
  float grain = 1;      // how fine what is in it is (its bubbles, fibres, crust), 1 a glob's own
};
// "goo.acid", "goo.lava", "goo.flesh", "goo.void", "goo.phlegm", "goo.blood", "goo.steel"
// (a cable's).
std::span<const Goo> goo_kinds();
const Goo* goo_kind(std::string_view id);  // null: none by that name
uint32_t goo_index(const Goo* kind);       // null: the first

// The light a thing is shaded by, of the way a game says most of it comes from: `out[0..2]` the
// unit way to it and `out[3]` its share of all the light there. With no way given it stands high
// over `normal`, a little aside, for a light straight on shows no thickness.
void goo_light(const float toward[3], const double normal[3], float out[4]);

inline constexpr int kMaxGoo = 8;

// wgsl/goo.wgsl's GooRow and GooTable.
struct GpuGoo {
  float body[3], clear;
  float glow[3], gloss;
  float heat, dark, grain, broken;
};
struct GpuGooTable {
  float now, pixel, pad[2];
  GpuGoo kinds[kMaxGoo];
  float heat[kBlackbodyRows][4];
};
void fill_goo(GpuGooTable& table);

}  // namespace ge::render
