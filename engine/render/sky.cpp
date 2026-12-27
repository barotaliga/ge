// The sky's tables and pipelines made, the rebuild decision, the tables' compute pass and the
// sky pass.
//
// ge:summary The sky's tables, pipelines, rebuild decision and passes
// ge:keywords render sky tables compute-pass sky-pass rebuild threshold
// ge:skill render
// ge:test tests/render_sky_test.cpp
#include "render/sky.hpp"

#include <cmath>
#include <cstring>

#include "prof/zones.hpp"
#include "render/aircraft.hpp"
#include "render/aircraft.wgsl.hpp"
#include "render/lights.hpp"
#include "render/sky.wgsl.hpp"
#include "render/sky_maps.hpp"
#include "render/sky_paint.wgsl.hpp"
#include "render/sky_shafts.wgsl.hpp"
#include "render/sky_tables.wgsl.hpp"
#include "render/stars.wgsl.hpp"

namespace ge::render {

namespace {

using TU = wgpu::TextureUsage;

uint32_t groups(uint32_t n, uint32_t size) { return (n + size - 1) / size; }

uint32_t add_table(gpu::Device& device, gpu::PipelineSet& pipelines,
                   const wgpu::ShaderModule& module, const wgpu::PipelineLayout& layout,
                   const char* entry, const char* label) {
  wgpu::ComputePipelineDescriptor desc{};
  desc.label = label;
  desc.layout = layout;
  desc.compute.module = module;
  desc.compute.entryPoint = entry;
  return pipelines.add_compute(device, desc);
}

// The sky pass: a full-screen triangle at the far plane, tested `equal` against the depth.
void make_sky_draw(gpu::Device& device, gpu::PipelineSet& pipelines, Sky& sky,
                   const wgpu::BindGroupLayout& frame) {
  const wgpu::ShaderModule draw = gpu::create_shader(device, wgsl::sky, "sky");
  wgpu::ColorTargetState colours[2]{};
  colours[0].format = kHdrFormat;
  colours[1].format = kMotionFormat;
  wgpu::FragmentState fragment{};
  fragment.module = draw;
  fragment.entryPoint = "fs_main";
  fragment.targetCount = 2;
  fragment.targets = colours;
  wgpu::DepthStencilState depth{};
  depth.format = kDepthFormat;
  depth.depthWriteEnabled = false;
  depth.depthCompare = wgpu::CompareFunction::Equal;
  wgpu::RenderPipelineDescriptor desc{};
  desc.label = "sky.draw";
  desc.layout = make_pipeline_layout(device, "sky.draw", {frame, sky.star_layout});
  desc.vertex.module = draw;
  desc.vertex.entryPoint = "vs_main";
  desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
  desc.depthStencil = &depth;
  desc.fragment = &fragment;
  sky.p_draw = pipelines.add_render(device, desc);

  // The painted sky in its place, and the same on the square a mirror reads.
  const wgpu::ShaderModule paint = gpu::create_shader(device, wgsl::sky_paint, "sky_paint");
  desc.label = "sky.paint";
  desc.vertex.module = paint;
  fragment.module = paint;
  sky.p_paint = pipelines.add_render(device, desc);
  wgpu::ColorTargetState square{};
  square.format = kHdrFormat;
  fragment.entryPoint = "fs_seen";
  fragment.targetCount = 1;
  fragment.targets = &square;
  desc.label = "sky.paint_seen";
  desc.depthStencil = nullptr;
  sky.p_paint_seen = pipelines.add_render(device, desc);

  // The stars: quads added to the sky, their motion the sky's own under them.
  const wgpu::ShaderModule stars = gpu::create_shader(device, wgsl::stars, "stars");
  wgpu::BlendState add{};
  add.color = {wgpu::BlendOperation::Add, wgpu::BlendFactor::One, wgpu::BlendFactor::One};
  add.alpha = {wgpu::BlendOperation::Add, wgpu::BlendFactor::Zero, wgpu::BlendFactor::One};
  wgpu::ColorTargetState lit[2]{};
  lit[0].format = kHdrFormat;
  lit[0].blend = &add;
  lit[1].format = kMotionFormat;
  lit[1].writeMask = wgpu::ColorWriteMask::None;
  wgpu::FragmentState star_fragment{};
  star_fragment.module = stars;
  star_fragment.entryPoint = "fs_main";
  star_fragment.targetCount = 2;
  star_fragment.targets = lit;
  wgpu::RenderPipelineDescriptor sd{};
  sd.label = "sky.stars";
  sd.layout = make_pipeline_layout(device, "sky.stars", {frame, sky.field_layout});
  sd.vertex.module = stars;
  sd.vertex.entryPoint = "vs_main";
  sd.primitive.topology = wgpu::PrimitiveTopology::TriangleStrip;
  sd.depthStencil = &depth;
  sd.fragment = &star_fragment;
  sky.p_stars = pipelines.add_render(device, sd);

  // The airliners and their trails: premultiplied over the sky, their lights with no cover.
  const wgpu::ShaderModule flights = gpu::create_shader(device, wgsl::aircraft, "aircraft");
  add.color.dstFactor = wgpu::BlendFactor::OneMinusSrcAlpha;
  star_fragment.module = flights;
  sd.label = "sky.flights";
  sd.vertex.module = flights;
  sd.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
  sky.p_flights = pipelines.add_render(device, sd);
}

}  // namespace

wgpu::BindGroupLayout frame_layout(gpu::Device& device, uint32_t reads) {
  return make_layout(
      device, reads == kFrameAll ? "render.frame" : "render.frame.part",
      {Slot::uniform, Slot::sampler, Slot::texture, Slot::texture, Slot::texture, Slot::texture_3d,
       Slot::storage_read, Slot::texture, Slot::texture_3d, Slot::sampler, Slot::storage_shade,
       Slot::texture_3d, Slot::texture, Slot::depth, Slot::compare, Slot::texture,
       Slot::texture_3d},
      wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment | wgpu::ShaderStage::Compute, reads);
}

void create_sky(gpu::Device& device, gpu::PipelineSet& pipelines, Sky& sky,
                const wgpu::Buffer& uniforms, const wgpu::BindGroupLayout& frame) {
  // Each step a zone of its own, so a load's profile says which one a map's load waits on.
  static const uint32_t kTextures = prof::zone_id("sky.textures");
  static const uint32_t kCloudNoise = prof::zone_id("sky.cloud_noise");
  static const uint32_t kTablesShader = prof::zone_id("sky.tables_shader");
  static const uint32_t kTablesPipelines = prof::zone_id("sky.tables_pipelines");
  static const uint32_t kGroups = prof::zone_id("sky.groups");
  static const uint32_t kShafts = prof::zone_id("sky.shafts");
  static const uint32_t kDrawShader = prof::zone_id("sky.draw_shader");
  static const uint32_t kStarsMoon = prof::zone_id("sky.stars_moon");
  prof::ZoneParts zone;
  zone.begin(kTextures);
  const auto f16 = wgpu::TextureFormat::RGBA16Float;
  const TU table = TU::StorageBinding | TU::TextureBinding;
  sky.transmittance =
      make_texture(device, "sky.transmittance", kTransmittanceW, kTransmittanceH, 1, f16, table);
  sky.multiscatter =
      make_texture(device, "sky.multiscatter", kMultiscatterW, kMultiscatterH, 1, f16, table);
  sky.sky_view = make_texture(device, "sky.view", kSkyViewW, kSkyViewH, 1, f16, table);
  sky.moon_view = make_texture(device, "sky.moon_view", kSkyViewW, kSkyViewH, 1, f16, table);
  sky.aerial = make_texture(device, "sky.aerial", kAerialW, kAerialH, kAerialD, f16, table);
  sky.shafts = make_texture(device, "sky.shafts", kShaftW, kShaftH, kShaftD, f16, table);
  sky.blank = make_texture(device, "sky.blank", 1, 1, 1, f16, TU::TextureBinding);
  sky.transmittance_view = sky.transmittance.CreateView();
  sky.multiscatter_view = sky.multiscatter.CreateView();
  sky.sky_view_view = sky.sky_view.CreateView();
  sky.moon_view_view = sky.moon_view.CreateView();
  sky.aerial_view = sky.aerial.CreateView();
  sky.shafts_view = sky.shafts.CreateView();
  sky.blank_view = sky.blank.CreateView();
  // Clear air for group 0's fog volume (render/fog.hpp): no in-scatter, all seen. Nothing reads it
  // while the frame block's fog range is 0; written all the same so a read is never undefined.
  sky.no_fog = make_texture(device, "sky.no_fog", 1, 1, 2, f16, TU::TextureBinding | TU::CopyDst);
  sky.no_fog_view = sky.no_fog.CreateView();
  {
    const uint16_t one = float_to_half(1.0f);
    const uint16_t clear[8] = {0, 0, 0, one, 0, 0, 0, one};
    wgpu::TexelCopyTextureInfo dst{};
    dst.texture = sky.no_fog;
    wgpu::TexelCopyBufferLayout layout{};
    layout.bytesPerRow = 8;
    layout.rowsPerImage = 1;
    const wgpu::Extent3D extent{1, 1, 2};
    device.queue.WriteTexture(&dst, clear, sizeof clear, &layout, &extent);
  }
  sky.light = make_buffer(device, "sky.light", kSkyLightWhole,
                          wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopySrc);
  // Zeroed at creation: no light, no cloud for a mirror.
  sky.no_lights =
      make_buffer(device, "sky.no_lights", kRefsOffset + 16, wgpu::BufferUsage::Storage);
  // Zeroed at creation too: nothing cast (no light reads it while its shadow slot is -1).
  sky.no_lamp_atlas =
      make_texture(device, "sky.no_lamp_atlas", 1, 1, 1, kDepthFormat, TU::TextureBinding);
  sky.no_lamp_atlas_view = sky.no_lamp_atlas.CreateView();
  {
    wgpu::SamplerDescriptor cd{};
    cd.label = "render.lamp_compare";
    cd.magFilter = cd.minFilter = wgpu::FilterMode::Linear;
    cd.addressModeU = cd.addressModeV = wgpu::AddressMode::ClampToEdge;
    // Lit where the receiver is at least as near the lamp as the atlas's caster (reversed z).
    cd.compare = wgpu::CompareFunction::GreaterEqual;
    sky.lamp_compare = device.device.CreateSampler(&cd);
  }

  wgpu::SamplerDescriptor sd{};
  sd.label = "render.linear_clamp";
  sd.addressModeU = sd.addressModeV = sd.addressModeW = wgpu::AddressMode::ClampToEdge;
  sd.magFilter = sd.minFilter = wgpu::FilterMode::Linear;
  sd.mipmapFilter = wgpu::MipmapFilterMode::Linear;
  sky.sampler = device.device.CreateSampler(&sd);
  zone.begin(kCloudNoise);
  sky.cloud = create_cloud_noise(device, !sky.noise_later);
  zone.begin(kGroups);

  const auto cs = wgpu::ShaderStage::Compute;
  sky.in_layout = make_layout(device, "sky.in",
                              {Slot::uniform, Slot::sampler, Slot::texture, Slot::texture}, cs);
  // Group 1's three outputs sit at bindings 0, 1 and 2 (sky_tables.wgsl); a layout holds one,
  // so the unused slots before it are bindings nothing declares.
  auto out_layout = [&](const char* label, uint32_t binding, wgpu::BindGroupLayoutEntry e) {
    e.binding = binding;
    e.visibility = cs;
    wgpu::BindGroupLayoutDescriptor d{};
    d.label = label;
    d.entryCount = 1;
    d.entries = &e;
    return device.device.CreateBindGroupLayout(&d);
  };
  wgpu::BindGroupLayoutEntry e2{}, e3{}, eb{};
  e2.storageTexture = {nullptr, wgpu::StorageTextureAccess::WriteOnly, f16,
                       wgpu::TextureViewDimension::e2D};
  e3.storageTexture = {nullptr, wgpu::StorageTextureAccess::WriteOnly, f16,
                       wgpu::TextureViewDimension::e3D};
  eb.buffer.type = wgpu::BufferBindingType::Storage;
  sky.out_2d = out_layout("sky.out_2d", 0, e2);
  sky.out_3d = out_layout("sky.out_3d", 1, e3);
  sky.out_buffer = out_layout("sky.out_buffer", 2, eb);

  zone.begin(kTablesShader);
  const wgpu::ShaderModule tables = gpu::create_shader(device, wgsl::sky_tables, "sky_tables");
  zone.begin(kTablesPipelines);
  const auto l2 = make_pipeline_layout(device, "sky.tables_2d", {sky.in_layout, sky.out_2d});
  const auto l3 = make_pipeline_layout(device, "sky.tables_3d", {sky.in_layout, sky.out_3d});
  const auto lb = make_pipeline_layout(device, "sky.tables_light", {sky.in_layout, sky.out_buffer});
  sky.p_transmittance =
      add_table(device, pipelines, tables, l2, "transmittance", "sky.transmittance");
  sky.p_multiscatter =
      add_table(device, pipelines, tables, l2, "multiscattering", "sky.multiscatter");
  sky.p_sky_view = add_table(device, pipelines, tables, l2, "sky_view", "sky.view");
  sky.p_aerial = add_table(device, pipelines, tables, l3, "aerial", "sky.aerial");
  sky.p_light = add_table(device, pipelines, tables, lb, "sky_light_main", "sky.light");
  sky.p_moon_view = add_table(device, pipelines, tables, l2, "sky_view_moon", "sky.moon_view");
  sky.p_moon_light = add_table(device, pipelines, tables, lb, "sky_light_moon", "sky.moon_light");

  zone.begin(kGroups);
  auto in = [&](const char* label, const wgpu::TextureView& a, const wgpu::TextureView& b) {
    return make_group(device, label, sky.in_layout, {uniforms, sky.sampler, a, b});
  };
  auto out = [&](const char* label, const wgpu::BindGroupLayout& layout, uint32_t binding,
                 const wgpu::TextureView& v, const wgpu::Buffer& buffer) {
    wgpu::BindGroupEntry e{};
    e.binding = binding;
    e.textureView = v;
    e.buffer = buffer;
    wgpu::BindGroupDescriptor d{};
    d.label = label;
    d.layout = layout;
    d.entryCount = 1;
    d.entries = &e;
    return device.device.CreateBindGroup(&d);
  };
  sky.g_transmittance[0] = in("sky.transmittance.in", sky.blank_view, sky.blank_view);
  sky.g_transmittance[1] =
      out("sky.transmittance.out", sky.out_2d, 0, sky.transmittance_view, nullptr);
  sky.g_multiscatter[0] = in("sky.multiscatter.in", sky.transmittance_view, sky.blank_view);
  sky.g_multiscatter[1] =
      out("sky.multiscatter.out", sky.out_2d, 0, sky.multiscatter_view, nullptr);
  sky.g_sky_view[0] = in("sky.view.in", sky.transmittance_view, sky.multiscatter_view);
  sky.g_sky_view[1] = out("sky.view.out", sky.out_2d, 0, sky.sky_view_view, nullptr);
  sky.g_aerial[0] = in("sky.aerial.in", sky.transmittance_view, sky.multiscatter_view);
  sky.g_aerial[1] = out("sky.aerial.out", sky.out_3d, 1, sky.aerial_view, nullptr);
  // The shafts' group 0: the frame block (0), the cloud's noise (8) and its sampler (9).
  {
    wgpu::BindGroupLayoutEntry e[3]{};
    e[0].binding = 0;
    e[0].buffer.type = wgpu::BufferBindingType::Uniform;
    e[1].binding = 8;
    e[1].texture.sampleType = wgpu::TextureSampleType::Float;
    e[1].texture.viewDimension = wgpu::TextureViewDimension::e3D;
    e[2].binding = 9;
    e[2].sampler.type = wgpu::SamplerBindingType::Filtering;
    for (wgpu::BindGroupLayoutEntry& x : e) x.visibility = cs;
    wgpu::BindGroupLayoutDescriptor d{};
    d.label = "sky.shafts.in";
    d.entryCount = 3;
    d.entries = e;
    sky.shafts_in = device.device.CreateBindGroupLayout(&d);
    wgpu::BindGroupEntry g[3]{};
    g[0].binding = 0;
    g[0].buffer = uniforms;
    g[1].binding = 8;
    g[1].textureView = sky.cloud.view;
    g[2].binding = 9;
    g[2].sampler = sky.cloud.sampler;
    wgpu::BindGroupDescriptor gd{};
    gd.label = "sky.shafts.in";
    gd.layout = sky.shafts_in;
    gd.entryCount = 3;
    gd.entries = g;
    sky.g_shafts[0] = device.device.CreateBindGroup(&gd);
  }
  sky.g_shafts[1] = out("sky.shafts.out", sky.out_3d, 1, sky.shafts_view, nullptr);
  zone.begin(kShafts);
  {
    const wgpu::ShaderModule shafts = gpu::create_shader(device, wgsl::sky_shafts, "sky_shafts");
    wgpu::ConstantEntry slices{};
    slices.key = "kSlices";
    wgpu::ComputePipelineDescriptor desc{};
    desc.layout = make_pipeline_layout(device, "sky.shafts", {sky.shafts_in, sky.out_3d});
    desc.compute.module = shafts;
    desc.compute.entryPoint = "shafts_main";
    desc.compute.constantCount = 1;
    desc.compute.constants = &slices;
    slices.value = kShaftD;
    desc.label = "sky.shafts";
    sky.p_shafts[0] = pipelines.add_compute(device, desc);
    slices.value = kShaftNearD;
    desc.label = "sky.shafts.near";
    sky.p_shafts[1] = pipelines.add_compute(device, desc);
  }
  zone.begin(kGroups);
  sky.g_light[0] = in("sky.light.in", sky.sky_view_view, sky.transmittance_view);
  sky.g_light[1] = out("sky.light.out", sky.out_buffer, 2, nullptr, sky.light);
  sky.g_moon_view[0] = in("sky.moon_view.in", sky.transmittance_view, sky.multiscatter_view);
  sky.g_moon_view[1] = out("sky.moon_view.out", sky.out_2d, 0, sky.moon_view_view, nullptr);
  sky.g_moon_light[0] = in("sky.moon_light.in", sky.moon_view_view, sky.transmittance_view);
  sky.g_moon_light[1] = out("sky.moon_light.out", sky.out_buffer, 2, nullptr, sky.light);

  sky.star_layout = make_layout(device, "sky.stars",
                                {Slot::texture_array, Slot::texture, Slot::texture_array,
                                 Slot::texture_array, Slot::uniform, Slot::texture},
                                wgpu::ShaderStage::Fragment);
  sky.field_layout =
      make_layout(device, "sky.star_field", {Slot::storage_read}, wgpu::ShaderStage::Vertex);
  if (sky.faces_later) {  // the sky pass's maps, group and pipeline left for create_sky_faces
    sky.draw_frame = frame;
    sky.draw_pipelines = &pipelines;
    return;
  }
  zone.begin(kStarsMoon);
  create_sky_faces(device, sky);
  zone.begin(kDrawShader);
  make_sky_draw(device, pipelines, sky, frame);
}

// The sky pass's group 1 with `lit` as the cloud before the sky.
static wgpu::BindGroup star_group_with(gpu::Device& device, const Sky& sky,
                                       const wgpu::TextureView& lit) {
  return make_group(device, "sky.stars", sky.star_layout,
                    {sky_map_view(sky.galaxy, 1), sky.moon.view, sky.moons.albedo_view,
                     sky.moons.colour_view, sky.paint, lit});
}

void create_sky_faces(gpu::Device& device, Sky& sky) {
  if (sky.star_group) return;
  if (sky.draw_pipelines != nullptr) {  // faces_later: the pass's pipeline comes with its maps
    make_sky_draw(device, *sky.draw_pipelines, sky, sky.draw_frame);
    sky.draw_pipelines = nullptr;
    sky.draw_frame = nullptr;
  }
  sky.galaxy =
      upload_sky_map(device, "sky.galaxy", galaxy_prepared(), wgpu::TextureFormat::RGBA8Unorm);
  sky.stars = create_star_buffer(device);
  sky.field_group = make_group(device, "sky.star_field", sky.field_layout, {sky.stars});
  sky.flights = create_flight_buffer(device);
  sky.flight_group = make_group(device, "sky.flights", sky.field_layout, {sky.flights});
  sky.queue = device.queue;
  sky.moon = create_moon_texture(device);
  sky.moons = create_moon_maps(device);
  sky.paint =
      make_buffer(device, "sky.paint", sizeof(float) * 4 * kPaintRows, wgpu::BufferUsage::Uniform);
  sky.paint_seen =
      make_texture(device, "sky.paint_seen", kCloudSeenSide, kCloudSeenSide, 1, kHdrFormat,
                   wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::CopySrc);
  sky.paint_seen_view = sky.paint_seen.CreateView();
  sky.no_cloud = make_texture(device, "sky.no_cloud", 1, 1, 1, wgpu::TextureFormat::RGBA8Unorm,
                              wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst);
  sky.no_cloud_view = sky.no_cloud.CreateView();
  const uint8_t clear[4] = {0, 0, 0, 255};
  wgpu::TexelCopyTextureInfo to{};
  to.texture = sky.no_cloud;
  wgpu::TexelCopyBufferLayout rows{};
  rows.bytesPerRow = 4;
  const wgpu::Extent3D one = {1, 1, 1};
  device.queue.WriteTexture(&to, clear, sizeof clear, &rows, &one);
  sky.star_group = star_group_with(device, sky, sky.no_cloud_view);
}

void set_sky_behind(gpu::Device& device, Sky& sky, const wgpu::TextureView& lit) {
  if (!sky.star_group) return;
  if (sky.behind_view.Get() != lit.Get()) {
    sky.behind_view = lit;
    sky.behind_group = star_group_with(device, sky, lit);
  }
  sky.behind = true;
}

FrameGroup frame_group(gpu::Device& device, const wgpu::BindGroupLayout& layout,
                       const wgpu::Buffer& uniforms, const Sky& sky, const wgpu::Buffer& lights,
                       const wgpu::TextureView& fog, const wgpu::TextureView& ao,
                       const wgpu::TextureView& lamp_atlas, const wgpu::TextureView& mirror) {
  const auto group = [&](const wgpu::BindGroupLayout& l, uint32_t reads) {
    return make_group(
        device, "render.frame", l,
        {uniforms, sky.sampler, sky.transmittance_view, sky.multiscatter_view, sky.sky_view_view,
         sky.aerial_view, sky.light, sky.moon_view_view, sky.cloud.view, sky.cloud.sampler,
         lights ? lights : sky.no_lights, fog ? fog : sky.no_fog_view, ao ? ao : sky.blank_view,
         lamp_atlas ? lamp_atlas : sky.no_lamp_atlas_view, sky.lamp_compare,
         mirror ? mirror : sky.blank_view, sky.shafts_view},
        reads);
  };
  FrameGroup g;
  g.all = group(layout, kFrameAll);
  g.block = group(frame_layout(device, kFrameBlock), kFrameBlock);
  g.surface = group(frame_layout(device, kFrameSurface), kFrameSurface);
  g.water = group(frame_layout(device, kFrameWater), kFrameWater);
  g.ground = group(frame_layout(device, kFrameGround), kFrameGround);
  g.fog = group(frame_layout(device, kFrameFog), kFrameFog);
  return g;
}

// What the aerial volume reads from the frame (sky_tables.wgsl's `aerial`): the view's rays (the
// turn, the lens and its shift, never the eye's place across the ground), the eye's height in the
// air, the sun and the moon whose light the haze scatters, and which of them it is. TAA's jitter is
// left out: a 32 x 32 volume does not see a sub-pixel move.
static void aerial_key(const FrameView& view, double key[13]) {
  double sun[3], moon[3];
  real_sun_direction(view, sun);
  look_dir(view.night.moon_azimuth, view.night.moon_elevation, moon);
  const double k[13] = {view.heading,
                        view.pitch,
                        view.roll,
                        view.fov_y,
                        view.shift_y,
                        view.eye[1] + view.altitude_m,
                        sun[0],
                        sun[1],
                        sun[2],
                        moon[0],
                        moon[1],
                        moon[2],
                        view.night.moon_haze ? 1.0 : 0.0};
  std::memcpy(key, k, sizeof(k));
}

// Whether the shafts' pass would write anything but 1 (sky_shafts.wgsl's `lit`, the same test
// frame.wgsl's `shafts` makes before it reads the volume): a cloud layer, the key sun over
// 0.02 and the deck not a lid. The bounds lean toward building, so a float's rounding never skips
// a frame the shader would light.
static bool shafts_lit(const FrameView& view) {
  if (view.clouds.count <= 0 || view.style.paint.on > 0) return false;
  double sun[3];
  sun_direction(view, sun);
  return sun[1] >= 0.0199 && view.weather.cover <= 0.9901;
}

// The painted sky's block for this frame, and whether its square for mirrors is due.
static void prepare_paint(Sky& sky, const FrameView& view) {
  const bool painted = view.style.paint.on > 0 && sky.star_group;
  if (painted) {
    float rows[kPaintRows][4];
    paint_rows(view.style.paint, view.time_s, view.toe, rows, view.eye);
    sky.queue.WriteBuffer(sky.paint, 0, rows, sizeof rows);
    sky.mirror_paint = !sky.painted || ++sky.paint_age >= kPaintSeenFrames;
    if (sky.mirror_paint) sky.paint_age = 0;
  } else {
    sky.mirror_paint = false;
  }
  if (painted != sky.painted) {
    const float side[4] = {painted ? static_cast<float>(kCloudSeenSide) : 0.0f, 0, 0, 0};
    sky.queue.WriteBuffer(sky.light, kSkyLightBytes, side, sizeof side);
  }
  sky.painted = painted;
}

void prepare_sky(Sky& sky, const FrameView& view) {
  const bool painted = view.style.paint.on > 0;
  sky.behind = false;
  fill_cloud_noise(sky.cloud, view.clouds.count > 0 || painted);
  prepare_paint(sky, view);
  double sun[3];
  real_sun_direction(view, sun);
  // A new air rebuilds every table, the moon's too.
  const bool new_air = !same_air(view.style, sky.built_air);
  if (new_air) {
    sky.built_air = view.style;
    sky.moon_built = false;
  }
  // What a dropped frame asked for and no pass made (its commands were never encoded) stays asked.
  const bool tables = !sky.built || new_air;
  sky.build_tables = tables || sky.build_tables;
  const double turn =
      sun[0] * sky.built_sun[0] + sun[1] * sky.built_sun[1] + sun[2] * sky.built_sun[2];
  const double eye_m = view.altitude_m + view.eye[1];  // the eye's height in the air
  const bool sky_view =
      tables || turn < kSunTurnCos || std::fabs(eye_m - sky.built_eye_m) > kEyeMove;
  if (sky_view) {
    for (int i = 0; i < 3; ++i) sky.built_sun[i] = sun[i];
    sky.built_eye_m = eye_m;
  }
  sky.build_view = sky_view || sky.build_view;
  // The moon's sky, only while its light is set (at night); its face asked for when a web build
  // has not fetched it yet, and uploaded when it came.
  if (view.night.moon_illuminance > 0) want_moon_face();
  if (sky.moon.texture && sky.moon.generation != moon_face_generation())
    upload_moon_texture(sky.moon);
  if (view.night.moon_illuminance > 0) {
    double moon[3];
    look_dir(view.night.moon_azimuth, view.night.moon_elevation, moon);
    const double moon_turn =
        moon[0] * sky.built_moon[0] + moon[1] * sky.built_moon[1] + moon[2] * sky.built_moon[2];
    if (!sky.moon_built || moon_turn < kSunTurnCos ||
        std::fabs(eye_m - sky.built_moon_eye_m) > kEyeMove) {
      for (int i = 0; i < 3; ++i) sky.built_moon[i] = moon[i];
      sky.built_moon_eye_m = eye_m;
      sky.moon_built = true;
      sky.build_moon = true;
    }
  }
  double key[13];
  aerial_key(view, key);
  bool moved = false;
  for (int i = 0; i < 13; ++i) moved = moved || key[i] != sky.built_aerial[i];
  sky.build_aerial = sky.build_aerial || sky.build_tables || sky.build_view || sky.build_moon ||
                     ++sky.aerial_age >= kAerialKeepFrames || moved;
  if (sky.build_aerial) {
    std::memcpy(sky.built_aerial, key, sizeof(key));
    sky.aerial_age = 0;
  }
  sky.build_shafts = shafts_lit(view);
  sky.near_shafts = view.air_reach_m > 0 && view.air_reach_m <= kShaftNearM;
  sky.draw_flights = sky.flights && !painted && view.weather.cover < 1
                         ? write_flights(sky.queue, sky.flights, view)
                         : 0;
  // None under a whole deck, nor by day but in a style's sky that shows them.
  sky.draw_stars =
      !painted && (view.night.dark_sky > 0 || view.style.stars > 0) && view.weather.cover < 1;
  sky.built = true;
}

void encode_sky_tables(Sky& sky, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                       wgpu::CommandEncoder& encoder) {
  // Nothing to make: no pass at all (an empty pass still costs its begin, end and timestamps).
  if (!sky.build_tables && !sky.build_view && !sky.build_moon && !sky.build_aerial &&
      !sky.build_shafts) {
    return;
  }
  // Three passes, so gpustats names what a frame remakes: the tables that follow the air, the
  // sun and the moon ("sky.tables", rare), the aerial volume ("sky.aerial", whenever the view
  // turns) and the shafts ("sky.shafts", every frame under a lit cloud deck). Each is left out
  // when it has nothing to make.
  wgpu::ComputePassEncoder pass;
  PassStat* stat = nullptr;
  auto open = [&](const char* name) {
    if (pass) pass.End();
    pass = rec.compute(encoder, name);
    stat = &rec.current();
  };
  auto run = [&](uint32_t pipeline, const wgpu::BindGroup* g, uint32_t x, uint32_t y) {
    pass.SetPipeline(pipelines.compute(pipeline));
    pass.SetBindGroup(0, g[0]);
    pass.SetBindGroup(1, g[1]);
    pass.DispatchWorkgroups(x, y);
    ++stat->dispatches;
  };
  if (sky.build_tables || sky.build_view || sky.build_moon) open("sky.tables");
  if (sky.build_tables) {
    run(sky.p_transmittance, sky.g_transmittance, groups(kTransmittanceW, 8),
        groups(kTransmittanceH, 8));
    run(sky.p_multiscatter, sky.g_multiscatter, groups(kMultiscatterW, 8),
        groups(kMultiscatterH, 8));
  }
  if (sky.build_view) {
    run(sky.p_sky_view, sky.g_sky_view, groups(kSkyViewW, 8), groups(kSkyViewH, 8));
    run(sky.p_light, sky.g_light, 1, 1);
  }
  if (sky.build_moon) {
    run(sky.p_moon_view, sky.g_moon_view, groups(kSkyViewW, 8), groups(kSkyViewH, 8));
    run(sky.p_moon_light, sky.g_moon_light, 1, 1);
  }
  // A column of the volume a workgroup (its slices scanned together, sky_tables.wgsl).
  if (sky.build_aerial) {
    open("sky.aerial");
    run(sky.p_aerial, sky.g_aerial, kAerialW, kAerialH);
  }
  if (sky.build_shafts) {
    open("sky.shafts");
    run(sky.p_shafts[sky.near_shafts], sky.g_shafts, groups(kShaftW, 8), groups(kShaftH, 8));
  }
  pass.End();
  sky.build_tables = false;
  sky.build_view = false;
  sky.build_moon = false;
  sky.build_aerial = false;
  sky.build_shafts = false;
}

// The painted sky on the square water mirrors, kept past the end of the sky's light
// (render/wgsl/clouded_sky.wgsl).
static void encode_paint_seen(const Sky& sky, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                              wgpu::CommandEncoder& encoder, const wgpu::BindGroup& frame) {
  wgpu::RenderPassColorAttachment square{};
  square.view = sky.paint_seen_view;
  square.loadOp = wgpu::LoadOp::Clear;
  square.storeOp = wgpu::StoreOp::Store;
  wgpu::RenderPassDescriptor desc{};
  desc.colorAttachmentCount = 1;
  desc.colorAttachments = &square;
  wgpu::RenderPassEncoder pass = rec.render(encoder, desc, "sky.paint_seen");
  pass.SetPipeline(pipelines.render(sky.p_paint_seen));
  pass.SetBindGroup(0, frame);
  pass.SetBindGroup(1, sky.star_group);
  pass.Draw(3);
  ++rec.current().draws;
  pass.End();
  wgpu::TexelCopyTextureInfo from{};
  from.texture = sky.paint_seen;
  wgpu::TexelCopyBufferInfo to{};
  to.buffer = sky.light;
  to.layout.offset = kCloudSeenAt;
  to.layout.bytesPerRow = kCloudSeenSide * 8;
  to.layout.rowsPerImage = kCloudSeenSide;
  const wgpu::Extent3D extent{kCloudSeenSide, kCloudSeenSide, 1};
  encoder.CopyTextureToBuffer(&from, &to, &extent);
}

void encode_sky(const Sky& sky, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                wgpu::CommandEncoder& encoder, const FrameTargets& targets,
                const wgpu::BindGroup& frame) {
  if (!sky.star_group) return;
  if (sky.mirror_paint) encode_paint_seen(sky, pipelines, rec, encoder, frame);
  wgpu::RenderPassColorAttachment colours[2]{};
  colours[0].view = targets.hdr_view;
  colours[1].view = targets.motion_view;
  for (auto& c : colours) {
    c.loadOp = wgpu::LoadOp::Load;
    c.storeOp = wgpu::StoreOp::Store;
  }
  motion_ops(colours[1], targets);
  wgpu::RenderPassDepthStencilAttachment depth{};
  depth.view = targets.depth_view;
  depth.depthReadOnly = true;
  wgpu::RenderPassDescriptor desc{};
  desc.colorAttachmentCount = 2;
  desc.colorAttachments = colours;
  desc.depthStencilAttachment = &depth;
  wgpu::RenderPassEncoder pass = rec.render(encoder, desc, "sky");
  pass.SetPipeline(pipelines.render(sky.painted ? sky.p_paint : sky.p_draw));
  pass.SetBindGroup(0, frame);
  pass.SetBindGroup(1, sky.behind ? sky.behind_group : sky.star_group);
  pass.Draw(3);
  ++rec.current().draws;
  if (sky.draw_stars) {
    pass.SetPipeline(pipelines.render(sky.p_stars));
    pass.SetBindGroup(1, sky.field_group);
    pass.Draw(4, static_cast<uint32_t>(star_field().size() / 4));
    ++rec.current().draws;
  }
  if (sky.draw_flights > 0) {
    pass.SetPipeline(pipelines.render(sky.p_flights));
    pass.SetBindGroup(1, sky.flight_group);
    pass.Draw(kFlightVertices, static_cast<uint32_t>(sky.draw_flights));
    ++rec.current().draws;
  }
  pass.End();
}

SkyLightReading read_sky_light(gpu::Device& device, const Sky& sky) {
  wgpu::BufferDescriptor bd{};
  bd.label = "sky.light.readback";
  bd.size = kSkyLightBytes;
  bd.usage = wgpu::BufferUsage::MapRead | wgpu::BufferUsage::CopyDst;
  wgpu::Buffer rb = device.device.CreateBuffer(&bd);
  wgpu::CommandEncoder encoder = device.device.CreateCommandEncoder();
  encoder.CopyBufferToBuffer(sky.light, 0, rb, 0, kSkyLightBytes);
  wgpu::CommandBuffer commands = encoder.Finish();
  device.queue.Submit(1, &commands);
  gpu::wait(device,
            rb.MapAsync(wgpu::MapMode::Read, 0, kSkyLightBytes, wgpu::CallbackMode::WaitAnyOnly,
                        [](wgpu::MapAsyncStatus, wgpu::StringView) {}));
  SkyLightReading out{};
  if (const void* p = rb.GetConstMappedRange(0, kSkyLightBytes)) {
    float f[20];
    std::memcpy(f, p, sizeof f);
    for (int i = 0; i < 3; ++i) {
      out.irradiance_up[i] = f[i];
      out.sun_at_eye[i] = f[4 + i];
      out.moon_up[i] = f[8 + i];
      out.moon_at_eye[i] = f[12 + i];
    }
    for (int i = 0; i < 4; ++i) out.eye[i] = f[16 + i];
  }
  rb.Unmap();
  return out;
}

}  // namespace ge::render
