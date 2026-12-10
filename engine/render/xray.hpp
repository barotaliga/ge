// FIGURES SEEN THROUGH WALLS (docs/rendering.md § Figures through walls): the parts of chosen
// figures that the world hides, drawn over the finished picture as a thin OUTLINE round their
// silhouette, as a WIREFRAME of their triangles, or both, in one colour. A watcher's aid (a match
// on TV, a recording played back): a game decides who may see it, never a player in a live match.
//
// - THE BODIES: a game hands each figure as world triangles (nine floats a triangle, m, the same
//   soup a shadow's casters are) and a body a figure over a run of them (`XrayBody`). A body whose
//   middle lies past the look's RANGE is left out, so a long view does not draw the whole map.
// - HIDDEN: a fragment of a body counts as hidden where the scene's depth there (the nearest of
//   the 3x3 texels round it) lies nearer than the fragment by more than `kXrayTolerance` of its
//   distance plus `kXraySlack` m. The scene's depth is the frame's own (reversed-z, infinite far),
//   or a picture's that keeps a far plane (`XrayDepth::far_m`), at any size: each output pixel
//   reads the depth texel under it.
// - THE MASK (an R8 target the output's size): every body's triangles drawn with the larger of
//   two marks kept: `kMaskHidden` where hidden, `kMaskSeen` where seen. A pixel where any part of
//   a figure shows is `kMaskSeen`, so a figure in the open draws nothing, its back faces neither.
// - THE OUTLINE: a pixel outside every figure (mask 0) with a hidden-only pixel among its eight
//   neighbours takes the colour: a line one pixel wide round the hidden part of the silhouette,
//   none where the hidden part meets a seen one.
// - THE WIREFRAME: each triangle's three edges as lines, drawn where hidden and where no figure
//   shows (the mask under `kMaskSeen`).
// - Drawn after post, over the output (a UNORM target as the 2D pass's), into the view's
//   rectangle; the colour is sRGB-encoded with its alpha, blended over. The 2D pass goes on top.
// - THE CPU TWINS (`xray_scene_distance`, `xray_hidden`, `xray_outline`, `xray_kept`) do what the
//   shader and the prepare do, for the tests.
//
// ge:summary Figures seen through walls: hidden parts outlined or wireframed over the picture
// ge:keywords render xray x-ray through-walls wallhack outline silhouette wireframe spectator tv
// ge:keywords demo watcher create_xray prepare_xray encode_xray xray_outline xray_hidden mask
// ge:keywords xray_kept range draw-distance hidden-figures see-players
// ge:skill render
// ge:test tests/render_xray_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "render/frame.hpp"
#include "render/view.hpp"

namespace ge::render {

// What is drawn: bits.
inline constexpr uint32_t kXrayOutline = 1;
inline constexpr uint32_t kXrayWire = 2;

// The mask's marks (R8, 0..1).
inline constexpr float kMaskHidden = 0.5f;
inline constexpr float kMaskSeen = 1.0f;

// A fragment is hidden behind the scene's depth by more than this share of its distance plus
// kXraySlack m: a figure's own surface, read back a texel off, is not "behind" itself.
inline constexpr float kXrayTolerance = 0.02f;
inline constexpr float kXraySlack = 0.05f;

struct XrayLook {
  uint32_t mode = 0;               // kXrayOutline | kXrayWire; 0 draws nothing
  float colour[4] = {1, 1, 1, 1};  // sRGB-encoded 0..1, and its alpha
  double range_m = 0;              // a body farther than this (its middle from the eye) is left
                                   // out; 0: no limit
};

// A figure: triangles [first, first + count) of the frame's soup.
struct XrayBody {
  uint32_t first = 0, count = 0;
};

// The scene's depth the bodies are tested against.
struct XrayDepth {
  wgpu::TextureView view;  // Depth32Float
  uint32_t width = 0, height = 0;
  double near_m = 0.1;  // its projection's near plane
  // 0: reversed-z with an infinite far plane (the frame's own: depth = near / distance); above 0:
  // depth 0 at the near plane and 1 at this far plane.
  double far_m = 0;
};

// The output's rectangle the view is drawn into (pixels); all 0: the whole output.
struct XrayRect {
  uint32_t x = 0, y = 0, w = 0, h = 0;
};

struct Xray {
  uint32_t capacity = 0;   // triangles
  uint32_t triangles = 0;  // this frame's, after the range
  uint32_t mode = 0;
  wgpu::Buffer params, points;
  wgpu::BindGroupLayout layout, mask_layout;
  wgpu::BindGroup group, mask_group;
  wgpu::Texture mask;
  wgpu::TextureView mask_view;
  uint32_t mask_w = 0, mask_h = 0;
  wgpu::TextureView depth_bound;  // the depth `group` was made over
  XrayRect rect;
  uint32_t p_mask = 0, p_wire = 0, p_outline = 0;
  std::vector<float> staged;  // four floats a point, camera-relative m
  std::vector<XrayBody> kept;
};

// The pipelines (into `pipelines`, at load) for an output of `format`, and room for `capacity`
// triangles a frame (past them, the farther bodies are left out).
void create_xray(gpu::Device& device, gpu::PipelineSet& pipelines, Xray& xray,
                 wgpu::TextureFormat format = wgpu::TextureFormat::RGBA8Unorm,
                 uint32_t capacity = 65536);

// This frame's bodies (nearest first within the range and the capacity), seen from `view` into
// `rect` of an output `out_w` x `out_h`, tested against `depth`. Nothing is drawn when the look's
// mode is 0 or no body is kept.
void prepare_xray(gpu::Device& device, Xray& xray, std::span<const float> triangles,
                  std::span<const XrayBody> bodies, const FrameView& view, const XrayLook& look,
                  const XrayDepth& depth, uint32_t out_w, uint32_t out_h, XrayRect rect = {});

// The passes "xray.mask" and "xray" over `target` (after post, before the 2D pass); nothing with
// nothing prepared.
void encode_xray(const Xray& xray, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                 wgpu::CommandEncoder& encoder, const wgpu::TextureView& target);

// THE CPU TWINS.
// The distance (m, along the view) a depth `d` stands for.
double xray_scene_distance(double d, const XrayDepth& depth);
// Whether a fragment `own_m` away is hidden behind a scene surface `scene_m` away.
bool xray_hidden(double own_m, double scene_m);
// The outline over a mask (`w` x `h`, row-major, the marks above): 1 where the line is drawn.
std::vector<uint8_t> xray_outline(std::span<const float> mask, uint32_t w, uint32_t h);
// The bodies kept for `eye` (m) within `range_m` (0: all), nearest first by their middle, until
// `capacity` triangles.
std::vector<XrayBody> xray_kept(std::span<const float> triangles, std::span<const XrayBody> bodies,
                                const double eye[3], double range_m, uint32_t capacity);

}  // namespace ge::render
