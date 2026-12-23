// THE OTHER SIDE THROUGH A TELEPORTER in the window's modern frame (r_teleports_view, off by
// default in every game, held off in classic mode): the teleporter panel the eye looks into shows
// the place it sends a player to, drawn from there each frame as a portal is
// (brush/app/tele_view.hpp picks the panel and its eye; bsp_views.hpp's `BspPortal` draws it; the
// panel's faces read the picture texel for pixel, bsp_draw.hpp's Options::teleport_view).
//
// - **The ways through** are read off the map's entities the first frame that asks: Quake's
//   and Quake II's as the client foresees a teleport (classic/teleporters.hpp), Quake III
//   Arena's from its `trigger_teleport`s and their targets; the arrival's eye stands at each
//   game's eye height over where the player is put.
// - **One view a frame**: a frame whose eye looks into no panel within reach draws none, and its
//   teleporters show their field (r_teleports) as before.
//
// ge:summary The window's view through a teleporter to the place it sends a player to
// ge:keywords teleporter teleport-view other-side r_teleports_view tele_ways prepare_tele_view
// ge:keywords encode_tele_view portal window
// ge:skill render brush classic
// ge:test tests/brush_material_portal_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "brush/app/bsp_draw.hpp"
#include "brush/app/bsp_views.hpp"
#include "brush/app/tele_view.hpp"
#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "render/frame.hpp"
#include "render/sky.hpp"
#include "render/view.hpp"

namespace ge::brush {
struct Map;
}

namespace shooters_edge::client {

// How far off a panel the eye looks into it, map units (about 40 m).
inline constexpr float kTeleViewReach = 1600;

// A map's ways through its teleporters (map units).
std::vector<ge::brush::app::TeleWay> tele_ways(const ge::brush::Map& map);

struct TeleView {
  bool read = false;  // `ways` read off the map
  std::vector<ge::brush::app::TeleWay> ways;
  std::vector<ge::brush::app::Portal> panels;  // the map's and its pads' columns, read with `ways`
  std::unique_ptr<ge::brush::app::BspPortal> portal;  // made the first frame a view is drawn
  int panel = -1;                                     // this frame's (-1 none)
  // The models' own block of the view: they are placed relative to the frame's eye, not the
  // view's, so its matrix carries them from the one to the other.
  wgpu::Buffer model_uniforms;
  ge::render::FrameGroup model_frame;
};

// The block of another view (`view`) turned to one whose places are given relative to `eye`, as the
// models' are to the frame's: the models are placed once a frame and drawn into every view of it.
void view_from_eye(ge::render::FrameUniforms& view, const float eye[3]);

// This frame's view, after the frame's block (`frame`) is staged and before `prepare_bsp`:
// `options.teleport_view` (as the switch asks) stays on only when a panel is looked into.
// `layout` and `sky`: the frame group's, for the view's own; `width` x `height`: the frame's.
void prepare_tele_view(ge::gpu::Device& device, TeleView& tv, ge::brush::app::BspDraw& bsp,
                       const ge::brush::app::Scene& scene, const wgpu::BindGroupLayout& layout,
                       const ge::render::Sky& sky, const ge::render::FrameUniforms& frame,
                       const ge::render::FrameView& view, uint32_t width, uint32_t height,
                       ge::brush::app::Options& options);

// "bsp.portal": the view drawn (an empty row when none), before the frame's own world pass;
// with `sky` (the frame's, when the engine draws it), "sky" into the view where the map shows it.
void encode_tele_view(const TeleView& tv, const ge::brush::app::BspDraw& bsp,
                      const ge::gpu::PipelineSet& pipelines, ge::render::FrameRecorder& rec,
                      wgpu::CommandEncoder& encoder, const ge::render::Sky* sky);
// The view's targets and frame group when a view is drawn this frame (null: none), for the
// figures and items standing at the other side (world_draw.cpp draws the models into it).
const ge::render::FrameGroup* tele_view_targets(const TeleView& tv, ge::render::FrameTargets* into);
// The same for the models (`TeleView::model_frame`).
const ge::render::FrameGroup* tele_view_model_targets(const TeleView& tv,
                                                      ge::render::FrameTargets* into);

}  // namespace shooters_edge::client
