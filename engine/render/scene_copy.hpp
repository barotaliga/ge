// THE SCENE COPIED UNDER A LIQUID, ONLY WHEN IT SHOWS. The water and the lava read the opaque frame
// behind them (and what they mirror) from a copy of its colour and depth. A map's pools are in the
// view's frustum most frames but behind a wall in nearly all of those (Quake's demo1 shows water in
// one of five of its frames, Quake II's in one of ten), and the copy is the whole screen's.
//
// - THE PASS (one timed row, "water.copy" or "liquid.copy", in two parts): the boxes round
//   everything that may read the copies are drawn against the frame's depth, read only, each under
//   an occlusion query. A compute pass reads the queries, and one pixel of one box in front of the
//   scene gives the copy that follows its group count; with none it runs no group.
// - WHILE IT SHOWS, NO TEST. The answer is read back a few frames late, and once a box has shown
// the
//   copy is made outright for `trust` frames before it is asked again: water in view costs what a
//   plain copy does, and only a hidden one is tested every frame. The picture is the same either
//   way.
// - THE FIRST RUN IS IDLE'S (`warm_scene_copy`): the driver readies the queries and the indirect
//   calls when they first run, 4 to 6 ms on an M3 Max, so a caller with nothing to draw runs the
//   pass once, on nothing, among a level's first frames instead of at the first sight of water.
// - THE BOXES WRITE NOTHING. A fragment stage storing "seen" into a buffer cost 3 to 7 ms on an M3
//   Max in the frames where water filled the view, twenty times the copy it was to save.
// - EXACT, never a frame late: the test is on the frame's own depth, and a box holds whatever reads
//   the copies, so a picture is the same with the test as without. The caller owes that: every
//   pixel that reads a copy shows a point inside one of the boxes. Where it cannot say (an eye in
//   or beside a box, an eye under a liquid, moving water) it asks for the copy outright (`always`).
// - A DRAW OF ONE BOX'S OWN (a body's air, the light a pool throws on its room) tests no depth, so
//   behind a wall it shades every pixel its box covers and drops each: `draw_shown` draws it only
//   when its box showed, by the same test.
// - WHAT A SKIPPED COPY HOLDS is an older frame's: nothing may read it on that frame.
//
// ge:summary The scene's colour and depth copied for a liquid's pass, only when one shows
// ge:keywords render scene-copy occlusion occlusion-query indirect-dispatch water-copy liquid-copy
// ge:keywords hidden-water view-box create_scene_copy stage_scene_copy encode_scene_copy
// ge:keywords warm_scene_copy draw_shown
// ge:skill render water
// ge:test tests/render_scene_copy_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "render/frame.hpp"

namespace ge::render {

// A box in the world, m, round something that reads the copies; and the vertices of a draw that
// works over that box alone, for `draw_shown` (0: none).
struct ViewBox {
  double lo[3];
  double hi[3];
  uint32_t vertices = 0;
  // Only the scene's own surfaces inside the box read the copies, each its own pixel (the ground a
  // shore wets, the walls a pool lights): it shows where one of them does, and air is not enough.
  bool ground = false;
};

inline constexpr uint32_t kSceneCopyBoxes = 256;  // more than these: the copy outright

struct SceneCopy {
  wgpu::Texture colour, depth;  // RGBA16F and R32F, the targets' size
  wgpu::TextureView colour_view, depth_view;
  wgpu::BindGroupLayout shows_layout, decide_layout, copy_layout;
  uint32_t p_shows = 0, p_ground = 0, p_decide = 0, p_copy = 0;
  wgpu::QuerySet queries;                     // one a box
  wgpu::Buffer boxes, passed, wanted, draws;  // `passed`: the queries' counts
  wgpu::BindGroup shows_group, decide_group, copy_group;
  std::vector<bool> ground;     // which of this frame's boxes are `ViewBox::ground`
  uint32_t groups[2] = {0, 0};  // the whole copy's group counts
  uint32_t count = 0;           // this frame's boxes to test; 0: the copy outright
  uint32_t trust = 15;          // frames a box that has shown is taken to show (0: always tested)
  uint32_t trusted = 0;         // of those, the ones left
  // The answers on their way back to the CPU.
  struct Answers {
    struct Slot {
      enum State : uint8_t { empty, copied, mapping, ready, failed };
      wgpu::Buffer buffer;
      State state = empty;
    };
    Slot slots[4];
    bool warm = false;  // the pass has run
  };
  std::shared_ptr<Answers> answers;
};

// The pipelines into the manifest; `frame` is group 0's layout of the group `encode_scene_copy` is
// handed.
void create_scene_copy(gpu::Device& device, gpu::PipelineSet& pipelines, SceneCopy& copy,
                       const wgpu::BindGroupLayout& frame, std::string_view label);
// The copies at the targets' size (again when the targets change).
void create_scene_copy_targets(gpu::Device& device, SceneCopy& copy, const FrameTargets& targets,
                               std::string_view label);
// This frame's boxes; the copy is made when one of them shows. Outright with none, when `always`,
// or when the eye is in one (but a `ground` one) or so near it that the near plane may cut it.
void stage_scene_copy(gpu::Device& device, SceneCopy& copy, std::span<const ViewBox> boxes,
                      const double eye[3], bool always);
// The row `name`: the boxes' test, then the copy, whatever they show when `always` (something
// staged after the boxes reads it). A caller with nothing to draw encodes neither.
void encode_scene_copy(const SceneCopy& copy, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                       wgpu::CommandEncoder& encoder, const FrameTargets& targets,
                       const wgpu::BindGroup& frame, std::string_view name, bool always = false);
// A frame with nothing to draw: the pass run once on nothing, under the row `name`; idle after
// that.
void warm_scene_copy(const SceneCopy& copy, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                     wgpu::CommandEncoder& encoder, const FrameTargets& targets,
                     const wgpu::BindGroup& frame, std::string_view name);
// In a pass after `encode_scene_copy`: the draw staged with box `box`, `vertices` vertices, only
// when the box shows; the caller's pipeline and groups are set.
void draw_shown(const SceneCopy& copy, wgpu::RenderPassEncoder& pass, FrameRecorder& rec,
                size_t box, uint32_t vertices);

}  // namespace ge::render
