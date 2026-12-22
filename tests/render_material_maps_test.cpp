// A skin's material pictures packed for the GPU (engine/render/material_maps.hpp): the layers hold
// what they say at the colour's size, stand-ins where a picture is missing, no third layer without
// a light of its own; a mip averages colours as light, and normals that point apart under it
// become roughness while flat ones leave it alone.
//
// ge:summary Tests for the packed material pictures: layers, stand-ins, mips, normals to roughness
// ge:keywords test render material maps pack_material_maps mip toksvig resample
// ge:skill render testing
#include <vector>

#include "check.hpp"
#include "render/material_maps.hpp"

namespace {

using namespace ge::render;
using ge::assets::Image;

Image flat(int w, int h, uint8_t r, uint8_t g, uint8_t b) {
  const uint8_t texel[4] = {r, g, b, 255};
  Image i{w, h, std::vector<uint8_t>(static_cast<size_t>(w) * h * 4)};
  for (size_t k = 0; k < i.rgba.size(); ++k) i.rgba[k] = texel[k % 4];
  return i;
}

const uint8_t* texel(const MaterialMaps& m, size_t level, size_t layer, size_t i) {
  const size_t w = m.width >> level, h = m.height >> level;
  return &m.levels[level][(layer * w * h + i) * 4];
}

}  // namespace

TEST(the_layers_hold_the_pictures_and_their_stand_ins) {
  const Image colour = flat(8, 4, 10, 20, 30), surface = flat(2, 2, 40, 50, 60);
  const Image glow = flat(4, 4, 70, 80, 90);
  const MaterialMaps m = pack_material_maps({&colour, nullptr, &surface, &glow});
  CHECK(m.width == 8 && m.height == 4 && m.layers == 3 && m.levels.size() == 4);
  const uint8_t* c = texel(m, 0, 0, 5);
  const uint8_t* s = texel(m, 0, 1, 5);
  const uint8_t* e = texel(m, 0, 2, 5);
  CHECK(c[0] == 10 && c[1] == 20 && c[2] == 30 && c[3] == 40);
  CHECK(s[0] == 128 && s[1] == 128 && s[2] == 50 && s[3] == 60);
  CHECK(e[0] == 70 && e[1] == 80 && e[2] == 90);
  const MaterialMaps bare = pack_material_maps({&colour, nullptr, nullptr, nullptr, 0.2f, 1});
  CHECK(bare.layers == 2 && texel(bare, 0, 1, 0)[2] == 51 && texel(bare, 0, 1, 0)[3] == 255);
  CHECK(texel(bare, 0, 0, 0)[3] == 255);
  CHECK(pack_material_maps({}).levels.empty());
}

TEST(a_mip_averages_light_and_turns_a_normals_spread_into_roughness) {
  Image colour = flat(2, 2, 0, 0, 0), normal = flat(2, 2, 128, 128, 255);
  const Image surface = flat(2, 2, 255, 51, 0);
  for (size_t t : {0, 3}) colour.rgba[t * 4] = 255;
  const MaterialMaps even = pack_material_maps({&colour, &normal, &surface});
  CHECK(even.levels.size() == 2);
  CHECK(texel(even, 1, 0, 0)[0] == 188);  // half the light, not half the byte
  CHECK(texel(even, 1, 1, 0)[2] == 51 && texel(even, 1, 1, 0)[0] == 128);
  for (size_t t = 0; t < 4; ++t) normal.rgba[t * 4] = t % 2 == 0 ? 40 : 216;
  const MaterialMaps rough = pack_material_maps({&colour, &normal, &surface});
  CHECK(texel(rough, 1, 1, 0)[0] == 128 && texel(rough, 1, 1, 0)[2] > 150);
}
