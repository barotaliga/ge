// THE LIVING-LIGHT LABS' WORLD: triangles with textures, lamps and, when the world came with one,
// its own lightmap. Read from a scene file (`--scene=<file>`, a flat dump any map tool can write;
// the layout is `read_relight_scene`'s, one field after another) or built here: two rooms and a
// doorway, a pillar, a grating, a lava trough and five lamps, so the labs need no file.
//
// ge:summary The living-light labs' world: a scene file read, or two rooms with a pillar and a
// ge:summary grating
// ge:keywords lab relight scene-file rlsc built-in-room lamps lightmap mood textures
// ge:skill render labs
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "bake/scene.hpp"
#include "relight/field.hpp"

namespace ge::lab::relight_scene {

// `glass`: panes seen through; `window`: a picture of a window on a solid wall (gpu_glass_lab.cpp);
// `figure`: someone standing in the world, lit by the lamps or evenly; `portal`: a teleporter's
// standing water (gpu_portal_water_lab.cpp).
enum class Stuff : uint8_t { solid, liquid, lava, sky, glass, window, figure, portal };

struct Texture {
  uint32_t width = 0, height = 0;
  std::vector<uint8_t> rgba;  // sRGB; alpha: how much of the texel glows
  Stuff stuff = Stuff::solid;
};

struct World {
  bake::Scene scene;
  std::vector<float> uv;          // 6 a triangle: each corner's, in textures' widths
  std::vector<Texture> textures;  // one a material
  std::vector<uint32_t> styles;   // one a lamp: 0 steady, else how it flickers
  std::vector<uint32_t> flames;   // one a lamp: 1 for a flame
  // The lightmap the world came with: irradiance, and each corner's place in it (texels; -1: none).
  uint32_t light_width = 0, light_height = 0;
  std::vector<float> light, light_uv;
};

bool read_relight_scene(const std::string& path, World& out, std::string& why);
World built_in_world();
// A walled yard 9 x 12 m open to the sky (its lid a face of sky), a deep porch along one side with
// one warm lamp in it, a post and a crate in the open.
World yard_world();
// A bright pink room over the yard's sky, which nobody in the yard should see.
void add_room_behind_sky(World& yard);
relight::MoodSample mood_of(const World& world);
// A lamp's level at `t` seconds, by its style (1: steady).
float style_level(uint32_t style, double t);

}  // namespace ge::lab::relight_scene
