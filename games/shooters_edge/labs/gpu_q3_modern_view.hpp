// A 46 MAP IN THE MODERN LOOK, for the `q3-look` lab: the map's materials read as one picture a
// surface (content's `map_textures`, brush/material_face.hpp), made the BSP renderer's scene
// (brush/app/draw_data.hpp) and drawn from the lab's eyes under the look's own options
// (`shooters_edge/classic/app/look.hpp`: the modern look, lit by the map's light multiplied as the
// game multiplied it), through the engine's frame: its sky, bloom and post. With `ModernOver` the
// materials that have no picture (a flame, a beam, a mark on a wall) are played stage by stage
// over the frame, and the map's own sky in place of the engine's (brush/app/material_over.hpp).
//
//   lm::ModernView view;
//   if (!lm::open_modern_view(device, files, "q3dm1", bytes, 640, 480, picture, view, error)) ...
//   gl::Picture frame = lm::draw_modern_view(device, view, eye);
//
// ge:summary The q3-look lab's modern side: a 46 map as the BSP renderer's scene, drawn in a frame
// ge:keywords lab q3-look modern-look quality r_quality bsp-renderer v2 load_scene map_textures
// ge:keywords open_modern_view draw_modern_view painted-light frame post bloom sky
// ge:skill classic brush labs render
#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "brush/app/bsp_draw.hpp"
#include "brush/app/bsp_sky.hpp"
#include "brush/app/bsp_views.hpp"
#include "brush/app/draw_data.hpp"
#include "brush/app/material_draw.hpp"
#include "brush/app/material_over.hpp"
#include "brush/material.hpp"
#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "gpu/target.hpp"
#include "lab/raster.hpp"
#include "render/bloom.hpp"
#include "render/clouds.hpp"
#include "render/frame.hpp"
#include "render/post.hpp"
#include "render/sky.hpp"
#include "shooters_edge/classic/app/look.hpp"
#include "shooters_edge/classic/content/files.hpp"

namespace ge::classic::labs {

struct ModernView {
  brush::app::Scene scene;
  brush::app::BspDraw bsp;
  brush::app::SkyPick sky;
  look::Picture picture;  // the r_ settings the frame is drawn under
  gpu::PipelineSet pipelines;
  render::FrameTargets targets;
  wgpu::Buffer uniforms;
  render::FrameUniforms staged{};
  wgpu::BindGroupLayout layout;
  render::FrameGroup frame;
  render::Sky sky_pass;
  render::CloudPass clouds;
  render::Bloom bloom;
  render::Post post;
  wgpu::BindGroup post_group;
  render::FrameRecorder rec;
  gpu::Target out;
  uint32_t width = 0, height = 0;
  // What the map's materials came to: textures in all, those with a picture, hidden ones,
  // windows, those with a glow, and those lit by their vertices or drawn as painted.
  int textures = 0, pictured = 0, hidden = 0, windows = 0, glowing = 0;
  int by_vertices = 0, full = 0;
  std::vector<std::string> unpictured;  // the textures drawn with no picture, by name
  // The materials with no picture, played stage by stage over the frame, with the later stages
  // of pictured faces that add light (and the map's own sky when asked for); null: none are.
  std::unique_ptr<brush::app::OverDraw> over;
  // The view through a portal or a mirror of the map's, drawn before the frame and shown in
  // the portal's surface; null: the map has none (or nothing is played over the frame).
  std::unique_ptr<brush::app::BspPortal> portal;
  bool looks_through = false;  // the frame last drawn looked through one
  bool own_sky = false;
  bool own_sun = false;  // the sun stands where the map's own sky names it
};

// What the frame plays over itself: where the materials' pictures are read from, the look they
// are drawn under, whether the map's own sky is drawn in place of the engine's, and whether
// the views through the map's portals and mirrors are drawn.
struct ModernOver {
  const brush::app::PictureSource* pictures = nullptr;
  brush::app::MaterialLook look;
  bool sky = true;
  bool portals = true;  // a portal's or a mirror's surface shows the view through it
};

// The map `name` (its file's bytes `file`) read into the scene and everything built for a
// `width` x `height` frame under `picture`. False with `error`.
bool open_modern_view(gpu::Device& device, const content::SearchPath& files,
                      const std::string& name, std::span<const uint8_t> file, uint32_t width,
                      uint32_t height, const look::Picture& picture, ModernView& out,
                      std::string& error, const ModernOver* over = nullptr);

// One frame from the classic picture's eye (map units and degrees), after `settle` frames drawn
// before it for what a frame carries to the next.
lab::Picture draw_modern_view(gpu::Device& device, ModernView& view,
                              const brush::app::MaterialView& eye, int settle = 2);

}  // namespace ge::classic::labs
