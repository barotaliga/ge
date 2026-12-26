// A mesh drawn on the turntable (engine/overview/mesh_picture.hpp) under the caller's own light and
// with its texture read for its size: what a square facing the light and one facing away read,
// which axes the light is given in, and a fine checkerboard drawn small.
//
// ge:summary Tests: draw_turned under a caller's light and with a filtered texture
// ge:keywords overview draw_turned mesh-light ambient direct texture-filter mip-chain checkerboard
// ge:skill map-design testing
#include <algorithm>
#include <cstdint>
#include <cstdlib>

#include "check.hpp"
#include "overview/mesh_picture.hpp"

namespace ov = ge::overview;

namespace {

// A square 40 units wide in the plane y = 0, seen face on from the south; its texture `size`
// texels square, one colour or a checkerboard of single texels.
ov::Mesh square(int size, bool checks) {
  ov::Mesh m;
  const auto s = float(size);
  m.pos = {-20, 0, -20, 20, 0, -20, 20, 0, 20, -20, 0, 20};
  m.st = {0, s, s, s, s, 0, 0, 0};
  for (int i = 0; i < 4; ++i) m.rect.insert(m.rect.end(), {0, 0, s, s});
  m.idx = {0, 1, 2, 0, 2, 3};
  m.tw = m.th = size;
  for (int y = 0; y < size; ++y)
    for (int x = 0; x < size; ++x) {
      const uint8_t v = !checks ? 200 : (x + y) % 2 == 0 ? 255 : 0;
      m.tex.insert(m.tex.end(), {v, v, v, 255});
    }
  return m;
}

ov::TurnView face_on() {
  ov::TurnView v;
  v.width = v.height = 32;
  v.elevation_deg = 0;
  return v;
}

int middle(const ge::ui::Image& img) { return img.rgba[size_t(16 * 32 + 16) * 4]; }

int lit(const ov::Mesh& m, double yaw, const ov::MeshLight& light) {
  ov::TurnView v = face_on();
  v.yaw_deg = yaw;
  v.light = light;
  return middle(ov::draw_turned(m, v));
}

}  // namespace

TEST(overview_a_callers_light_is_ambient_and_direct_alone) {
  const ov::Mesh m = square(8, false);
  using Space = ov::MeshLight::Space;
  // To the light, from it, across it, and more than white.
  CHECK(lit(m, 0, {.ambient = 0.25f, .direct = 0.5f, .to_light = {0, 0, 3}}) == 150);
  CHECK(lit(m, 0, {.ambient = 0.25f, .direct = 0.5f, .to_light = {0, 0, -1}}) == 50);
  CHECK(lit(m, 0, {.ambient = 0.25f, .direct = 0.5f, .to_light = {1, 0, 0}}) == 50);
  CHECK(lit(m, 0, {.ambient = 0.8f, .direct = 0.8f, .to_light = {0, 0, 1}}) == 200);
  CHECK(lit(m, 0, {.ambient = 0.25f, .direct = 0.5f, .to_light = {0, 0, 0}}) == 50);
  // Turned by 60 degrees a light in the picture's space falls on it at 60 degrees, one in the
  // mesh's own (its south side is the one seen) turns with it.
  const ov::MeshLight still{.ambient = 0.25f, .direct = 0.5f, .to_light = {0, 0, 1}};
  const ov::MeshLight turning{
      .ambient = 0.25f, .direct = 0.5f, .to_light = {0, -1, 0}, .space = Space::kMesh};
  CHECK(lit(m, 60, still) == 100);
  CHECK(lit(m, 60, turning) == 150);
}

TEST(overview_a_fine_checkerboard_drawn_small_reads_grey) {
  const ov::Mesh m =
      square(300, true);  // over seven texels a pixel, and an odd size on the way down
  ov::TurnView v = face_on();
  v.light = ov::MeshLight{.ambient = 1, .direct = 0};
  const ge::ui::Image nearest = ov::draw_turned(m, v);
  v.filtered = true;
  const ge::ui::Image filtered = ov::draw_turned(m, v);
  int worst = 0, grain = 0;
  for (size_t i = 0; i < filtered.rgba.size(); i += 4) {
    worst = std::max(worst, std::abs(int(filtered.rgba[i]) - 128));
    grain = std::max(grain, std::abs(int(nearest.rgba[i]) - 128));
  }
  CHECK(worst <= 2);
  CHECK(grain > 60);
}

TEST(overview_a_filtered_texture_drawn_large_keeps_its_texels) {
  const ov::Mesh m = square(4, true);  // eight pixels a texel
  ov::TurnView v = face_on();
  v.light = ov::MeshLight{.ambient = 1, .direct = 0};
  v.filtered = true;
  v.px_per_unit = 0.8;
  const ge::ui::Image img = ov::draw_turned(m, v);
  // The middles of two texels side by side, black and white, and the grey between them.
  const auto at = [&](int x, int y) { return int(img.rgba[(size_t(y) * 32 + size_t(x)) * 4]); };
  CHECK(std::abs(at(4, 4) - at(12, 4)) > 150);
  CHECK(std::abs(at(8, 4) - 128) < 40);
}
