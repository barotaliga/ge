// The passes a level is drawn with fit a browser's GPU limits: on a device held to WebGPU's default
// limits (`DeviceOptions::default_limits`: 16 sampled textures a shader stage), every pass a viewer
// in a browser makes is made with no GPU error. A pipeline over the limit names itself in the log,
// with its count: give it group 0 with only what its shaders read (render/frame.hpp § What a pass
// reads of group 0), or its own group in parts, as the water's above and below.
//
// ge:summary Tests that a level's passes fit WebGPU's default limits, 16 sampled textures a stage
// ge:keywords test gpu browser limits default_limits sampled-textures web viewer pipeline-layout
// ge:keywords maxsampledtexturespershaderstage bind-group-layout too-many-textures ge_gpu_limits
// ge:skill render gpu testing
#include <memory>
#include <vector>

#include "check.hpp"
#include "gpu/pipeline.hpp"
#include "gpu_support.hpp"
#include "render/beams.hpp"
#include "render/bloom.hpp"
#include "render/bolts.hpp"
#include "render/casings.hpp"
#include "render/clouds.hpp"
#include "render/explosions.hpp"
#include "render/flame.hpp"
#include "render/fog.hpp"
#include "render/frame.hpp"
#include "render/gas_globe.hpp"
#include "render/glass.hpp"
#include "render/haze.hpp"
#include "render/liquid.hpp"
#include "render/living_fog.hpp"
#include "render/morph.hpp"
#include "render/morph_living.hpp"
#include "render/orb.hpp"
#include "render/particles.hpp"
#include "render/portal_water.hpp"
#include "render/post.hpp"
#include "render/precip.hpp"
#include "render/relight.hpp"
#include "render/sky.hpp"
#include "render/splat.hpp"
#include "render/swipe.hpp"
#include "render/taa.hpp"
#include "render/tether.hpp"
#include "render/trace.hpp"
#include "render/underwater.hpp"
#include "render/water.hpp"
#include "render/wet_lens.hpp"

namespace {

namespace r = ge::render;

// One triangle, painted and with a surface of its own, so the material pipelines are made too.
r::MorphModel triangle() {
  r::MorphModel m;
  m.uv = {0, 0, 1, 0, 0, 1};
  m.indices = {0, 1, 2};
  m.positions = {{0, 0, 0, 1, 0, 0, 0, 1, 0}};
  m.normals = {{0, 0, 1, 0, 0, 1, 0, 0, 1}};
  m.skin.width = m.skin.height = 4;
  m.skin.rgba.assign(64, 200);
  m.skin.marks.assign(16, 0);
  m.skin.surface.width = m.skin.surface.height = 4;
  m.skin.surface.rgba.assign(64, 200);
  return m;
}

// Everything the passes are kept in, whole until the device has answered for them.
struct Passes {
  ge::gpu::PipelineSet pipelines;
  r::Sky sky;
  r::CloudPass clouds;
  r::Post post;
  r::Bloom bloom;
  r::Taa taa;
  r::TraceScene trace;
  r::Relight relight;
  r::Morph morph;
  r::MorphLiving living;
  r::Fog fog;
  r::LivingFog living_fog;
  r::Water water;
  r::Underwater under;
  r::Liquids liquids;
  r::Glass glass;
  r::PortalWater portal;
  r::Beams beams;
  r::Bolts bolts;
  r::Casings casings;
  r::Explosions explosions;
  r::Flames flames;
  r::GasGlobes globes;
  r::Haze haze;
  r::Orbs orbs;
  r::Particles particles;
  r::Precip precip;
  r::Splats splats;
  r::Swipes swipes;
  r::Tethers tethers;
  r::WetLens lens;
};

}  // namespace

TEST(every_pass_of_a_level_fits_a_browsers_limits) {
  auto d = ge::test::test_device({.default_limits = true});
  if (!d) return;
  CHECK(d->limits.maxSampledTexturesPerShaderStage == 16);
  const auto p = std::make_unique<Passes>();
  auto& set = p->pipelines;
  const wgpu::Buffer uniforms =
      r::make_buffer(*d, "test.frame", sizeof(r::FrameUniforms), wgpu::BufferUsage::Uniform);
  const wgpu::BindGroupLayout frame = r::frame_layout(*d);
  r::create_sky(*d, set, p->sky, uniforms, frame);
  r::create_clouds(*d, set, p->clouds, frame);
  r::create_bloom_pipelines(*d, set, p->bloom, {});
  r::create_post(*d, set, p->post, frame, wgpu::TextureFormat::RGBA8Unorm);
  r::create_taa(*d, set, p->taa, frame, {});
  const std::vector<float> corners = {0, 0, 0, 1, 0, 0, 0, 1, 0};
  const std::vector<uint32_t> face = {0, 1, 2};
  r::create_trace_scene(*d, p->trace, r::build_trace(corners, face));
  r::create_relight(*d, set, p->relight, p->trace.layout);
  const std::vector<r::MorphModel> models = {triangle()};
  r::TintRamps ramps;
  const float cloth[3] = {0.35f, 0.3f, 0.2f};
  r::ramp_from(ramps, cloth);
  CHECK(r::create_morph(*d, set, p->morph, frame, models, ramps));
  CHECK(bool(p->morph.material_layout));
  r::create_morph_living(*d, set, p->living, p->morph, frame, p->relight);
  // A level's walls are its game's own (their group and their maps): what they have to spare is
  // what the frame's part and the living light's leave.
  const wgpu::BindGroupLayout walls = r::make_layout(
      *d, "test.walls",
      {r::Slot::texture, r::Slot::texture, r::Slot::texture, r::Slot::texture, r::Slot::texture},
      wgpu::ShaderStage::Fragment);
  r::make_pipeline_layout(*d, "test.walls",
                          {r::frame_layout(*d, r::kFrameWalls), walls, p->relight.layout});
  r::create_fog(*d, set, p->fog, frame, nullptr);
  r::create_living_fog(*d, set, p->living_fog, p->fog, p->trace.layout);
  r::create_water(*d, set, p->water, frame);
  r::create_underwater(*d, set, p->under, frame);
  r::create_liquid(*d, set, p->liquids, frame);
  r::create_glass(*d, set, p->glass);
  r::create_portal_water(*d, set, p->portal, p->glass);
  r::create_beams(*d, set, p->beams, frame, {});
  r::create_bolts(*d, set, p->bolts, frame);
  r::create_casings(*d, set, p->casings, frame);
  r::create_explosions(*d, set, p->explosions, frame);
  r::create_flames(*d, set, p->flames, frame);
  r::create_globes(*d, set, p->globes, frame);
  r::create_haze(*d, set, p->haze, frame);
  r::create_orbs(*d, set, p->orbs, frame);
  r::create_particles(*d, set, p->particles, frame);
  r::create_precip(*d, set, p->precip, frame);
  r::create_splats(*d, set, p->splats, frame);
  r::create_swipes(*d, set, p->swipes, frame);
  r::create_tethers(*d, set, p->tethers, frame);
  r::create_wet_lens(*d, set, p->lens, frame);
  CHECK(set.finish(*d));
  d->device.Tick();
  d->instance.ProcessEvents();
  CHECK(d->errors.load() == 0);
}

TEST(a_pass_over_a_browsers_limits_is_an_error_there) {
  auto d = ge::test::test_device({.default_limits = true});
  if (!d) return;
  using enum r::Slot;
  const wgpu::BindGroupLayout seven = r::make_layout(
      *d, "test.seven", {texture, texture, texture, texture, texture, texture, texture},
      wgpu::ShaderStage::Fragment);
  r::make_pipeline_layout(*d, "test.seventeen", {r::frame_layout(*d), seven});  // 10 and 7
  d->device.Tick();
  d->instance.ProcessEvents();
  CHECK(d->errors.load() == 1);
}
