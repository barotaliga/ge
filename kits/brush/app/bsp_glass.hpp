// A MAP'S WINDOWS DRAWN AS REAL GLASS: the windows brush/windows.hpp planned, in the engine's glass
// (render/glass.hpp), with what the glass asks of a game done by the BSP renderer: the faces of the
// rooms the panes keep are second views of the map (bsp_views.hpp), under the light the frame is
// drawn by, their walls by the map's visibility and its doors and lifts where they stand.
//
// A window's faces the map draws see-through are left out while glass stands in their place
// (BspDraw::panes_taken). A pane follows its brush model: shot out, it is gone; while its model is
// away from where the plan has it (a glass door sliding) the map's own faces are drawn, and the
// glass is back when it is home.
//
//   create_bsp_glass(device, pipelines, g, layout, sky, settings);  // with the other pipelines
//   set_bsp_glass(device, g, std::move(windows));                   // a map
//   a frame, after set_movers and prepare_bsp:
//     take_panes(draw, g, on);            // before prepare_bsp: which faces it leaves out
//     prepare_bsp_glass(...);
//     encode_bsp_glass(...);              // before the world
//     render::draw_glass(g.glass, ...);   // first of what lies over the world
//
// ge:summary A map's windows as real glass: the panes' rooms drawn by the BSP renderer, gone when
// ge:summary broken
// ge:keywords bsp glass window pane bsp-glass take_panes prepare_bsp_glass encode_bsp_glass
// ge:keywords reflection kept-room func_explosive broken-window glass-door
// ge:skill brush render
// ge:test tests/brush_windows_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "brush/app/bsp_draw.hpp"
#include "brush/app/bsp_views.hpp"
#include "brush/windows.hpp"
#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "render/frame.hpp"
#include "render/glass.hpp"
#include "render/sky.hpp"

namespace ge::brush::app {

// Where a brush model stands, against where its glass was planned.
enum class PaneState : uint8_t { home, away, gone };

// THE MAP'S BARE TRIANGLES, by which a pane's mirror takes its edges (render::set_glass_level): the
// corners (x y z, world m) of every face of `kinds` (a bit a Kind) a room's picture shows, the
// world's own first (`still` corners), then each brush model's in one run (`models`: the first
// corner and how many, a model of the map) at its own place. `holes` (BspDraw::face_holes): the
// faces left out, for what shows through a grate stands behind it. `sky`: the faces the map shows
// its sky on, apart, for rooms lie behind them that no mirror may show.
struct RoomShape {
  std::vector<float> corners, sky;
  uint32_t still = 0;
  std::vector<std::array<uint32_t, 2>> models;
};
RoomShape room_shape(const Scene& scene, uint32_t kinds, std::span<const uint8_t> holes);
// The models of `shape` that stand somewhere now, each where `rows` (BspDraw::mover_rows) has it.
std::vector<render::GlassMover> room_movers(const RoomShape& shape, std::span<const GpuMover> rows);

struct BspGlass {
  WindowPlan windows;
  render::Glass glass;
  BspView faces[6];      // over the glass's own face targets
  BspShare share;        // of the room drawn now
  BspFaceSky open;       // the sky the rooms' open faces show
  wgpu::Buffer open_of;  // the map's block `open` reads
  bool made = false;
  bool on = false;                // this frame's
  bool portals = false;           // and the teleporters' water with it
  std::vector<PaneState> state;   // a brush model of the map
  std::vector<uint8_t> left_out;  // a surface: 1 while glass stands in its place
  std::vector<uint8_t> hidden;    // a sheet
  std::vector<uint8_t> in_sight;  // a sheet: by the map's visibility, from `sight_leaf`
  uint32_t sight_leaf = ~0u;
  RoomShape shape;                       // its corners let go once the glass has them
  uint32_t shape_kinds = 0;              // what it was made of; 0: not made
  std::vector<render::GlassLamp> lamps;  // the frame's that shine on a pane in sight
};

void create_bsp_glass(gpu::Device& device, gpu::PipelineSet& pipelines, BspGlass& g,
                      const wgpu::BindGroupLayout& layout, const render::Sky& sky,
                      const render::GlassSettings& settings);
void set_bsp_glass(gpu::Device& device, BspGlass& g, WindowPlan windows);

// The states of `draw`'s brush models against `windows.home`, and so the see-through faces it draws
// itself this frame (all of them when not `on`) and those a 46 map's materials leave out
// (`left_out`: MaterialView's; empty when not `on`). `portals`: the teleporters planned with the
// windows stand too, as the caller's water (render/portal_water.hpp); else their sheets are hidden.
void take_panes(BspDraw& draw, BspGlass& g, bool on, bool portals = false);
// The runs of `draw`'s indices of the see-through faces that no pane replaces (`state` a model).
std::vector<std::array<uint32_t, 2>> runs_left(const BspDraw& draw, const WindowPlan& windows,
                                               std::span<const PaneState> state);

// The panes of this frame and the face of a room they ask for. `main` the frame's own block,
// filled; `lamps` the moment's, those behind a wall left out; `bodies` where the figures and things
// stand (m), one within kMirrorNear of a pane in sight asking for the mirror (`glass.mirror`), as
// the eye does when `own_body`.
inline constexpr double kMirrorNear = 12;  // m
void prepare_bsp_glass(gpu::Device& device, const BspDraw& draw, BspGlass& g,
                       const render::FrameView& view, const render::FrameUniforms& main,
                       std::span<const render::GlassLamp> lamps,
                       std::span<const std::array<double, 3>> bodies, bool own_body);
// "glass.face", "glass.keep": the room's faces drawn and kept, `sky` (the engine's; null: the map
// plays its own) past their sky faces; "glass.shape": the map turned over in the panes in view,
// with its doors and lifts where they stand. Before the world.
void encode_bsp_glass(gpu::Device& device, const BspDraw& draw, BspGlass& g,
                      const gpu::PipelineSet& pipelines, render::FrameRecorder& rec,
                      wgpu::CommandEncoder& encoder, const render::Sky* sky);

}  // namespace ge::brush::app
