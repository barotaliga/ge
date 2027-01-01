// THE MAP SEEN AGAIN FOR ITS WATER (the v2 BSP renderer, bsp_draw.hpp; render/water.hpp's
// `WaterViews`): a classic map's pools are level and lie in rooms, so the room they mirror is the
// map itself drawn once more, reflected in the water's plane: a PLANAR MIRROR, exact for a still
// pool, its walls and lamps where they are, never the day outside where the screen holds nothing.
//
// - THE MIRROR: the frame's own camera turned over about the level (its view_proj times a flip of
//   the height, its eye mirrored), at half the render's size, every face drawn (no cull) and those
//   on the water's far side dropped by the frame's sixth plane (bsp.wgsl's `second_view`); the
//   sky faces left with an alpha of 0, for the water to fill with the sky's model. With the eye
//   under the level the mirror is of the water below instead: what the surface's total internal
//   reflection shows from under it.
// - THE UNDERSIDE (an eye in the air under a pool hung over open air): the mirror in the floor's
//   plane of what lies under it, and the view up from the pool's top, which the underside is seen
//   through.
// - THE VIEW UP (the eye under the level): the map over the water drawn from the surface straight
//   over the eye, looking straight up across 150 degrees, so the world bent through Snell's window
//   (the whole sky squeezed into a cone 97 degrees across) can be read along each pixel's refracted
//   ray, far past the frame's own edges. An eye in a flooded passage beyond the pool's top (its
//   point straight over it is rock) takes the nearest point of the top's box, a little inside it;
//   the matrix the water reads carries that shift.
//
// - THE VIEW THROUGH A PORTAL (`BspPortal`): the map from an eye a portal or a mirror of the
//   map's own gives (bsp/app/material_over.hpp's `portal_frame`), at the frame's size, what
//   lies behind the portal's plane dropped; its sky's pixels set back to the cleared depth, as
//   the frame's own are, for whoever draws the sky there. Its picture is what the portal's
//   surface shows.
//
// One set (`BspViews`) a level of water: the caller asks render/water_views.hpp which levels show
// this frame, up to `kWaterViewSets` of them, and keeps a set for each. All their passes are
// "bsp.views", timed as one; the models are laid in after it (water_figures.hpp).
//
// ge:summary The map drawn again for its water: the planar mirror in a pool's plane, the view up
// ge:keywords bsp water planar-mirror planar-reflection mirror view-up snell-window bsp-views
// ge:keywords create_bsp_views prepare_bsp_views encode_bsp_views water_views clip-plane
// ge:keywords share_of_view bsp-share still-eye view-cull
// ge:keywords create_bsp_face prepare_bsp_face encode_bsp_face kept-room
// ge:keywords portal mirror bsp-portal create_bsp_portal prepare_bsp_portal encode_bsp_portal
// ge:skill bsp render water
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include "bsp/app/bsp_draw.hpp"
#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "render/frame.hpp"
#include "render/room_probe.hpp"
#include "render/sky.hpp"
#include "render/water.hpp"

namespace ge::bsp::app {

inline constexpr double kUpFov = 150;  // degrees across the view up, square

struct BspView {
  uint32_t width = 0, height = 0;
  wgpu::Texture colour, motion, mask, depth;
  wgpu::TextureView colour_view, motion_view, mask_view, depth_view;
  wgpu::Buffer uniforms;
  ::ge::render::FrameGroup frame;  // group 0, and its parts for the passes that read few
  render::FrameUniforms staged{};
  bool on = false;  // this frame's: drawn
};

struct BspViews {
  BspView mirror, up;
  uint32_t width = 0, height = 0;  // the render's they are read by (size_bsp_views)
  int body = -1;                   // the water body they are of this frame; -1 none
  bool below = false;              // the eye is under its level
  double level = 0;
  float up_shift[2] = {0, 0};  // m: the eye's plan place less the view up's (x, z)
};

// THE ROOM ROUND THE EYE (render/room_probe.hpp, r_reflections_probe): the map drawn from the eye
// into the cube's faces (`size` square, the models left out), kProbeFacesAFrame faces a frame in
// turn (all six the first frame it is on), each kept into the room's cube with its distances; the
// shiny floors, the wet pools and the water march it where the screen's picture ends. The faces
// are second views: no mirror and no room in their faces.
inline constexpr int kProbeFacesAFrame = 2;
struct BspProbe {
  BspView faces[6];
  render::RoomProbe room;
  bool on = false;    // this frame's: drawn
  int first = 0;      // this frame's: the first face drawn
  int count = 0;      // and how many, in turn from it
  uint64_t turn = 0;  // the frames drawn since it came on
};

// The views' frame blocks and groups (beside the frame's own, over the same sky).
void create_bsp_views(gpu::Device& device, BspViews& views, const wgpu::BindGroupLayout& layout,
                      const render::Sky& sky);
// For a render of `width` x `height` (again when it changes): the targets made for another size are
// let go, and the first frame that draws into a view makes its own, so a set no water has asked for
// takes no memory.
void size_bsp_views(BspViews& views, uint32_t width, uint32_t height);
// This frame's: the mirror in the plane y = `level` m of body `body` (-1: no view this frame), of
// what lies under the plane when `below`, and then the view up too, from the point of the body's
// top `box` (x0, z0, x1, z1, m) nearest the eye at `up_level` (m; the default: `level`); `main` the
// frame's own uniforms as filled for this frame. An eye in the air under a body's underside asks
// for the mirror at its floor, `below`, and the view up from its top. `alone` (here and in the
// probe and the kept faces below): the level alone, with none of the moment's lights on it
// (Options::mirror_level). `window` off: no view up, under a surface closed from below
// (render/water_views.hpp's `wants_view_up`).
void prepare_bsp_views(gpu::Device& device, BspViews& views, const render::FrameUniforms& main,
                       int body, double level, bool below, const float box[4],
                       double up_level = -1e300, bool alone = false, bool window = true);
// "bsp.views": the map into the views prepared of every set (an empty row when none is).
void encode_bsp_views(const BspDraw& draw, std::span<const BspViews> sets,
                      const gpu::PipelineSet& pipelines, render::FrameRecorder& rec,
                      wgpu::CommandEncoder& encoder);
// The room's cube, its faces' blocks, groups and targets (once: the cube's size does not follow
// the render's).
void create_bsp_probe(gpu::Device& device, gpu::PipelineSet& pipelines, BspProbe& probe,
                      const wgpu::BindGroupLayout& layout, const render::Sky& sky);
// This frame's faces (kProbeFacesAFrame in turn) from `main`'s eye, or none when not `on`.
void prepare_bsp_probe(gpu::Device& device, BspProbe& probe, const render::FrameUniforms& main,
                       bool on, bool alone = false);
// "bsp.probe": the six faces drawn and kept (an empty row when the probe is off). Encoded before
// the passes that read the cube.
void encode_bsp_probe(const BspDraw& draw, const BspProbe& probe, const gpu::PipelineSet& pipelines,
                      render::FrameRecorder& rec, wgpu::CommandEncoder& encoder);
// The cube the readers bind: the room's while it is drawn, else nullptr (each reader's blank).
const wgpu::TextureView* probe_cube(const BspProbe& probe);
// What the water reads of them (render/water.hpp's set_water_views; the view up's matrix moves
// with the eye, render/water.hpp's set_water_up_view), for this frame's body.
render::WaterViews water_views(const BspViews& views);

// ONE VIEW'S SHARE OF THE MAP, for an eye that stands still (the sky scene's): the world's faces
// the map's visibility lets it see, its doors and figures left out, worked out once an eye, and of
// those the ones inside the frame's planes, each frame: runs of the renderer's indices.
struct BspShare {
  const BspDraw* of = nullptr;  // the map `faces` were worked out in, and from where (m)
  double eye[3] = {0, 0, 0};
  bool models = false;          // the brush models' faces too, where they stand (doors, lifts)
  std::vector<uint32_t> faces;  // the cull's chunks (bsp_cull.hpp)
  std::array<std::vector<std::array<uint32_t, 2>>, kKinds> runs;  // first index, count
  uint32_t in_view = 0;                                           // chunks in this frame's runs
  bool loose = false;  // a face the living light draws by corners of its own among them
};
// `share` for this frame, from `eye` (m) through `planes` (render/view.hpp's CameraMatrices).
void share_of_view(const BspDraw& draw, BspShare& share, const double eye[3],
                   const float planes[5][4]);

// A VIEW INTO A PICTURE OF THE READER'S OWN (a face of a room render/glass.hpp keeps): its colour
// and depth targets and its block are handed in, its motion and mask targets are the caller's to
// share; coarse, as the probe's faces are. `main` is the frame's own block, `view_proj` and
// `inverse` the camera at `eye` (m).
void create_bsp_face(gpu::Device& device, BspView& view, const wgpu::BindGroupLayout& layout,
                     const render::Sky& sky, uint32_t size, const wgpu::Buffer& uniforms,
                     const wgpu::TextureView& colour, const wgpu::TextureView& depth);
void prepare_bsp_face(gpu::Device& device, BspView& view, const render::FrameUniforms& main,
                      const float view_proj[16], const float inverse[16], const float eye[3],
                      bool alone = false);
// The engine's sky past the view's open sky faces (`sky` null: none), and the group its mask is
// read by, which bsp_face_sky makes (again when `draw`'s own are made).
struct BspFaceSky {
  const render::Sky* sky = nullptr;
  wgpu::BindGroup fix;
};
void encode_bsp_face(const BspDraw& draw, const BspView& view, const gpu::PipelineSet& pipelines,
                     render::FrameRecorder& rec, wgpu::CommandEncoder& encoder, const char* label,
                     int part, int parts, const BspShare* share, const BspFaceSky* open = nullptr);
wgpu::BindGroup bsp_face_sky(gpu::Device& device, const BspDraw& draw, const BspView& view);

// THE VIEW THROUGH A PORTAL: its block, group and (once `draw`'s own are made, and again when
// the render's size changes) its targets, the frame's size.
struct BspPortal {
  BspView view;
  wgpu::BindGroup fix;  // the sky fix-up over the view's own mask
};
void create_bsp_portal(gpu::Device& device, BspPortal& portal, const wgpu::BindGroupLayout& layout,
                       const render::Sky& sky);
void create_bsp_portal_targets(gpu::Device& device, const BspDraw& draw, BspPortal& portal,
                               uint32_t width, uint32_t height);
// This frame's view: `main` with the camera `view_proj` and `inverse` at `eye` (m), what has
// `plane` . p + plane[3] < 0 dropped. A null `view_proj`: no view this frame.
void prepare_bsp_portal(gpu::Device& device, BspPortal& portal, const render::FrameUniforms& main,
                        const float view_proj[16], const float inverse[16], const float eye[3],
                        const float plane[4]);
// "bsp.portal": the map into the view, then its sky's pixels to the cleared depth (an empty
// row when the frame has none). Before the passes that read its picture. `share`: the faces drawn;
// null, every one.
void encode_bsp_portal(const BspDraw& draw, const BspPortal& portal,
                       const gpu::PipelineSet& pipelines, render::FrameRecorder& rec,
                       wgpu::CommandEncoder& encoder, const BspShare* share = nullptr);

// The matrices (column-major, camera-relative world to clip and back): the frame's own with the
// height turned over (for an eye moved to its mirror image in the plane), and the view straight up
// across `fov_deg` from `near_m` (reversed depth, no far plane).
void mirror_matrices(const float view_proj[16], const float inv_view_proj[16], float out[16],
                     float inv_out[16]);
void up_matrices(double fov_deg, double near_m, float out[16], float inv_out[16]);
// The view up's point in the plan for an eye at (`x`, `z`) over a top whose box is `box` (x0, z0,
// x1, z1): the eye's own place, or the nearest point a quarter metre inside the box.
void up_place(const float box[4], float x, float z, float out[2]);

}  // namespace ge::bsp::app
