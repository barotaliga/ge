// A SURFACE'S OWN MAPS, given beside its picture by whoever made the picture (a player's
// high-resolution texture): any of a normal map, a height map, a roughness map and a glow picture.
// What is not given is left as the scene has it: an enhanced copy's relief, or a flat one.
//
//   SurfaceMaps maps = ...;                                  // MapPicture::maps
//   if (maps.any()) lay_surface_maps(maps, tw, th, rgba, relief);   // over the atlas's texels
//
// The atlas's picture says in its alpha how much of a texel is its own light (255 all). A glow
// picture says it in full colour: black none, and what glows in the colour it gives. Where it
// glows by `a`, its brightest channel, the texel turns `a` of the way to its colour at full
// strength and keeps `a` as the share, so what is seen in the dark is the glow picture itself.
//
// ge:summary A surface's own normal, height, roughness and glow maps, laid over its atlas picture
// ge:keywords surface-maps normal-map height-map roughness luma glow relief own-texture companion
// ge:keywords lay_surface_maps resized_picture normals_from_height
// ge:skill brush
// ge:test tests/brush_surface_maps_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

namespace ge::brush {

struct SurfaceMaps {
  uint32_t width = 0, height = 0;
  // `width` x `height`, a scene's relief: the normal's x and y (`n * 0.5 + 0.5`, +Y up the
  // picture), the height (255 the top), the roughness.
  std::vector<uint8_t> rgba;
  bool normal = false, tall = false, rough = false;  // which of those are given
  uint32_t glow_width = 0, glow_height = 0;
  std::vector<uint8_t> glow;  // full-colour RGBA8 of its own size, its alpha not read

  bool relief() const { return !rgba.empty() && (normal || tall || rough); }
  bool any() const { return relief() || !glow.empty(); }
};

// `rgba` (w x h, repeating) at `to_w` x `to_h`: each texel the mean of those under it, or between
// its neighbours where the picture is the smaller.
std::vector<uint8_t> resized_picture(std::span<const uint8_t> rgba, uint32_t w, uint32_t h,
                                     uint32_t to_w, uint32_t to_h);
// A relief's normals (channels 0 and 1) from its height (channel 2), going on past the sides.
void normals_from_height(std::vector<uint8_t>& relief, uint32_t w, uint32_t h);

// `maps` over a texture's picture `rgba` and its `relief` (empty: flat), both `w` x `h`.
void lay_surface_maps(const SurfaceMaps& maps, uint32_t w, uint32_t h, std::vector<uint8_t>& rgba,
                      std::vector<uint8_t>& relief);

}  // namespace ge::brush
