// The substances' table.
//
// ge:summary The substances' numbers and the table the shaders read them from
// ge:keywords render goo substance acid lava flesh void phlegm blood table fill_goo
// ge:skill render
// ge:test tests/render_glob_test.cpp
#include "render/goo.hpp"

#include <algorithm>
#include <cstring>

#include "core/math.hpp"

namespace ge::render {

namespace {

constexpr Goo kKinds[] = {
    {.id = "goo.acid",
     .body = {0.36f, 0.62f, 0.05f},
     .clear_m = 0.09f,
     .glow = {0.32f, 0.85f, 0.04f},
     .glow_keys = 1.1f},
    {.id = "goo.lava",
     .body = {0.045f, 0.036f, 0.032f},
     .clear_m = 0.001f,
     .gloss = 0.12f,
     .heat_k = 1750},
    {.id = "goo.flesh",
     .body = {0.46f, 0.085f, 0.055f},
     .clear_m = 0.012f,
     .gloss = 0.85f,
     .grain = 1.4f},
    {.id = "goo.void",
     .body = {0.03f, 0.012f, 0.045f},
     .clear_m = 0.002f,
     .glow = {0.62f, 0.13f, 1.0f},
     .glow_keys = 5,
     .gloss = 0.5f,
     .dark = 1},
    {.id = "goo.phlegm",
     .body = {0.52f, 0.5f, 0.2f},
     .clear_m = 0.05f,
     .glow = {0.5f, 0.6f, 0.1f},
     .glow_keys = 0.12f},
    {.id = "goo.blood",
     .body = {0.21f, 0.008f, 0.006f},
     .clear_m = 0.006f,
     .gloss = 1,
     .grain = 1.2f},
    {.id = "goo.steel", .body = {0.16f, 0.16f, 0.17f}, .clear_m = 0.001f, .gloss = 0.7f},
};
static_assert(std::size(kKinds) <= kMaxGoo);

}  // namespace

std::span<const Goo> goo_kinds() { return kKinds; }

const Goo* goo_kind(std::string_view id) {
  for (const Goo& g : kKinds) {
    if (g.id == id) return &g;
  }
  return nullptr;
}

uint32_t goo_index(const Goo* kind) {
  return kind == nullptr ? 0u : static_cast<uint32_t>(kind - kKinds);
}

void fill_goo(GpuGooTable& table) {
  table = GpuGooTable{};
  for (size_t i = 0; i < std::size(kKinds); ++i) {
    const Goo& g = kKinds[i];
    GpuGoo& o = table.kinds[i];
    for (int k = 0; k < 3; ++k) {
      o.body[k] = g.body[k];
      o.glow[k] = g.glow[k] * g.glow_keys;
    }
    o.clear = g.clear_m;
    o.gloss = g.gloss;
    o.heat = g.heat_k;
    o.dark = g.dark;
    o.grain = g.grain;
  }
  std::memcpy(table.heat, blackbody_rows().rows, sizeof table.heat);
}

void goo_light(const float toward[3], const double normal[3], float out[4]) {
  constexpr double kHigh[3] = {0.37, 0.71, 0.29};
  const double told = core::hypot3(toward[0], toward[1], toward[2]);
  const bool known = told > 0.001;
  double way[3];
  for (int k = 0; k < 3; ++k) way[k] = known ? double{toward[k]} : kHigh[k] + 0.48 * normal[k];
  const double size = core::hypot3(way[0], way[1], way[2]);
  for (int k = 0; k < 3; ++k) out[k] = static_cast<float>(way[k] / size);
  // Some always comes from the room round it, and some always from the lamp.
  out[3] = known ? static_cast<float>(std::clamp(told, 0.4, 0.85)) : 0.55f;
}

}  // namespace ge::render
