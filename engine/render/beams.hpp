// THE BEAMS' PASS (docs/rendering.md § Beams): the lightning beams of render/beam.hpp drawn over
// the lit picture, and the burns they leave on the world's surfaces. A game builds each held
// beam's channel (`build_beam`) and hands the shapes with their looks to `prepare_beams` once a
// frame, with the vertices of its burns (a decal system's clipped meshes: engine/detail's
// scorches, their ember from `ember_level`); `encode_beams` draws the burns, then the beams.
//
// - THE BURNS go first, over the opaque picture and under the beams: a scorch's soot multiplies
//   what is there and its ember adds its glow, one blend (src + dst * src.alpha), depth-tested
//   against the surface they lie a millimetre off. Their mask is the game's atlas (`BeamSettings`'
//   picture: a decal atlas's alpha the cover, green the relief).
// - BURNS AND RIBBONS APART (`BeamParts`): a burn is part of the surface it lies on (a scorch, a
//   pool of blood), so it belongs under everything see-through: particles, smoke, water. A frame
//   that draws the ribbons after its smoke (so a beam is not hidden in a cloud it shines through)
//   draws the burns on their own (`BeamParts::burns`, the "burns" pass) right after the opaque
//   world and the ribbons later (`BeamParts::ribbons`); burns drawn after the smoke would be
//   painted over it, a blood pool showing through a blast's smoke that hides the body that bled.
// - THE BEAMS are additive ribbons (render/beams.wgsl), depth-tested, softened against the depth
//   behind them, writing the motion target's reactive channel so TAA does not smear them.
// - Up to kMaxBeamDraws beams a frame with their own looks, `max_segments` segments and
//   `max_burn_verts` burn vertices in all, reserved at create; more are dropped and counted.
//
// ge:summary The beams' pass: lightning ribbons added over the picture, and their burns' soot and
// ember ge:keywords render beams pass ribbon additive glow core sheath burn scorch ember soot decal
// ge:keywords prepare_beams encode_beams create_beams lightning beam-parts burns-pass
// ge:keywords burns-under-smoke draw-order
// ge:skill render
// ge:test tests/render_beam_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "render/beam.hpp"
#include "render/frame.hpp"
#include "render/view.hpp"

namespace ge::render {

inline constexpr uint32_t kMaxBeamDraws = 8;

struct BeamSettings {
  uint32_t max_segments = 2048;
  uint32_t max_burn_verts = 12288;
  // The burns' mask atlas, RGBA8 (a: cover, g: relief); empty: a soft round mark.
  const std::vector<uint8_t>* atlas = nullptr;
  uint32_t atlas_width = 0, atlas_height = 0;
  // An atlas FILLED LATER (in place of `atlas`): the texture made empty at create, and filled by
  // prepare_beams once `atlas_ready` says it is made, or at once (waiting) by the first frame with
  // burns, so a load need not wait for a bake thread (render/bakes.hpp) to make it.
  const std::vector<uint8_t>& (*atlas_later)() = nullptr;
  bool (*atlas_ready)() = nullptr;
};

// One beam to draw: its channel this frame and its look.
struct BeamDraw {
  const BeamShape* shape = nullptr;
  const BeamLook* look = nullptr;
  uint32_t seed = 0;
};

// One vertex of a burn's mesh (three a triangle), in world metres.
struct BurnVertex {
  double at[3] = {0, 0, 0};
  float u = 0, v = 0;  // in the atlas
  float fade = 1;      // its triangle's fade (turned from the decal's normal)
  float soot = 0.85f;  // how dark the scorch makes what is under it, 0..1
  float ember = 0;     // its glow, cd/m^2 (ember_level)
  // How much its mask's relief, not its cover, shapes it (0..1): 0 a scorch's even soot, 1 a bullet
  // hole: its relief (the atlas's green) as a height, dark in its heart, its rim lit from above
  // along `up` (the world's up across the mark, in its uv) and of bare metal in `light`.
  float relief = 0;
  float up[2] = {0, 1};
  float light[3] = {1, 1, 1};  // the light on it, whites (a lightmap's 1 a surface as painted)
  // A HOT burn (a beam's line, a melt) glows KEYED: `glow_keys` whites the eye is adapted to when
  // fresh (`ember` a fresh one's), dimming with its heat, so it burns white-hot in any room; 0 a
  // scorch's dull glow by its luminance, under the pass's kEmberKeys.
  float glow_keys = 0;
  // PAINT (1: blood): the mark lays its own colour over what is under it, `light` already the
  // light on it times that colour, `soot` its opacity; 0 a scorch's or a hole's darkening. Paint
  // shows only where it has spread to (`spread` against the atlas's blue, the blood's `arrive`),
  // its rim (the atlas's relief over the middle) darker, and on a floor it mirrors the room by its
  // `gloss` (the scene kept a frame, render/mirror.hpp) at the pass's `paint_mirror` strength.
  float paint = 0;
  float spread = 1;
  float gloss = 0;
  float normal[3] = {0, 1, 0};  // the surface's, out of it
};

// wgsl's BeamLookGpu, BeamSeg and BurnVert.
struct GpuBeamLook {
  float core[4], glow[4], shape[4], more[4], fine[4];
};
struct GpuBeamSeg {
  float a[4], b[4], c[4];
};
struct GpuBurnVert {
  float at[4], uv[4], more[4], lit[4];
};
struct GpuBeamParams {
  float info[4];
  float more[4];
  GpuBeamLook looks[kMaxBeamDraws];
};

struct Beams {
  BeamSettings settings;
  wgpu::Buffer params, segs, burns;
  wgpu::Texture atlas;
  wgpu::TextureView atlas_view;
  bool atlas_filled = true;  // false while an atlas filled later waits (BeamSettings::atlas_later)
  // The room round the eye a wet pool falls back to where the screen's picture ends
  // (render/room_probe.hpp; set_beam_probe), else a 1-texel blank cube, read as none.
  wgpu::Texture probe_blank;
  wgpu::TextureView probe_blank_view, probe_view;
  wgpu::TextureView depth_view;  // the frame's, as bind_beam_targets was given it
  wgpu::BindGroupLayout layout;
  wgpu::BindGroup group;
  uint32_t p_burn = 0, p_beam = 0;
  // The CPU's staging, reserved at create.
  GpuBeamParams staged{};
  std::vector<GpuBeamSeg> seg_staging;
  std::vector<GpuBurnVert> burn_staging;
  uint32_t seg_count = 0, burn_count = 0;
  uint32_t dropped = 0;  // segments, burn vertices or beams past the reserve this frame
};

void create_beams(gpu::Device& device, gpu::PipelineSet& pipelines, Beams& beams,
                  const wgpu::BindGroupLayout& frame, const BeamSettings& settings);
// Writes an atlas filled later into its texture, once: at once when `wait`, else only once its
// `atlas_ready` says it is made. True when it is in (always, for an atlas given at create).
bool fill_beam_atlas(gpu::Device& device, Beams& beams, bool wait);
// The pass's group over a frame's depth (again after a resize).
void bind_beam_targets(gpu::Device& device, Beams& beams, const FrameTargets& targets);

// CPU (no GPU): this frame's beams and burns staged in `beams`' reserve, camera-relative to
// `view`'s eye. Allocates nothing.
// `paint_mirror`: how strongly wet paint on a floor mirrors the room (0 none; the frame group
// must bind the kept scene for any).
// The room's cube (render/room_probe.hpp) the wet paint marches where the screen ends; the group
// made again when it changes. nullptr: none (the blank).
void set_beam_probe(gpu::Device& device, Beams& beams, const wgpu::TextureView* cube);
void stage_beams(Beams& beams, std::span<const BeamDraw> draws, std::span<const BurnVertex> burns,
                 const FrameView& view, float hot_ember_cd, float paint_mirror = 0);
// stage_beams, then the staging uploaded.
void prepare_beams(gpu::Device& device, Beams& beams, std::span<const BeamDraw> draws,
                   std::span<const BurnVertex> burns, const FrameView& view, float hot_ember_cd,
                   float paint_mirror = 0);

// Which of the pass's draws `encode_beams` records: both in one pass ("beams"), the burns alone
// (a pass of their own, "burns", before anything see-through) or the ribbons alone ("beams").
enum class BeamParts : uint8_t { all, burns, ribbons };

void encode_beams(const Beams& beams, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                  wgpu::CommandEncoder& encoder, const FrameTargets& targets,
                  const wgpu::BindGroup& frame, BeamParts parts = BeamParts::all);
// The same draws into a pass shared with the other see-through kinds (render/frame.hpp's OverPass).
void draw_beams(const Beams& beams, const gpu::PipelineSet& pipelines, OverPass& over,
                const wgpu::BindGroup& frame, BeamParts parts = BeamParts::all);

}  // namespace ge::render
