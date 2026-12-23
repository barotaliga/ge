// Other moons' faces: the embedded PNGs decoded and uploaded with their mips (render/moon_maps.hpp
// says what each map is).
//
// ge:summary Other moons' maps decoded from their embedded PNGs and uploaded as mipmapped arrays
// ge:keywords render moons moon-maps decode png texture-array mipmap upload decoded-once
// ge:skill render
// ge:test tests/render_moons_test.cpp
#include "render/moon_maps.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <span>

#include "render/moons.hpp"
#include "render/sky_maps.hpp"

#if GE_MOON_MAPS
// The maps' bytes, compiled in by cmake/EmbedBinary.cmake (CMakeLists.txt's ge_render).
extern const unsigned char ge_moon_map_phobos[];
extern const std::size_t ge_moon_map_phobos_size;
extern const unsigned char ge_moon_map_deimos[];
extern const std::size_t ge_moon_map_deimos_size;
extern const unsigned char ge_moon_map_io[];
extern const std::size_t ge_moon_map_io_size;
extern const unsigned char ge_moon_map_europa[];
extern const std::size_t ge_moon_map_europa_size;
extern const unsigned char ge_moon_map_ganymede[];
extern const std::size_t ge_moon_map_ganymede_size;
extern const unsigned char ge_moon_map_callisto[];
extern const std::size_t ge_moon_map_callisto_size;
extern const unsigned char ge_moon_map_titan[];
extern const std::size_t ge_moon_map_titan_size;
extern const unsigned char ge_moon_map_enceladus[];
extern const std::size_t ge_moon_map_enceladus_size;
extern const unsigned char ge_moon_map_miranda[];
extern const std::size_t ge_moon_map_miranda_size;
extern const unsigned char ge_moon_map_triton[];
extern const std::size_t ge_moon_map_triton_size;
extern const unsigned char ge_moon_colour_io[];
extern const std::size_t ge_moon_colour_io_size;
extern const unsigned char ge_moon_colour_ganymede[];
extern const std::size_t ge_moon_colour_ganymede_size;
extern const unsigned char ge_moon_colour_triton[];
extern const std::size_t ge_moon_colour_triton_size;
#endif

namespace ge::render {

namespace {

using Bytes = std::span<const uint8_t>;

#if GE_MOON_MAPS
constexpr int kKinds = 10;

Bytes map_png(int kind) {
  static const std::array<Bytes, kKinds> maps = {{
      {ge_moon_map_phobos, ge_moon_map_phobos_size},
      {ge_moon_map_deimos, ge_moon_map_deimos_size},
      {ge_moon_map_io, ge_moon_map_io_size},
      {ge_moon_map_europa, ge_moon_map_europa_size},
      {ge_moon_map_ganymede, ge_moon_map_ganymede_size},
      {ge_moon_map_callisto, ge_moon_map_callisto_size},
      {ge_moon_map_titan, ge_moon_map_titan_size},
      {ge_moon_map_enceladus, ge_moon_map_enceladus_size},
      {ge_moon_map_miranda, ge_moon_map_miranda_size},
      {ge_moon_map_triton, ge_moon_map_triton_size},
  }};
  return kind >= 0 && kind < kKinds ? maps[static_cast<size_t>(kind)] : Bytes{};
}

Bytes colour_png(int kind) {
  switch (kind) {
    case 2:
      return {ge_moon_colour_io, ge_moon_colour_io_size};
    case 4:
      return {ge_moon_colour_ganymede, ge_moon_colour_ganymede_size};
    case 9:
      return {ge_moon_colour_triton, ge_moon_colour_triton_size};
    default:
      return {};
  }
}
#else
// A web build carries no maps: every kind is drawn at its mean, in its tint.
Bytes map_png(int) { return {}; }
Bytes colour_png(int) { return {}; }
#endif

}  // namespace

std::vector<uint8_t> moon_kind_map(int kind) {
  return decode_sky_map(map_png(kind), kMoonMapsWidth, kMoonMapsHeight, 1);
}

std::vector<uint8_t> moon_kind_colour(int kind) {
  return decode_sky_map(colour_png(kind), kMoonColourWidth, kMoonColourHeight, 3);
}

namespace {

// The maps decoded and their mips worked once a process (about 0.1 s; render/bakes.hpp starts
// them early): every world's sky only uploads them. A map that does not decode is drawn at its
// mean, as the kind's tint alone.
const SkyMap& albedo_prepared() {
  static const SkyMap albedo = prepare_sky_map(
      kMoonMapsWidth, kMoonMapsHeight, static_cast<int>(moon_kinds().size()), 1, [](int k) {
        std::vector<uint8_t> map = moon_kind_map(k);
        if (map.empty())
          map.assign(static_cast<size_t>(kMoonMapsWidth) * kMoonMapsHeight,
                     static_cast<uint8_t>(kMoonMapMean));
        return map;
      });
  return albedo;
}

const SkyMap& colour_prepared() {
  static const SkyMap colour = prepare_sky_map(
      kMoonColourWidth, kMoonColourHeight, static_cast<int>(moon_kinds().size()), 4, [](int k) {
        const std::vector<uint8_t> rgb = moon_kind_colour(k);
        const size_t n = static_cast<size_t>(kMoonColourWidth) * kMoonColourHeight;
        std::vector<uint8_t> rgba(n * 4, 128);
        for (size_t i = 0; i < n && !rgb.empty(); ++i) {
          for (size_t c = 0; c < 3; ++c) rgba[i * 4 + c] = rgb[i * 3 + c];
        }
        return rgba;
      });
  return colour;
}

}  // namespace

void prepare_moon_maps() {
  (void)albedo_prepared();
  (void)colour_prepared();
}

MoonMaps create_moon_maps(gpu::Device& device) {
  const int kinds = static_cast<int>(moon_kinds().size());
  MoonMaps m;
  const SkyMap& albedo = albedo_prepared();
  const SkyMap& colour = colour_prepared();
  m.albedo = upload_sky_map(device, "sky.moon_maps", albedo, wgpu::TextureFormat::R8Unorm);
  m.colour = upload_sky_map(device, "sky.moon_colours", colour, wgpu::TextureFormat::RGBA8Unorm);
  m.albedo_view = sky_map_view(m.albedo, kinds);
  m.colour_view = sky_map_view(m.colour, kinds);
  return m;
}

}  // namespace ge::render
