// THE WORLD'S CULL (r_cull): which of a map's faces a frame draws. Each face is a CHUNK (its run of
// triangles in the renderer's kind-sorted indices, its box, its kind). On the CPU, the eye's leaf
// picks the POTENTIALLY VISIBLE SET (brush/map.hpp's `potentially_visible`; a brush model's faces,
// a door's or a lift's, are always in it). On the GPU (bsp_cull.wgsl), in TWO PHASES round the
// depth pyramid (render/hiz.hpp): the EARLY phase draws the set's faces in the frustum that LAST
// frame's pyramid does not hide, leaving out a flat solid face of the world turned away from the
// eye (its back is never drawn); then the pyramid is built from that depth, and the LATE phase
// draws the faces the early one held back that this frame's pyramid shows after all. So a fast
// turn never leaves a hole. Each phase compacts its faces' triangles by a scan in the faces' own
// order, so the frame's pixels never hang on the order the GPU's threads ran in, and draws a kind
// with one indirect draw.
//
// The passes: "bsp.cull" (the early phase's three dispatches), the renderer's "bsp", "hiz",
// "bsp.cull.late" and "bsp.late" (bsp_draw.hpp's `encode_bsp`).
//
// ge:summary The world's cull: the eye's PVS on the CPU, the frustum and Hi-Z in two GPU phases
// ge:keywords bsp cull r_cull pvs potentially-visible hi-z occlusion two-phase indirect chunk scan
// ge:keywords r_nocull r_drawworld r_showtris bsp_set_edges
// ge:skill brush render
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include "brush/app/draw_data.hpp"
#include "brush/app/material_lines.hpp"
#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "render/frame.hpp"
#include "render/hiz.hpp"

namespace ge::brush::app {

struct GpuChunk {
  float lo[3];
  uint32_t first;
  float hi[3];
  uint32_t count;
  // The kind, then how it can face away: 1 when `plane` is the face's one side, 2 when `plane` is
  // a curved piece's normal cone (its axis, then the cone's cutoff: render/meshlets.hpp), 0 never.
  uint32_t info[4];
  // A flat world face's plane (normal, then minus its distance): the face is turned away from an
  // eye behind it, and so drawn by no view from there (its back is never drawn). A curved piece's
  // cone: every triangle in it faces away from an eye that the cone's test, made round the box's
  // sphere, puts behind them all.
  float plane[4];
};

struct BspCull {
  uint32_t chunks = 0, total = 0;  // faces drawn, indices in the source
  std::vector<uint32_t> surface;   // each chunk's map surface
  std::vector<uint8_t> world;      // each chunk: 1 the world's (the PVS decides), 0 a model's
  std::vector<uint32_t> model;     // each chunk's brush model (0 the world)
  std::vector<GpuChunk> placed;    // each chunk as the map built it
  // Each brush model's offset (engine metres) and 1 in w when it is hidden (bsp_draw.hpp's
  // `set_movers`); `moved` until prepare_bsp_cull has moved the chunks' boxes with them.
  std::vector<std::array<float, 4>> moves;
  // Each brush model's turn about the map's origin (a quaternion x y z w; `set_movers`).
  std::vector<std::array<float, 4>> turns;
  bool moved = false;
  wgpu::Buffer src, chunk_buf, pvs, dst, words, args, params;  // words: size, state a chunk
  std::vector<uint32_t> args_reset;
  render::Hiz hiz;
  wgpu::BindGroupLayout layout;
  wgpu::BindGroup group;  // with the pyramid (create_bsp_cull_targets)
  uint32_t p_test_early = 0, p_scan_early = 0, p_copy_early = 0;
  uint32_t p_test_late = 0, p_scan_late = 0, p_copy_late = 0;
  // This frame's (prepare_bsp_cull).
  uint32_t eye_leaf = 0;
  uint32_t in_set = 0;  // chunks in the potentially visible set
  std::vector<uint8_t> seen;
  // Three rows of a bit a chunk (bsp_cull.wgsl's pvs): in the set, a light of the moment's
  // reaching it, the sky (`sky_seen`, when this frame lights by it).
  std::vector<uint32_t> bits;
  uint32_t solid = 0;              // the solid faces, the first chunks
  std::vector<uint32_t> sky_seen;  // a bit a chunk: a solid face the sky may light (face_reach.hpp)
  // The map's visibility seeing on into its water (brush/map.hpp's `see_into_water`), made the
  // first frame a see-through water asks for it.
  std::vector<uint8_t> into_water;
  bool into_water_made = false;
};

// Whether a sky face of this frame's set can be on screen (after prepare_bsp_cull; `planes` as
// box_may_show's). True too where the set is no answer: an eye in the solid or outside the map sees
// past the faces.
bool sky_may_show(const BspCull& cull, const Scene& scene, const float planes[5][4],
                  const double eye[3]);

// What the last frame's cull did, in chunks (faces).
struct CullStats {
  uint32_t chunks = 0;
  uint32_t pvs = 0;              // left out by the potentially visible set
  uint32_t frustum = 0;          // outside the frustum
  uint32_t occluded = 0;         // hidden by the last frame's pyramid (tested again late)
  uint32_t hidden = 0;           // hidden by this frame's pyramid too
  uint32_t away = 0;             // turned away from the eye (a flat face seen from behind, a
                                 // curved piece whose cone faces away)
  uint32_t early = 0, late = 0;  // drawn by each phase
};

// The chunks for `scene` over the renderer's kind-sorted `src` (made with Storage use; `sorted`
// its indices on the CPU): `chunk_of` (first, count, kind, surface) in the source's order. A
// surface may be cut into several chunks (a curved patch into meshlets); `cones` holds each
// chunk's normal cone (axis, cutoff; a cutoff of 1 or more, or an empty span: none). The pipelines
// go to the manifest.
void create_bsp_cull(gpu::Device& device, gpu::PipelineSet& pipelines, BspCull& cull,
                     const Scene& scene, const std::vector<std::array<uint32_t, 4>>& chunk_of,
                     std::span<const uint32_t> sorted, std::span<const std::array<float, 4>> cones,
                     const wgpu::Buffer& src, const wgpu::BindGroupLayout& frame);
// The pyramid at the targets' size, and the group that reads it (again when they change).
void create_bsp_cull_targets(gpu::Device& device, BspCull& cull,
                             const render::FrameTargets& targets);
// This frame's set from the eye (engine metres; `pvs` false: every face), the arguments reset.
// `areas`: the areas shown (brush/map.hpp's `potentially_visible`); empty, every area.
// `into_water`: the water is drawn see-through, so the set sees on into it (`see_into_water`).
// `facing_only`: no set, frustum or pyramid; only the faces turned away are left out (a lab's
// reference picture). `no_frustum` (r_nocull): no frustum or pyramid; `no_world` (r_drawworld 0):
// no face of the world's, only the brush models'.
// `moment`: the lights of the moment's (x y z, their reach; metres), and `sky`, the sky lit in real
// time: what parts the solid faces by class (FaceClass).
struct CullAsks {
  bool facing_only = false, no_frustum = false, no_world = false;
  std::span<const std::array<float, 4>> moment = {};
  bool sky = false;
};
void prepare_bsp_cull(gpu::Device& device, BspCull& cull, const Scene& scene, const double eye[3],
                      bool pyramid, bool pvs = true, std::span<const uint8_t> areas = {},
                      bool into_water = false, CullAsks asks = {});
// A phase's three dispatches (0 early, 1 late).
void encode_bsp_cull(const BspCull& cull, const gpu::PipelineSet& pipelines,
                     render::FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                     const wgpu::BindGroup& frame, int phase);
// THE SOLID FACES BY THE LIGHT THAT CAN REACH THEM (face_reach.hpp), each class a draw of its own
// beside the solid kind's (which draws them all): `plain` neither the sky in real time nor a light
// of the moment's, `sky` the sky alone, `moment` a light of the moment's (and the sky or not).
enum class FaceClass : int { plain = 0, sky = 1, moment = 2 };
inline constexpr int kFaceClasses = 3;
inline constexpr int kCullDraws = kKinds + kFaceClasses;  // a phase's draws
// A phase's draw for kind `k`: the offset of its indirect arguments in `args`.
inline uint64_t cull_args_at(int phase, int kind) {
  return uint64_t(phase * kCullDraws + kind) * 20;
}
inline uint64_t cull_args_at(int phase, FaceClass c) {
  return cull_args_at(phase, kKinds + int(c));
}

// r_showtris: the line ends (three floats each, two a line) of every triangle's edges in this
// frame's set (`culled`; else every face but the removed brush models'), the sky's left out, round
// the eye (engine metres: each point minus `eye`), at most kMostLinePoints (material_lines.hpp).
// The frustum and the pyramid run on the GPU: edges they leave out are drawn too.
void bsp_set_edges(const BspCull& c, const Scene& scene, const double eye[3], bool culled,
                   std::vector<float>* points);

// Labs and tests (block): the last frame's counts.
CullStats read_bsp_cull(gpu::Device& device, const BspCull& cull);

}  // namespace ge::brush::app
