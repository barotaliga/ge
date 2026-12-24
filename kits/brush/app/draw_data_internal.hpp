// The classic map experiment's data, loading a scene: the state the stages share
// (draw_data.cpp's load_scene runs them in order).
//
// ge:summary load_scene's shared state and stages: the atlas, the lightmaps, the faces, the pools
// ge:keywords lab classic bsp load-scene stages atlas lightmap liquid-tops teleporter-panels
// ge:skill brush labs
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "brush/anim.hpp"
#include "brush/app/draw_data.hpp"
#include "brush/pictures.hpp"
#include "brush/read.hpp"

namespace ge::brush::app::detail::draw_data {

using Mips = MapPicture;

// A texture's rectangle in the atlas.
struct Placed {
  uint32_t x = 0, y = 0, w = 16, h = 16;
};
// A lightmap's (or a strip of vertex-lit blocks') place in the lightmap atlas.
struct LmPlace {
  uint32_t x = 0, y = 0;
};
// A liquid's top: one face of a body's surface, grouped into pools (group_pools).
struct Top {
  Kind kind;
  double level, box[4], area, centre[2];
  float alpha;        // its texture's (Texture::alpha)
  int32_t model = 0;  // the brush model it is of (a pool that rises or drains), 0 the world
};
// A face lit by its vertices gets kBlock x kBlock luxels a triangle, kStrip blocks a strip.
constexpr uint32_t kBlock = 4, kStrip = 2048 / kBlock;
constexpr uint32_t kMostSide = 8192;  // of an atlas: what every GPU takes

// What load_scene's stages hand on to the next, in the order they fill it.
struct Loading {
  Loading(Scene& scene, const TextureSource& from) : s(scene), m(scene.map), source(from) {}

  Scene& s;
  const Map& m;
  const TextureSource& source;
  // The textures (place_textures).
  std::vector<Mips> read;  // the file's own pictures, when the source has none
  const std::vector<Mips>* mips = nullptr;
  TextureAnims anims;
  size_t n_tex = 0;
  std::vector<const MapPicture*> reflections;
  std::vector<uint32_t> reflection_of;
  std::vector<Placed> placed;
  std::vector<uint32_t> scale_of;
  std::vector<bool> shines_of;
  // The lightmaps (place_lightmaps).
  std::vector<LmPlace> lm_at;
  bool paged = false;
  std::vector<uint32_t> first_block;
  std::vector<LmPlace> strips;
  // The frames and the models (lay_frames).
  std::vector<uint32_t> anim_of;
  std::vector<uint32_t> reflection_frame;  // each reflection's rectangle's row of `frames`
  std::vector<bool> hidden;
  std::vector<int32_t> model_of;
  // The faces (lay_vertices).
  std::vector<Top> tops;
  std::vector<Portal> faces;

  // A texture's (or a reflection's picture's) size in the map's texels.
  std::pair<uint32_t, uint32_t> size_of(size_t i) const;
  FaceLight light_of(const Surface& sf) const;
  // Whether a face's light comes from its lightmap.
  bool by_lightmap(const Surface& sf) const;
};

SkyColours sky_colours_of(const std::vector<uint8_t>& rgba, uint32_t w, uint32_t h);

// The stages, in load_scene's order.
void place_textures(Loading& L, std::span<const uint8_t> file, std::span<const uint8_t> palette);
void place_lightmaps(Loading& L);
void lay_frames(Loading& L);
void lay_vertices(Loading& L);
void group_pools(Loading& L);
void merge_panels(Loading& L);

}  // namespace ge::brush::app::detail::draw_data
