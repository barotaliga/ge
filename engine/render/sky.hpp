// THE SKY: a physically based atmosphere from lookup tables built by compute (the scheme of
// Hillaire, 2020; docs/rendering.md § Sky, atmosphere and clouds), the sky pass that draws it
// behind the opaque passes, and group 0 of every draw (the frame block and these tables:
// render/wgsl/frame.wgsl).
//
// WHAT IS REDRAWN WHEN (prepare decides, encode obeys):
// - the transmittance and multiple-scattering tables: the first frame, and when the sky's air
//   changes (render/sky_style.hpp: a sky type picked, its air knob turned), with every table after;
// - the sky-view table and the sky's light: when the real sun's direction has turned more than
//   kSunTurn or the eye's altitude has moved more than kEyeMove since they were built;
// - at night (the moon's light set: render/night.hpp) the MOON's sky-view table and light, the
//   same way when the moon has; by day never, so the day's work is the same;
// - the aerial-perspective volume and the shafts' volume (the share of the sun the air along each
//   of a grid of the screen's rays gets, past the cloud's shadow: frame.wgsl's `shafts`): every
//   frame (they are the camera's).
// The shaders are render/sky_tables.wgsl, render/sky_shafts.wgsl and render/sky.wgsl; the tables'
// sizes are stated in render/wgsl/atmosphere.wgsl and restated here for the textures
// (`kSkyViewSize`, …).
//
// ge:summary The sky: atmosphere tables by compute, aerial perspective, the sky pass, group 0
// ge:keywords render sky atmosphere hillaire transmittance multiple-scattering sky-view
// ge:keywords aerial-perspective haze froxel sun-disc sky-light irradiance lookup-table lut
// ge:keywords frame-layout frame_group create_sky prepare_sky encode_sky_tables draw_sky
// ge:keywords read_sky_light sky-light-readback moon-sky moon_view two-skies
// ge:keywords shafts shaft-volume god-rays light-shafts cloud-shadow-in-the-air
// ge:skill render
// ge:test tests/render_sky_test.cpp
#pragma once

#include <cstdint>

#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "render/clouds.hpp"
#include "render/frame.hpp"
#include "render/moon.hpp"
#include "render/moon_maps.hpp"
#include "render/sky_paint.hpp"
#include "render/stars.hpp"

namespace ge::render {

// render/wgsl/atmosphere.wgsl's table sizes.
inline constexpr uint32_t kTransmittanceW = 256, kTransmittanceH = 64;
inline constexpr uint32_t kMultiscatterW = 32, kMultiscatterH = 32;
inline constexpr uint32_t kSkyViewW = 192, kSkyViewH = 108;
inline constexpr uint32_t kAerialW = 32, kAerialH = 32, kAerialD = 32;
// frame.wgsl's kShaftSize: the shafts' volume, its rays across and down the screen and its slices
// out to kShaftReach.
inline constexpr uint32_t kShaftW = 128, kShaftH = 72, kShaftD = 32;
// The slices walked for a frame whose air ends near (FrameView::air_reach_m), and how far they
// serve, m: a read at a distance blends the slices round 32 sqrt(distance / kShaftReach) - 1, so
// the first five serve (5 / 32)^2 of the reach.
inline constexpr uint32_t kShaftNearD = 5;
inline constexpr double kShaftNearM = 20000.0 * kShaftNearD * kShaftNearD / (kShaftD * kShaftD);
inline constexpr uint64_t kSkyLightBytes = 80;  // frame.wgsl's SkyLight: five vec4f
// After them the cloud a mirror shows (render/clouds.hpp's `encode_clouds_seen`): a row that says
// its square's side, then its texels.
inline constexpr uint32_t kCloudSeenSide = 256;
inline constexpr uint64_t kCloudSeenAt = kSkyLightBytes + 16;
inline constexpr uint64_t kSkyLightWhole =
    kCloudSeenAt + uint64_t{kCloudSeenSide} * kCloudSeenSide * 8;
// Rebuild thresholds: the sun's turn (the cosine of the angle) and the eye's move, m.
inline constexpr double kSunTurnCos = 0.99996;  // about half a degree
inline constexpr double kEyeMove = 50.0;
// The aerial volume is kept while the view it was made for holds (render/sky.cpp's `aerial_key`),
// and made again at least this often, frames, so a change the key leaves out (the screen's shape)
// heals within a moment.
inline constexpr uint32_t kAerialKeepFrames = 30;
// How often a painted sky's square for mirrors is drawn again, frames: it changes slowly.
inline constexpr uint32_t kPaintSeenFrames = 8;

// Group 0 of every draw (frame.wgsl's bindings), or only those `reads` names: made once a device.
wgpu::BindGroupLayout frame_layout(gpu::Device& device, uint32_t reads = kFrameAll);

struct Sky {  // NOLINT(clang-analyzer-optin.performance.Padding): one a view, fields by subject
  wgpu::Texture transmittance, multiscatter, sky_view, moon_view, aerial, shafts, blank, no_fog;
  wgpu::TextureView transmittance_view, multiscatter_view, sky_view_view, moon_view_view,
      aerial_view, shafts_view, blank_view;
  wgpu::TextureView no_fog_view;  // group 0's fog volume without render/fog.hpp: clear air
  wgpu::Buffer light;             // frame.wgsl's SkyLight: the sky's four rows, then the eye's
                                  // (render/eye.hpp), then the cloud a mirror shows
  wgpu::Buffer no_lights;  // an empty local light list (render/lights.hpp), for a frame with none
  // Group 0's lamps' shadow atlas without render/lamp_shadows.hpp (1 x 1, nothing cast), and the
  // comparison sampler every atlas is read with (frame.wgsl's 13 and 14).
  wgpu::Texture no_lamp_atlas;
  wgpu::TextureView no_lamp_atlas_view;
  wgpu::Sampler lamp_compare;
  wgpu::Sampler sampler;
  wgpu::Texture galaxy;  // the galaxy's map (render/sky_maps.hpp), the sky pass's group 1
  wgpu::Buffer stars;    // the stars' field (render/stars.hpp), the star pass's
  wgpu::BindGroupLayout field_layout;
  wgpu::BindGroup field_group;
  uint32_t p_stars = 0;
  // The airliners (render/aircraft.hpp): their buffer, group and pipeline, and how many this frame.
  wgpu::Buffer flights;
  wgpu::BindGroup flight_group;
  uint32_t p_flights = 0;
  int draw_flights = 0;
  wgpu::Queue queue;
  bool draw_stars = false;  // some star can be seen this frame (prepare_sky)
  MoonTexture moon;         // the moon's albedo map (render/moon.hpp), beside it
  MoonMaps moons;           // other worlds' moons' maps (render/moon_maps.hpp), beside that
  // THE PAINTED SKY (render/sky_paint.hpp): its numbers, whether this frame's sky is one, and the
  // small square of it a mirror reads, drawn again every kPaintSeenFrames.
  wgpu::Buffer paint;
  wgpu::Texture paint_seen;
  wgpu::TextureView paint_seen_view;
  uint32_t p_paint = 0, p_paint_seen = 0;
  bool painted = false;
  bool mirror_paint = false;  // draw the square this frame
  uint32_t paint_age = 0;
  wgpu::BindGroupLayout star_layout;
  wgpu::BindGroup star_group;
  // THE CLOUD BEFORE IT (render/clouds.hpp's `encode_clouds_before_sky`): the cloud lit this frame,
  // which the sky pass reads to leave out what no light comes through. `no_cloud` is a texel that
  // lets all through, `behind_group` star_group with the cloud `behind_view` in its place, and
  // `behind` whether this frame's is it (prepare_sky clears it).
  wgpu::Texture no_cloud;
  wgpu::TextureView no_cloud_view, behind_view;
  wgpu::BindGroup behind_group;
  bool behind = false;
  CloudNoise cloud;  // the cloud's noise, bound beside the tables (frame.wgsl's 8 and 9)
  // Set before create_sky: the cloud's noise made empty and filled by prepare_sky once the bake
  // thread has made it (render/bakes.hpp), or at once by the first frame with cloud layers, so a
  // look that draws none (the classic one) never waits for it while a map loads. Explosions, fog
  // in areas and the far land read it too: a game drawing those right after its load calls
  // fill_cloud_noise(sky.cloud, true) first, or they read 0 until the bake ends.
  bool noise_later = false;
  // Set before create_sky: the stars' and moons' maps, their group (star_group) and the sky
  // pass's shader and pipeline (p_draw) left for create_sky_faces, so a look that never draws the
  // sky pass (the classic one) never builds them while a map loads. A game with it set calls
  // create_sky_faces in a load step (gpu/device.hpp's begin_load), before its first encode_sky
  // and before the pipeline set's `finish`; until then encode_sky draws nothing.
  bool faces_later = false;
  // What create_sky_faces makes the pass's pipeline with when `faces_later`: the frame's group 0
  // layout and the pipeline set create_sky was given, which outlives the sky.
  wgpu::BindGroupLayout draw_frame;
  gpu::PipelineSet* draw_pipelines = nullptr;
  wgpu::BindGroupLayout in_layout, out_2d, out_3d, out_buffer;
  uint32_t p_transmittance = 0, p_multiscatter = 0, p_sky_view = 0, p_aerial = 0, p_light = 0;
  uint32_t p_moon_view = 0, p_moon_light = 0, p_draw = 0;
  uint32_t p_shafts[2] = {};  // the whole volume, or its near slices
  wgpu::BindGroup g_transmittance[2], g_multiscatter[2], g_sky_view[2], g_aerial[2], g_light[2];
  // The shafts' pass: group 0 the frame block and the cloud's noise at the frame group's
  // bindings (0, 8 and 9), group 1 the volume.
  wgpu::BindGroupLayout shafts_in;
  wgpu::BindGroup g_shafts[2];
  wgpu::BindGroup g_moon_view[2], g_moon_light[2];
  // What prepare decided for this frame, kept until the tables' pass has made it (a frame dropped
  // between the two loses nothing).
  bool build_tables = true;
  bool build_view = true;
  bool build_moon = false;
  // The aerial volume (only when the view it was made for moved) and the shafts' (only while the
  // cloud's shadow can reach the air: frame.wgsl's `shafts` reads nothing otherwise).
  bool build_aerial = true;
  bool build_shafts = true;
  bool near_shafts = false;  // only the near slices (FrameView::air_reach_m)
  double built_aerial[13] = {};
  uint32_t aerial_age = 0;
  bool built = false;
  double built_sun[3] = {0, 0, 0};
  double built_eye_m = 0;
  SkyStyle built_air{};  // the air the tables were built in (render/sky_style.hpp)
  double built_moon[3] = {0, 0, 0};
  double built_moon_eye_m = 0;
  bool moon_built = false;
};

// Make the tables and add the sky's pipelines to the manifest (the draw for an HDR target with
// the frame's depth). `uniforms` is the frame block's buffer.
void create_sky(gpu::Device& device, gpu::PipelineSet& pipelines, Sky& sky,
                const wgpu::Buffer& uniforms, const wgpu::BindGroupLayout& frame);
// Group 0 of every draw, made once the sky's tables exist. `lights` is the frame's local lights
// (render/lights.hpp's `Lights::buffer`, binding 10); none: the sky's empty list. `fog` is the fog
// in areas' volume (render/fog.hpp's `Fog::volume_view`, binding 11); null, the sky's clear air.
// `ao` is the ambient occlusion's target (render/ao.hpp, binding 12), or none for the blank (no
// occlusion). `lamp_atlas` is the lamps' shadow atlas (render/lamp_shadows.hpp's
// `LampShadows::atlas_view`, binding 13), or none for the sky's empty one; never bind it to a
// group the atlas's own passes read. `mirror` is the last frame's kept scene (render/mirror.hpp's
// `Mirror::last_view`, binding 15), or none for the blank (nothing reflected); never bind it to
// the group of a pass that keeps the scene.
FrameGroup frame_group(gpu::Device& device, const wgpu::BindGroupLayout& layout,
                       const wgpu::Buffer& uniforms, const Sky& sky,
                       const wgpu::Buffer& lights = nullptr, const wgpu::TextureView& fog = nullptr,
                       const wgpu::TextureView& ao = nullptr,
                       const wgpu::TextureView& lamp_atlas = nullptr,
                       const wgpu::TextureView& mirror = nullptr);

// The sky pass's faces: the stars' map, the moon's, the other moons' and the group binding them,
// and with `faces_later` the pass's pipeline too (create_sky makes them all unless
// `faces_later`). Once only: a later call does nothing.
void create_sky_faces(gpu::Device& device, Sky& sky);
// Decide which tables this frame rebuilds.
void prepare_sky(Sky& sky, const FrameView& view);
// The tables' compute passes, each only when it has something to make: "sky.tables" (the
// transmittance, multiscatter, view and moon tables prepare decided), "sky.aerial" (the aerial
// volume) and "sky.shafts" (after the frame block is written: the shafts read its camera and
// cloud).
// The sky pass draws behind the lit cloud `lit` this frame (its transmittance in alpha):
// render/clouds.hpp's `encode_clouds_before_sky` calls it. Nothing before create_sky_faces.
void set_sky_behind(gpu::Device& device, Sky& sky, const wgpu::TextureView& lit);
void encode_sky_tables(Sky& sky, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                       wgpu::CommandEncoder& encoder);
// What the sky's light buffer holds after the last tables' pass (frame.wgsl's SkyLight), read
// back blocking: for tests and labs, never in a frame.
struct SkyLightReading {
  double irradiance_up[3];  // the sun's sky's irradiance on an up-facing surface, per unit sun
  double sun_at_eye[3];     // the sun's transmittance to the eye
  double moon_up[3];        // the moon's sky's, per unit of its light
  double moon_at_eye[3];    // the moon's transmittance to the eye
  double eye[4];            // the eye's adaptation (render/eye.hpp's EyeReading, in its order)
};
SkyLightReading read_sky_light(gpu::Device& device, const Sky& sky);

// The sky pass ("sky"): into the frame's HDR target over its depth (both loaded). Nothing while
// the faces are not made (`faces_later` without create_sky_faces).
// With `encode_clouds_before_sky` called first, the pixels a cloud lets nothing through cost
// nothing.
void encode_sky(const Sky& sky, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                wgpu::CommandEncoder& encoder, const FrameTargets& targets,
                const wgpu::BindGroup& frame);

}  // namespace ge::render
