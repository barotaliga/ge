// The BSP renderer, the parts its files share (bsp_draw.hpp): which kinds a look draws and how
// see-through, texture views and uploads, and the shadow cameras' jobs. Not part of the public
// API.
//
// ge:summary The BSP renderer: the helpers bsp_draw*.cpp share
// ge:keywords bsp renderer bsp-helpers shadow-jobs
// ge:skill brush render
// ge:test tests/brush_bsp_draw_test.cpp
#pragma once

#include "brush/app/bsp_draw.hpp"
#include "brush/app/figure_cells.hpp"
#include "brush/app/sky_box.hpp"
#include "brush/srgb.hpp"
#include "core/output.hpp"
#include "prof/zones.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <iterator>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "brush/app/bsp.wgsl.hpp"
#include "brush/app/bsp_fix.wgsl.hpp"
#include "brush/app/bsp_flames.hpp"
#include "brush/app/bsp_shadow.wgsl.hpp"
#include "brush/app/world_rays.hpp"
#include "render/room_probe.hpp"
#include "render/sky.hpp"
#include "render/view.hpp"
#include "water/glow.hpp"

namespace ge::brush::app {

// Where the figures' cells start in the light grid's buffer (bsp.wgsl's kFigureCellsAt).
inline constexpr uint32_t kFigureWordsAt = kGridCells + 1 + kMaxGridRefs;
namespace r = ge::render;

namespace detail::bsp_draw {
// How far round a point's way from a light the soft shadow's taps reach, radians: bsp.wgsl's
// soft_shadow keeps its search and its penumbra within 0.15 of the way's tangent (atan 0.149), and
// a tap reads the nearest texel of a face 384 a side (half a texel's diagonal, 0.004); kept wide.
constexpr double kSearchWiden = 0.16;

// Whether this renderer draws kind `k`'s faces (v2 leaves the liquids to the engine's passes
// unless their warped faces are asked for, and draws those that stand, which no pool covers).
inline bool drawn_here(const Options& o, Kind k) {
  if (k == kTele && o.teleport_water && o.mode == Mode::v2) return false;
  const Kind liquid = fall_of(k);
  const bool pools = o.mode == Mode::v2 &&
                     ((liquid == kWater && !o.warped_water) ||
                      (liquid == kSlime && !o.warped_slime) || (liquid == kLava && !o.warped_lava));
  return pools == (k != liquid);
}

// How opaque kind `k`'s faces are (1: not a liquid).
inline double alpha_of(const Options& o, Kind k) {
  switch (fall_of(k)) {
    case kWater:
    case kWarp:
      return o.liquid_alpha[0];
    case kSlime:
      return o.liquid_alpha[1];
    case kLava:
      return o.liquid_alpha[2];
    case kTele:  // solid while it shows the view through it
      return o.teleport_view && o.mode == Mode::v2 ? 1 : o.liquid_alpha[3];
    case kGlass:  // a window, as its map marks it (Texture::alpha)
    case kWarpGlass:
      return 2.0 / 3;
    case kGlassThin:
    case kWarpGlassThin:
      return 1.0 / 3;
    default:
      return 1;
  }
}

// Whether kind `k` is drawn see-through (or not at all, at 0 and under) rather than with the world.
inline bool see_through(const Options& o, Kind k) { return alpha_of(o, k) < 1; }

// Whether kind `k`'s faces are each at its own opacity (Options::face_alpha): drawn in both
// passes, each face in the one its opacity picks. In the modern look the liquids' alone.
inline bool own_alpha(const Options& o, Kind k) {
  const Kind liquid = fall_of(k);
  const bool any =
      o.mode == Mode::classic
          ? k != kGlass && k != kGlassThin
          : o.mode == Mode::v2 && (liquid == kWater || liquid == kSlime || liquid == kLava);
  return o.face_alpha && any && alpha_of(o, k) == 1;
}

// Whether this frame's teleporters' faces show the view through one (Options::teleport_view).
inline bool tele_window_on(const BspDraw& d) {
  return d.options.teleport_view && d.options.mode == Mode::v2 && d.tele_group;
}

// The liquids drawn here see-through, a bit a Kind.
inline uint32_t see_through_liquids(const Options& o) {
  uint32_t kinds = 0;
  for (Kind k : {kWarp, kTele, kWater, kSlime, kLava, kWaterFall, kSlimeFall, kLavaFall})
    if (drawn_here(o, k) && (see_through(o, k) || own_alpha(o, k))) kinds |= 1u << k;
  return kinds;
}
// The kinds seen through because their map draws them so (Texture::alpha).
inline constexpr uint32_t kGlassKinds =
    1u << kGlass | 1u << kGlassThin | 1u << kWarpGlass | 1u << kWarpGlassThin;

// The most see-through layers the software look blends (over_layers), and the bytes from one box of
// BspDraw::runs_boxes to the next (a dynamic offset's step).
inline constexpr size_t kOverLayers = 24;
inline constexpr uint32_t kRunsBox = 256;

// The liquids' standing faces, which few maps have.
inline constexpr uint32_t kFallKinds = 1u << kWaterFall | 1u << kSlimeFall | 1u << kLavaFall;

// Whether the see-through pass runs: a see-through liquid, or a map with windows (kGlass) or
// see-through warped faces (kWarpGlass).
bool see_through_pass(const BspDraw& d);

// Whether the see-through faces blend in the display's values over a copy of the frame (the
// classic mode, as the originals' renderers blended), not by the target's blend in linear light.
inline bool display_blend(const BspDraw& d) {
  return d.options.mode == Mode::classic && d.scene_group && see_through_pass(d);
}

inline bool see_through_pass(const BspDraw& d) {
  const uint32_t liquids = see_through_liquids(d.options);
  if ((liquids & ~kFallKinds) != 0) return true;
  for (Kind k : {kWarpGlass, kWarpGlassThin})
    if (d.range[k][1] > 0) return true;
  if (d.panes_taken ? !d.panes_left.empty() : d.range[kGlass][1] + d.range[kGlassThin][1] > 0)
    return true;
  for (Kind k : {kWaterFall, kSlimeFall, kLavaFall})
    if (d.range[k][1] > 0 && (liquids & 1u << k) != 0) return true;
  return false;
}

inline wgpu::Texture depth_array(gpu::Device& device, std::string_view label, uint32_t size,
                                 uint32_t layers, wgpu::TextureFormat format = r::kDepthFormat) {
  wgpu::TextureDescriptor desc{};
  desc.label = wgpu::StringView(label.data(), label.size());
  desc.size = {size, size, layers};
  desc.format = format;
  desc.usage = wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding;
  return device.device.CreateTexture(&desc);
}

inline wgpu::TextureView layer_view(const wgpu::Texture& t, uint32_t k) {
  wgpu::TextureViewDescriptor desc{};
  desc.dimension = wgpu::TextureViewDimension::e2D;
  desc.baseArrayLayer = k;
  desc.arrayLayerCount = 1;
  return t.CreateView(&desc);
}

// All the layers to sample: the depth alone (a depth and stencil map's stencil is the drawing's).
inline wgpu::TextureView array_view(const wgpu::Texture& t, uint32_t layers) {
  wgpu::TextureViewDescriptor desc{};
  desc.dimension = wgpu::TextureViewDimension::e2DArray;
  desc.arrayLayerCount = layers;
  desc.aspect = wgpu::TextureAspect::DepthOnly;
  return t.CreateView(&desc);
}

inline void upload(gpu::Device& device, const wgpu::Texture& t, const Atlas& a) {
  for (uint32_t k = 0; k < a.mips; ++k) {
    wgpu::TexelCopyTextureInfo dst{};
    dst.texture = t;
    dst.mipLevel = k;
    wgpu::TexelCopyBufferLayout layout{};
    const uint32_t w = a.width >> k, h = a.height >> k;
    layout.bytesPerRow = uint32_t(a.levels[k].size() / std::max(h, 1u));  // 4 bytes a texel, or 1
    layout.rowsPerImage = h;
    const wgpu::Extent3D size{w, h, 1};
    device.queue.WriteTexture(&dst, a.levels[k].data(), a.levels[k].size(), &layout, &size);
  }
}

inline void set4(float out[4], double a, double b, double c, double d) {
  out[0] = float(a);
  out[1] = float(b);
  out[2] = float(c);
  out[3] = float(d);
}

// A point light's cube face `f` (cube_uv's order: +x, -x, +y, -y, +z, -z) seen from `key` (its
// place and reach, m), as the shadow shader draws it.
inline GpuJob cube_face_job(const float key[4], int f) {
  const int i = f / 2;
  GpuJob j{};
  std::copy(key, key + 4, j.o);
  j.x[(i + 1) % 3] = 1;
  j.y[(i + 2) % 3] = 1;
  j.z[i] = f % 2 ? -1.0f : 1.0f;
  return j;
}

// An orthographic camera looking along `dir` (unit) at `centre`, `half` m across, `depth` m deep.
inline GpuJob ortho_job(const double dir[3], const double centre[3], double half, double depth) {
  const double ref[3] = {0, std::fabs(dir[1]) < 0.99 ? 1.0 : 0.0,
                         std::fabs(dir[1]) < 0.99 ? 0.0 : 1.0};
  double x[3] = {ref[1] * dir[2] - ref[2] * dir[1], ref[2] * dir[0] - ref[0] * dir[2],
                 ref[0] * dir[1] - ref[1] * dir[0]};
  const double l = std::sqrt(x[0] * x[0] + x[1] * x[1] + x[2] * x[2]);
  for (double& c : x) c /= l;
  const double y[3] = {dir[1] * x[2] - dir[2] * x[1], dir[2] * x[0] - dir[0] * x[2],
                       dir[0] * x[1] - dir[1] * x[0]};
  GpuJob j{};
  set4(j.o, centre[0], centre[1], centre[2], half);
  set4(j.x, x[0], x[1], x[2], 0);
  set4(j.y, y[0], y[1], y[2], 0);
  set4(j.z, dir[0], dir[1], dir[2], 0);
  set4(j.info, 1, depth, 0, 0);
  return j;
}

// Whether the figures' shadows dim the lightmaps (or the rebake) this frame: v2 lit by them, the
// option on.
inline bool lightmap_overlay(const Options& o) {
  return o.mode == Mode::v2 && o.lighting != Lighting::lights && o.lightmap_shadows;
}

// Whether two shadow cameras are the same to the bit (the floats as the GPU gets them).
inline bool same_job(const GpuJob& a, const GpuJob& b) {
  const auto eq = [](const float(&x)[4], const float(&y)[4]) {
    return std::equal(std::begin(x), std::end(x), std::begin(y));
  };
  return eq(a.o, b.o) && eq(a.x, b.x) && eq(a.y, b.y) && eq(a.z, b.z) && eq(a.info, b.info);
}

// The part of the frame's group the world's pipelines are laid out for.
inline const wgpu::BindGroup& world_frame(const BspDraw& d, const render::FrameGroup& frame) {
  return d.narrow ? frame.walls : frame.ground;
}
void make_bsp_group(gpu::Device& device, BspDraw& d);
// The textures a stage the whole of `make_bsp_layout` and the frame's part ask of a device; one
// with fewer is `BspDraw::narrow`, its layout the bindings the plain shader reads (the modern
// look's), or the classic looks'.
inline constexpr uint32_t kWideTextures = 32;
inline constexpr uint32_t kNarrowModern =
    render::frame_bits({0, 1, 2, 3, 8, 9, 10, 11, 12, 13, 14, 17, 18, 23});
inline constexpr uint32_t kNarrowClassic =
    render::frame_bits({0, 1, 2, 3, 4, 5, 6, 10, 11, 13, 14, 17, 19, 20, 21, 22});
// Group 2's layout; `only` (a bit a binding) keeps those alone, each at its own number.
wgpu::BindGroupLayout make_bsp_layout(gpu::Device& device, std::string_view label,
                                      uint32_t only = ~0u);
// A world vertex's fields, locations 0 to 8.
inline constexpr size_t kVertexFields = 9;
std::array<wgpu::VertexAttribute, kVertexFields> vertex_fields();
// `v` turned by the quaternion `q` (x y z w).
void turn_by(const float q[4], double v[3]);

}  // namespace detail::bsp_draw

}  // namespace ge::brush::app
