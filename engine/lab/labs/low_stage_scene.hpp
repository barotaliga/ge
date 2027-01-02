// THE `gpu-low-stage` LAB'S 2D SCENE: hills, a stone floor, torches, a gate that rises and a
// walker, all pictures of palette numbers moved by runs of pictures (loop/picture_run.hpp), and its
// CPU twin: the same draws painted in order, a texel a pixel.
//
// ge:summary The gpu-low-stage lab's 2D scene of palette pictures at a tick, and its CPU twin
// ge:keywords lab low stage 2d scene picture runs walker torch gate hills twin paint
// ge:skill render labs
#pragma once

#include <cstdint>
#include <vector>

#include "loop/picture_run.hpp"
#include "render/sprites.hpp"
#include "vfs/holed_picture.hpp"

namespace ge::lab::low_stage_scene {

inline constexpr uint32_t kWidth = 320, kHeight = 200;
inline constexpr uint32_t kWalk = 0, kFlame = 1, kGate = 2, kGateOpen = 3;  // the runs

struct Scene {
  std::vector<vfs::HoledPicture> pictures;
  std::vector<loop::PictureRun> runs;
  std::vector<uint8_t> palettes;  // day, night
};
Scene yard();
// The scene `ticks` after it began.
std::vector<render::SpriteDraw> draws(const Scene& scene, uint64_t ticks);
// The same on the CPU: kWidth x kHeight numbers.
std::vector<uint8_t> painted(const Scene& scene, const std::vector<render::SpriteDraw>& draws);
// Numbers as RGBA in palette `palette`.
std::vector<uint8_t> shown(const Scene& scene, const std::vector<uint8_t>& numbers,
                           uint32_t palette);

}  // namespace ge::lab::low_stage_scene
