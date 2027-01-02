// THE `gpu-palette` LAB'S ROOM and the twin it is held to: a hall of palette numbers (bricks,
// flags, a ceiling with lamps, a grating with holes) whose far half is darker, and its figures,
// drawn pixel by pixel on the CPU from the same faces and sprites the GPU is handed.
//
// ge:summary The gpu-palette lab's hall of palette numbers, and its CPU twin drawn by rays
// ge:keywords lab palette room hall walls floor grating twin rays cpu picture numbers
// ge:skill render labs
#pragma once

#include <cstdint>
#include <vector>

#include "render/palette_frame.hpp"
#include "vfs/holed_picture.hpp"

namespace ge::lab::palette_scene {

// A flat face: a corner, its two edges, the texels at the corner and along the edges.
struct Face {
  double corner[3], along[3], down[3];
  double u = 0, v = 0, width = 0, height = 0;
  uint32_t surface = 0;
};

inline constexpr uint32_t kLightRows = 34;  // 0 the brightest .. 31 black, 32 and 33 below
inline constexpr uint32_t kOddRow = 32;     // everything in turned-over greys
inline constexpr uint32_t kShadowRow = 14;  // what a shadow's pixels go through
inline constexpr uint32_t kWallRule = 0, kFloorRule = 1;
inline constexpr float kStageWidth = 320, kStageHeight = 200;

struct Scene {
  std::vector<vfs::HoledPicture> pictures;  // the atlas's frames
  std::vector<uint8_t> tables;              // recolouring, 256 each, table 1 first
  std::vector<uint8_t> light;               // kLightRows x 256
  std::vector<render::PaletteLightRule> rules;
  std::vector<uint8_t> palettes;  // plain, red, gold, green
  std::vector<Face> faces;
  std::vector<render::PaletteSurface> surfaces;
  render::SpriteShadow shadow;
};
inline constexpr uint32_t kPalettes = 4;

Scene hall();
// The far half's light turned down, and the floor's picture moved on.
void stir(Scene& scene);
std::vector<render::PaletteVertex> vertices(const Scene& scene);
// The figures and the lantern before the eye, as `view` sees them: cutouts, one shadow, the stage.
std::vector<render::SpriteDraw> figures(const Scene& scene, const render::FrameView& view);

// The frame's numbers on the CPU. `edge` is 1 at each pixel whose number turns on less than
// `kEdge` of a pixel: there the GPU's own rounding may pick the neighbour.
struct Twin {
  std::vector<uint8_t> numbers, edge;
};
inline constexpr double kEdge = 1.0 / 512;
Twin twin(const Scene& scene, const std::vector<render::SpriteDraw>& sprites,
          const render::FrameView& view, const render::PaletteSight& sight, uint32_t width,
          uint32_t height);
// Numbers as RGBA in palette `palette`.
std::vector<uint8_t> shown(const Scene& scene, const std::vector<uint8_t>& numbers,
                           uint32_t palette);

}  // namespace ge::lab::palette_scene
