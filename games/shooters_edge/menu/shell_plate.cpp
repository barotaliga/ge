// The shell's plate baked and lit (shell_plate.hpp).
//
// ge:summary The plate's recipe, the tile baked, the light laid over the whole picture
// ge:keywords shell plate metal tread recipe light vignette bake_plate
// ge:skill ui textures
// ge:test tests/shooters_edge_loading_page_test.cpp
#include "shooters_edge/menu/shell_plate.hpp"

#include <algorithm>
#include <cmath>
#include <string_view>

#include "core/output.hpp"
#include "texgen/bake.hpp"
#include "texgen/recipe.hpp"

namespace shooters_edge::menu {

namespace tg = ge::texgen;

namespace {

constexpr double kTile = 0.5;  // the tile's side, a share of the picture's height
constexpr std::string_view kTread = R"(texture shell_tread
size 512
seed 7
surface metal
layer fill color=#34363a height=0.4 rough=0.5 metal=0.9
layer noise kind=perlin period=3 octaves=5 color=#2a2b2f color2=#404247 blend=mix amount=0.6
layer studs rows=10 cols=10 shape=bar size=0.72 depth=0.22 color=#50535a amount=0.6
layer scratches count=90 length=0.12 amount=0.25 color=#7c8088
layer grime amount=0.45
)";

// A map's channel at tile coordinates (texels, wrapped), blended between its four texels.
float texel(const std::vector<uint8_t>& map, int size, float x, float y, int c) {
  const float fx = std::floor(x), fy = std::floor(y);
  const int mask = size - 1;  // the tile is a power of two
  const int x0 = static_cast<int>(fx) & mask, y0 = static_cast<int>(fy) & mask;
  const int x1 = (x0 + 1) & mask, y1 = (y0 + 1) & mask;
  const auto at = [&](int px, int py) {
    return static_cast<float>(map[(static_cast<size_t>(py) * size + px) * 4 + c]);
  };
  const float tx = x - fx, ty = y - fy;
  const float top = at(x0, y0) + (at(x1, y0) - at(x0, y0)) * tx;
  const float low = at(x0, y1) + (at(x1, y1) - at(x0, y1)) * tx;
  return (top + (low - top) * ty) / 255.0f;
}

}  // namespace

ge::ui::Image bake_plate(int w, int h) {
  ge::ui::Image out = ge::ui::make_image(w, h, ge::ui::hex(0x17181a));
  const tg::ParseResult read = tg::parse_recipe(kTread);
  const tg::BakeResult baked = read.errors.empty() ? tg::bake(read.recipe, {}) : tg::BakeResult{};
  if (!read.errors.empty() || !baked.ok()) {
    ge::core::output::error(
        "shooters_edge: the shell's plate did not bake: " +
        tg::format_diagnostics(read.errors.empty() ? baked.errors : read.errors, "shell_tread") +
        "; next: fix its recipe in games/shooters_edge/menu/shell_plate.cpp");
    return out;
  }
  const tg::Maps& m = baked.maps;
  const auto& albedo = m.rgba[static_cast<size_t>(tg::MapKind::albedo)];
  const auto& normal = m.rgba[static_cast<size_t>(tg::MapKind::normal)];
  const auto& orm = m.rgba[static_cast<size_t>(tg::MapKind::orm)];
  const auto tile = static_cast<float>(kTile);
  const float per_px = static_cast<float>(m.size / (kTile * h));
  const auto fw = static_cast<float>(w), fh = static_cast<float>(h);
  // One lamp in front of the plate, over the middle and a little above it, everything in heights
  // of the picture; the eye straight ahead.
  constexpr float kLampX = 0, kLampY = -0.3f, kLampZ = 0.62f;
  for (int y = 0; y < h; ++y) {
    const float v = (static_cast<float>(y) + 0.5f) / fh - 0.5f;
    for (int x = 0; x < w; ++x) {
      const float u = (static_cast<float>(x) + 0.5f - 0.5f * fw) / fh;
      const float tx = (u + 8 * tile) * fh * per_px, ty = (v + 8 * tile) * fh * per_px;
      const float nx = texel(normal, m.size, tx, ty, 0) * 2 - 1;
      const float ny = 1 - texel(normal, m.size, tx, ty, 1) * 2;  // y down the picture
      const float nz = texel(normal, m.size, tx, ty, 2) * 2 - 1;
      float lx = kLampX - u, ly = kLampY - v, lz = kLampZ;
      const float d2 =
          lx * lx * 0.45f + ly * ly + lz * lz;  // a wide lamp: it falls off slowly across
      const float inv = 1 / std::sqrt(lx * lx + ly * ly + lz * lz);
      lx *= inv, ly *= inv, lz *= inv;
      const float fall = 0.46f / (0.08f + d2);
      const float lit = std::max(0.0f, nx * lx + ny * ly + nz * lz);
      const float hz = lz + 1, hn = 1 / std::sqrt(lx * lx + ly * ly + hz * hz);
      const float half = std::max(0.0f, (nx * lx + ny * ly + nz * hz) * hn);
      const float h4 = half * half * half * half, h16 = h4 * h4 * h4 * h4;
      const float rough = texel(orm, m.size, tx, ty, 1), occ = texel(orm, m.size, tx, ty, 0);
      const float shine = h16 * h16 * (1 - rough) * 0.2f;
      uint8_t* px = &out.rgba[(static_cast<size_t>(y) * w + x) * 4];
      for (int c = 0; c < 3; ++c) {
        const float a = texel(albedo, m.size, tx, ty, c);
        const float s = occ * (a * (0.18f + 0.8f * lit * fall) + shine * fall);
        px[c] = static_cast<uint8_t>(std::lround(std::clamp(s, 0.0f, 1.0f) * 255));
      }
    }
  }
  return out;
}

}  // namespace shooters_edge::menu
