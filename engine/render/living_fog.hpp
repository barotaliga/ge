// THE LIVING FOG: the light in the fog that fills all the air (render/view.hpp's `FlatFog`). How
// much a fog hides stays its closed law of the distance; what it is MADE OF is worked out here, so
// a far wall no longer sinks into one flat colour but into the light that is there:
//
// - THE SKY, by direction: whatever sky the frame draws, its clouds with it, blurred as fog blurs
// it
//   (a narrow lobe and a wide one on a small map). A wall under the open sky fades into the sky
//   behind it: a sunset's red on one side of a yard and its blue on the other.
// - THE LAMPS a place in the air can see (relight/air.hpp), live: a torch's halo flickers with it,
// a
//   lamp round a corner lights none of the fog on this side, a closed room's fog has the room's own
//   light and none of the sky's.
// - WHAT MOVES: a rocket or a blast (the living light's guests) lights the fog it flies through,
// and
//   the wall it passes behind hides it.
// - BANKS: the fog lies in slow drifting banks, thicker here and thinner there, its mean kept.
//
// THE COST does not follow the lamps or the picture's size: the light is worked out in a coarse
// grid of froxels, summed along the eye's rays, and read by one fetch a pixel. The law is worked
// out at the pixel, so no slice of the grid ever shows as a band.
//
// WHERE IT GOES: the volume lies behind the fog in areas' (render/fog.hpp) in one texture, since a
// material has no texture slot left: create the `Fog` with `FogSettings::air_slices`, then
// create_living_fog. A frame: prepare_living_fog after prepare_relight, living_fog_uniforms after
// fog_uniforms, encode_living_fog after encode_relight and before the world. With `FlatFog::live` 0
// (or no density) nothing runs and every pixel keeps its bits.
//
// ge:summary The living fog: distance fog lit by the drawn sky, the lamps in sight, rockets, banks
// ge:keywords render fog living-fog distance-fog flat-fog sky-lit-fog lamp-halo
// ge:keywords rocket-glow fog-bank
// ge:keywords create_living_fog prepare_living_fog encode_living_fog froxel air-field in-scatter
// ge:skill render
// ge:test tests/render_living_fog_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "relight/air.hpp"
#include "render/fog.hpp"
#include "render/frame.hpp"
#include "render/relight.hpp"
#include "render/trace.hpp"
#include "render/view.hpp"

namespace ge::render {

// What the air asks about the guests a frame, a cell about one guest with three rays, a lane
// each: the pass costs this at most, however many fly.
inline constexpr uint32_t kFogAirAsks = 1024;
inline constexpr uint32_t kFogAirTurn = 4;  // frames until a cell asks again

// What the CPU keeps of a cell of the air: which guests it was last asked about.
struct FogAirView {
  uint32_t near_at = 0;         // the last frame a guest was near it
  uint32_t now = 0, asked = 0;  // the guests near it, and those it asked about: a sum of their
                                // names; asked 0: it knows nothing yet
  uint32_t guests = 0;          // which places of Relight::guest hold them, a bit each
  bool open = false;            // open air: a cell in rock sees none
};

struct LivingFogSettings {
  uint32_t width = 96, height = 54;  // the froxels the light is worked out in; as many slices as
                                     // FogSettings::air_slices
  double range = 260;                // m: the last slice at most; nearer in a thicker fog
  double history = 0.65;  // the old share of a froxel's still light when its turn comes, one frame
                          // in four
};

struct LivingFog {
  LivingFogSettings settings;
  uint32_t slices = 0;  // 0: not made
  bool on = false;      // this frame draws it
  double range = 0;     // m, this frame's
  uint32_t guests = 0;  // the places of Relight::guest up to the last one held
  uint32_t jobs = 0;    // what the air asks this frame, kFogAirAsks at most

  // Its own.
  wgpu::Texture media[2], spark, lobes;
  wgpu::TextureView media_view[2], spark_view, lobes_view;
  wgpu::Buffer params, rays, cells, halos, views, job_list, no_info, no_lamps;
  wgpu::BindGroupLayout sky_layout, light_layout, gather_layout, seen_layout;
  wgpu::BindGroup sky_group, light_group[2], gather_group[2], seen_group;
  wgpu::Sampler linear;
  uint32_t p_rays = 0, p_lobes = 0, p_light = 0, p_gather = 0, p_seen = 0;
  relight::AirField air;  // the grid's place (its cells are on the GPU)
  std::vector<uint32_t> staged_jobs, near_cells;
  std::vector<FogAirView> cell_views;
  uint32_t count = 0;  // frames
  int current = 0;
  bool had_last = false;
  uint32_t areas = 0, volume_width = 0, volume_height = 0;
};

// The textures and pipelines (into `pipelines`, before the load ends). `fog` was created with
// air_slices, `frame` is group 0's layout, `trace` a TraceScene's (render/trace.hpp).
void create_living_fog(gpu::Device& device, gpu::PipelineSet& pipelines, LivingFog& living,
                       const Fog& fog, const wgpu::BindGroupLayout& trace,
                       const LivingFogSettings& settings = {});
// A world's air, after set_relight_field for the same world. An empty one: open sky everywhere, no
// lamps.
void set_living_fog_air(gpu::Device& device, LivingFog& living, const Relight* relight,
                        const relight::AirField& air);
// The frame's: whether it draws (`view.flat_fog`), how far it reaches, the cells near a guest.
void prepare_living_fog(gpu::Device& device, LivingFog& living, const FrameView& view,
                        const Relight* relight, bool cut = false);
// The frame block's fog row, after fog_uniforms and before the block is written.
void living_fog_uniforms(const LivingFog& living, const Fog& fog, FrameUniforms& u);
// The passes `airfog.sky`, `airfog.guests` (only with guests) and `airfog.light`. `trace` may be
// null: the guests then light no fog.
void encode_living_fog(LivingFog& living, const gpu::PipelineSet& pipelines,
                       const TraceScene* trace, FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                       const FrameGroup& frame);

}  // namespace ge::render
