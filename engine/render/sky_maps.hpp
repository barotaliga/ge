// THE SKY'S PICTURES: maps of whole spheres compiled into the engine as PNGs (other worlds' moons'
// faces, render/moon_maps.hpp; the galaxy, below), decoded once a process with every mip level
// worked on the CPU, so a world's sky only uploads them.
//
// THE GALAXY (engine/render/milky_way.png, 1024 x 512): the light of the Milky Way's stars too
// faint to see one by one, its dust lanes and the two Magellanic Clouds, over the celestial sphere
// (J2000: declination +90 at the top; right ascension 0 at the middle, growing to the left). Made
// from NASA's Deep Star Maps 2020 (Scientific Visualization Studio, Goddard Space Flight Center,
// <https://svs.gsfc.nasa.gov/4851>; NASA's own pictures carry no copyright; it is built on Gaia DR2,
// credit ESA/Gaia/DPAC): its map without the bright stars, box-filtered to this size, over its
// 99.95th percentile, stored as the square root of the linear light so the dark sky keeps its bits.
//
// ge:summary The sky's compiled-in pictures: the galaxy's map; decode, mips and upload shared
// ge:keywords render sky-map galaxy milky-way galaxy_map decode_sky_map prepare_sky_map mipmap
// ge:keywords embedded-png texture-array magellanic-clouds dust-lanes
// ge:skill render
// ge:test tests/render_stars_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <span>
#include <vector>

#include "gpu/device.hpp"

namespace ge::render {

// A picture array's bytes, a layer's every mip level (each the box filter of the one above, a row
// padded to 256 bytes as a copy's rows must be): worked once, on the CPU.
struct SkyMap {
  int w = 0, h = 0, layers = 0, channels = 0;
  uint32_t levels = 1;
  std::vector<std::vector<std::vector<uint8_t>>> bytes;  // [layer][mip]
};

// The PNG's first `channels` channels, or nothing when it does not decode at `w` x `h`.
std::vector<uint8_t> decode_sky_map(std::span<const uint8_t> png, int w, int h, int channels);
SkyMap prepare_sky_map(int w, int h, int layers, int channels,
                       const std::function<std::vector<uint8_t>(int)>& layer);
// The prepared bytes as an array texture of `format`.
wgpu::Texture upload_sky_map(gpu::Device& device, const char* label, const SkyMap& p,
                             wgpu::TextureFormat format);
wgpu::TextureView sky_map_view(const wgpu::Texture& texture, int layers);

inline constexpr int kGalaxyWidth = 1024;
inline constexpr int kGalaxyHeight = 512;
// The galaxy's bytes, rgb; nothing in a web build, whose sky has no band.
std::vector<uint8_t> galaxy_map();
// The same with its mips (rgba), worked once.
const SkyMap& galaxy_prepared();

}  // namespace ge::render
