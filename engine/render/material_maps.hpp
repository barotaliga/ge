// A SKIN'S MATERIAL PICTURES ON THE GPU: a model's colour, normal, occlusion, roughness, metalness
// and own light, packed for the shaders that light a skin as a material (wgsl/skin_material.wgsl).
//
// ONE 2D ARRAY A MODEL (RGBA8Unorm, a layer a kind, a whole mip chain), so a pass adds one texture
// and one sampler to its stage however many pictures a skin has:
//   0  the colour as the file has it (sRGB bytes, decoded by the shader); alpha: the occlusion
//   1  red, green: the tangent-space normal's x and y (128 flat); blue: the roughness; alpha: the
//      metalness
//   2  its own light (sRGB bytes); a skin with none has no layer 2 (`MaterialMaps::layers` is 2)
//
// THE MIPS keep the look from a distance: colours are averaged as light (linear), and where the
// normals of the texels a mip covers point apart, their shortened average is turned into roughness
// (Toksvig), so a fine-grained surface reads as a duller one far off, never as a sparkle.
//
// Pictures of other sizes than the colour's are read between their texels at the largest one's
// size.
//
// ge:summary A skin's material pictures packed into one texture array with its mips
// ge:keywords render material maps normal-map orm roughness metalness occlusion emissive mip-chain
// ge:keywords toksvig texture-array pack_material_maps make_material_texture material_sampler
// ge:skill render
// ge:test tests/render_material_maps_test.cpp
#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

#include "assets/image.hpp"
#include "gpu/device.hpp"

namespace ge::render {

// The pictures; an empty one takes its stand-in: a flat normal, `rough` and `metal` with no
// occlusion, no light of its own.
struct MaterialPictures {
  const assets::Image* colour = nullptr;
  const assets::Image* normal = nullptr;
  const assets::Image* surface = nullptr;  // red the occlusion, green the roughness, blue the metal
  const assets::Image* emissive = nullptr;
  float rough = 0.5f, metal = 0;
};

struct MaterialMaps {
  uint32_t width = 0, height = 0, layers = 0;
  std::vector<std::vector<uint8_t>> levels;  // a mip each: every layer's RGBA8 rows, layer by layer
};

inline constexpr uint32_t kMaterialSide = 4096;  // the longest side drawn; larger is refused

// The pictures packed with their mips. No levels when there is no colour or it is too large.
MaterialMaps pack_material_maps(const MaterialPictures& pictures);
// The packed maps as a texture, and its view as an array.
wgpu::Texture make_material_texture(gpu::Device& device, std::string_view label,
                                    const MaterialMaps& maps, wgpu::TextureView& view);
// The sampler the maps are read with: repeating, between texels and mips, sharp at a slant.
wgpu::Sampler material_sampler(gpu::Device& device);

}  // namespace ge::render
