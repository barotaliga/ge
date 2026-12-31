// The BSP scene's upscaled textures in little memory (kits/brush/app/draw_data.hpp): held to
// `TextureSource::most_texels` the most upscaled are halved, all of them, colours and relief alike,
// down to the map's own size and never below it; and once the finer levels are given back
// (`free_finer_textures`) a colour is still read, off the level that is left.
//
// ge:summary Tests a BSP scene's upscaled textures held to a texel budget and given back once drawn
// ge:keywords test brush scene texture-source most_texels budget halved free_finer_textures memory
// ge:skill brush testing
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "brush/app/draw_data.hpp"
#include "brush/app/overview_floors.hpp"
#include "brush/write.hpp"
#include "check.hpp"

namespace ba = ge::brush::app;

namespace {

constexpr uint32_t kTimes = 4;

// Every texture four times the map's size, in stripes a texel wide (40 and 80: 60 halved), with a
// relief of the same.
void stripes(uint32_t w, uint32_t h, std::vector<uint8_t>* rgba) {
  rgba->resize(size_t(w) * h * 4);
  for (size_t i = 0; i < rgba->size(); ++i) (*rgba)[i] = i / 4 % 2 == 0 ? 40 : 80;
}

bool finer(void*, std::string_view, uint32_t w, uint32_t h, std::span<const uint8_t>,
           std::span<const uint8_t>, std::vector<uint8_t>* rgba) {
  stripes(w * kTimes, h * kTimes, rgba);
  return true;
}

bool relief(void*, std::string_view, uint32_t w, uint32_t h, std::vector<uint8_t>* rgba) {
  stripes(w, h, rgba);
  return true;
}

ba::Scene hall(const ba::TextureSource& source) {
  ba::Pack pack;
  std::string error;
  CHECK_MSG(ge::brush::write_bsp(ge::brush::sample_fixture(), ge::brush::Family::v29, &pack.bytes,
                                 &error),
            error);
  pack.files.push_back({"maps/hall.bsp", 0, uint32_t(pack.bytes.size())});
  std::vector<uint8_t> palette(768);
  for (size_t i = 0; i < palette.size(); i++) palette[i] = uint8_t(i / 3);
  ba::Scene scene;
  CHECK_MSG(ba::load_scene(pack, "maps/hall.bsp", palette, &scene, &error, source), error);
  return scene;
}

uint64_t own_texels(const ba::Scene& scene) {
  uint64_t n = 0;
  for (const auto& t : scene.map.textures) n += uint64_t(t.width) * t.height;
  return n;
}

const uint8_t* at_corner(const ba::Atlas& atlas, const ba::DrawVertex& v) {
  return &atlas.levels[0][(size_t(v.rect[1]) * atlas.width + size_t(v.rect[0])) * 4];
}

}  // namespace

TEST(textures_past_the_room_are_halved_until_they_fit) {
  const ba::Scene own = hall({});
  ba::TextureSource source{finer, nullptr, relief};
  const ba::Scene whole = hall(source);
  CHECK(whole.textures.finer == 2);
  source.most_texels = own_texels(own) * 5;  // room for twice the size, not for four times
  const ba::Scene half = hall(source);
  CHECK(half.textures.finer == 1);
  source.most_texels = 1;  // never below the map's own
  const ba::Scene least = hall(source);
  CHECK(least.textures.finer == 0);
  CHECK(own.vertices.size() == half.vertices.size() && !own.vertices.empty());
  bool halved = false;
  for (size_t i = 0; i < own.vertices.size(); ++i) {
    const float w = own.vertices[i].rect[2];
    CHECK(least.vertices[i].rect[2] == w);
    if (whole.vertices[i].rect[2] != w * 4) continue;  // the sky's and a liquid's stay the map's
    CHECK(half.vertices[i].rect[2] == w * 2 && half.vertices[i].st[0] == own.vertices[i].st[0] * 2);
    CHECK(at_corner(whole.textures, whole.vertices[i])[0] == 40);
    const int colour = at_corner(half.textures, half.vertices[i])[0];
    CHECK(colour > 55 && colour < 66);  // the two stripes' mean, in light or in numbers
    CHECK(at_corner(whole.surface, whole.vertices[i])[0] == 40);
    const int slope = at_corner(half.surface, half.vertices[i])[0];
    CHECK(slope > 55 && slope < 66);
    halved = true;
  }
  CHECK(halved);
}

TEST(a_colour_is_still_read_once_the_finer_levels_are_given_back) {
  ba::Scene scene = hall({finer, nullptr});
  const ba::DrawVertex& v = scene.vertices.front();
  const uint32_t x = uint32_t(v.rect[0]) + 5, y = uint32_t(v.rect[1]) + 6;
  const ba::Atlas& a = scene.textures;
  CHECK(a.texel(x, y) == &a.levels[0][(size_t(y) * a.width + x) * 4]);
  const uint8_t coarse = a.levels[2][(size_t(y >> 2) * (a.width >> 2) + (x >> 2)) * 4];
  ba::free_finer_textures(scene);
  CHECK(a.levels[0].capacity() == 0 && a.levels[1].capacity() == 0 && !a.levels[2].empty());
  CHECK(a.texel(x, y)[0] == coarse);
  // The map from above and a thing's icon are drawn off what is left, in its texels.
  const ge::overview::Mesh box = ba::overview_box(scene);
  CHECK(box.tw == int(a.width >> 2) && box.tex.size() == size_t(box.tw) * size_t(box.th) * 4);
  CHECK(box.rect[2] == v.rect[2] / 4 && box.st[0] == v.st[0] / 4);
}
