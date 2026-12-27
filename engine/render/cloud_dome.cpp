// The cloud's keys planned and marched a band a frame, and the domes laid over the picture: the
// passes of render/clouds.hpp.
//
// ge:summary The cloud's domes: keys planned, marched a band of rows a frame, and drawn
// ge:keywords render clouds cloud-dome key-frames encode_clouds create_clouds bind_cloud_targets
// ge:keywords encode_clouds_ahead sky-out-of-view spread-over-frames reprojection cloud-shapes
// ge:keywords column-map plan_domes dome-size
// ge:skill render
// ge:test tests/render_clouds_test.cpp
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string_view>

#include "core/libm/libm.hpp"
#include "render/cloud_dome.wgsl.hpp"
#include "render/cloud_map.wgsl.hpp"
#include "render/cloud_shapes.wgsl.hpp"
#include "render/clouds.hpp"
#include "render/clouds.wgsl.hpp"
#include "render/sky.hpp"

namespace ge::render {

namespace {

// cloud_shape.wgsl's `MarchLayer`.
struct MarchBlock {
  float eye[4];
  float light[4];
  float carry[4];
  uint32_t tile[4];
  float rows[kCloudRows][4];
};

// clouds.wgsl's `Domes`.
struct DrawBlock {
  float info[4];
  float order[4];
  struct Layer {
    float older[4], newer[4], mix[4], carry[4];
  } layers[kCloudLayers];
  MarchBlock inside;
};

constexpr int kShapeSize = 128;  // cloud_shapes.wgsl's
constexpr int kShapeMips = 8;    // 128 down to 1
constexpr uint32_t kMapSize = 768;
// The shapes' tile over a layer's cell: four of the biggest lumps across it.
constexpr double kShapeCells = 1.7;
// A key's jump the last one can't be carried over: the wind's carry, the eye's step, a layer's
// base (m).
constexpr double kDriftJump = 3000, kEyeJump = 600, kBaseJump = 40;

// Where a layer's wind blows and what its shapes' tile spans (m), across it and along it.
struct Wind {
  double across[2], along[2];
};
Wind wind_of(const CloudLayer& l) {
  const double c = core::libm::cos(l.heading), s = core::libm::sin(l.heading);
  return {{c, -s}, {s, c}};
}

// The layer's numbers of the key `k`, as the shader reads them.
MarchBlock block_of(const CloudKey& k, int index, uint32_t size) {
  const CloudLayer& l = k.clouds.layers[index];
  MarchBlock b{};
  float info[4];
  float rows[kCloudLayers * kCloudRows][4];
  cloud_rows(k.clouds, info, rows);
  for (size_t r = 0; r < size_t{kCloudRows}; ++r)
    for (size_t c = 0; c < 4; ++c) b.rows[r][c] = rows[size_t(index) * kCloudRows + r][c];
  for (size_t c = 0; c < 3; ++c) {
    b.eye[c] = static_cast<float>(k.eye[c]);
    b.light[c] = static_cast<float>(k.light[c]);
  }
  b.eye[3] = static_cast<float>(index);
  b.light[3] = static_cast<float>(size);
  const double tile = kShapeCells * std::max(l.cell_m, 1.0);
  const Wind w = wind_of(l);
  const double across = k.eye[0] * w.across[0] + k.eye[2] * w.across[1];
  const double along = k.eye[0] * w.along[0] + k.eye[2] * w.along[1];
  // Kept under 4096 tiles, where a float still holds a tenth of a texel.
  const auto held = [](double tiles) { return std::remainder(tiles, 4096.0); };
  b.carry[0] = static_cast<float>(held(across / tile));
  b.carry[1] = static_cast<float>(held(l.evolve * 0.6));
  b.carry[2] = static_cast<float>(1.0 / tile);
  b.carry[3] = static_cast<float>(held((along - l.drift_m) / std::max(l.stretch, 1e-3) / tile));
  return b;
}

// What a layer drawn from key `k` moves by to stand where it is now: the eye's step since, less
// the wind's carry.
void shift_of(const CloudKey& k, int index, const CloudKey& now, float out[4]) {
  const CloudLayer& was = k.clouds.layers[index];
  const CloudLayer& is = now.clouds.layers[index];
  const Wind w = wind_of(is);
  const double carried = is.drift_m - was.drift_m;
  out[0] = static_cast<float>(now.eye[0] - k.eye[0] - w.along[0] * carried);
  out[1] = static_cast<float>(now.eye[1] - k.eye[1]);
  out[2] = static_cast<float>(now.eye[2] - k.eye[2] - w.along[1] * carried);
}

CloudKey key_of(const FrameView& view, const FrameUniforms& block) {
  CloudKey k;
  k.time_s = view.time_s;
  k.clouds = view.clouds;
  for (size_t i = 0; i < 3; ++i) k.eye[i] = view.eye[i];
  // The sun lights the highest ice until it is four degrees and a half down; then the moon.
  const float* sun = block.night_sun;
  k.moon = sun[1] < -0.078f && block.moon[3] > 0;
  const float* to = k.moon ? block.moon : sun;
  for (size_t i = 0; i < 3; ++i) k.light[i] = to[i];
  k.set = true;
  return k;
}

// Whether `now` is another sky than `k`'s, or stands too far from it to be carried there.
bool another_sky(const CloudKey& k, const CloudKey& now) {
  if (!k.set || k.clouds.count != now.clouds.count) return true;
  double step = 0;
  for (size_t i = 0; i < 3; ++i) step = std::max(step, std::abs(k.eye[i] - now.eye[i]));
  if (step > kEyeJump) return true;
  for (int i = 0; i < std::clamp(now.clouds.count, 0, kCloudLayers); ++i) {
    const CloudLayer &a = k.clouds.layers[i], &b = now.clouds.layers[i];
    if (std::abs(a.base_m - b.base_m) > kBaseJump || std::abs(a.top_m - b.top_m) > 4 * kBaseJump)
      return true;
    if (std::abs(a.drift_m - b.drift_m) > kDriftJump) return true;
    if (std::abs(a.cell_m / std::max(b.cell_m, 1.0) - 1) > 0.02) return true;
    if (std::abs(a.heading - b.heading) > 0.02 || std::abs(a.cover - b.cover) > 0.15) return true;
    if (a.dome != b.dome || a.fibre != b.fibre) return true;
    // Over it or under it.
    if ((k.eye[1] > a.top_m) != (now.eye[1] > b.top_m)) return true;
  }
  return false;
}

// Whether `k`, kept through a gap in which no cloud was drawn, is too old to be shown again: the
// clock, or the light, is past what a fade to the next key hides.
bool spent(const CloudKey& k, const CloudKey& now, double lasts) {
  constexpr double kLightTurnCos = 0.9994;  // two degrees
  const double turn =
      k.light[0] * now.light[0] + k.light[1] * now.light[1] + k.light[2] * now.light[2];
  return another_sky(k, now) || now.time_s < k.time_s || now.time_s - k.time_s > lasts ||
         k.moon != now.moon || turn < kLightTurnCos;
}

wgpu::Buffer uniform_of(gpu::Device& d, std::string_view label, uint64_t size) {
  return make_buffer(d, label, size, wgpu::BufferUsage::Uniform);
}

uint32_t add_compute(gpu::Device& device, gpu::PipelineSet& pipelines, std::string_view source,
                     std::string_view label, const char* entry,
                     std::initializer_list<wgpu::BindGroupLayout> groups) {
  wgpu::ComputePipelineDescriptor desc{};
  desc.label = label;
  desc.layout = make_pipeline_layout(device, label, groups);
  desc.compute.module = gpu::create_shader(device, source, label);
  desc.compute.entryPoint = entry;
  return pipelines.add_compute(device, desc);
}

wgpu::TextureView view_of(const wgpu::Texture& t, wgpu::TextureViewDimension dim, uint32_t mip = 0,
                          uint32_t mips = 1, uint32_t layers = 1) {
  wgpu::TextureViewDescriptor vd{};
  vd.dimension = dim;
  vd.baseMipLevel = mip;
  vd.mipLevelCount = mips;
  vd.arrayLayerCount = layers;
  return t.CreateView(&vd);
}

wgpu::Texture make_layers(gpu::Device& d, std::string_view label, uint32_t size, uint32_t layers) {
  wgpu::TextureDescriptor td{};
  td.label = label;
  td.size = {size, size, layers};
  td.format = wgpu::TextureFormat::RGBA16Float;
  td.usage = wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::StorageBinding;
  return d.device.CreateTexture(&td);
}

// The textures the cloud needs, made the first time a frame has some: the shapes' volume, the
// columns' maps, and the domes at `size` texels a side for `layers` layers.
void make_domes(CloudPass& c, uint32_t size, uint32_t layers) {
  gpu::Device& d = *c.device;
  const auto array = wgpu::TextureViewDimension::e2DArray;
  if (!c.shapes) {
    c.shapes = make_texture(
        d, "clouds.shapes", kShapeSize, kShapeSize, kShapeSize, wgpu::TextureFormat::RGBA8Unorm,
        wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::StorageBinding, kShapeMips);
    c.shapes_view = view_of(c.shapes, wgpu::TextureViewDimension::e3D, 0, kShapeMips);
  }
  if (c.layers == layers && c.size == size && c.domes) return;
  const uint32_t slices = std::max(layers, 1u);
  c.size = size;
  c.layers = layers;
  c.domes = make_layers(d, "clouds.domes", size, slices * kCloudKeys);
  c.columns = make_layers(d, "clouds.columns", kMapSize, slices);
  c.domes_view = view_of(c.domes, array, 0, 1, slices * kCloudKeys);
  c.columns_view = view_of(c.columns, array, 0, 1, slices);
  for (uint32_t i = 0; i < slices; ++i) {
    if (!c.march_block[i]) c.march_block[i] = uniform_of(d, "clouds.layer", sizeof(MarchBlock));
    c.map_group[i] = make_group(d, "clouds.map", c.map_layout, {c.march_block[i], c.columns_view});
    c.march_group[i] = make_group(d, "clouds.march", c.march_layout,
                                  {c.march_block[i], c.domes_view, c.shapes_view, c.columns_view});
  }
  c.keys = {};
  c.draw_group = nullptr;
}

// The shapes' volume and its mips, once.
void bake_shapes(CloudPass& c, const gpu::PipelineSet& pipelines, wgpu::ComputePassEncoder& pass) {
  gpu::Device& d = *c.device;
  const auto e3 = wgpu::TextureViewDimension::e3D;
  for (uint32_t m = 0; m < uint32_t{kShapeMips}; ++m) {
    const wgpu::TextureView out = view_of(c.shapes, e3, m);
    const uint32_t n = std::max(1u, (uint32_t{kShapeSize} >> m) / 4);
    if (m == 0) {
      pass.SetPipeline(pipelines.compute(c.p_shapes));
      pass.SetBindGroup(0, make_group(d, "clouds.shapes", c.shapes_layout, {out}, 0b01u));
    } else {
      pass.SetPipeline(pipelines.compute(c.p_shapes_mip));
      pass.SetBindGroup(0, make_group(d, "clouds.shapes_mip", c.shapes_mip_layout,
                                      {out, view_of(c.shapes, e3, m - 1)}));
    }
    pass.DispatchWorkgroups(n, n, n);
  }
  c.shapes_made = true;
}

// A key begun: every layer's block written and its columns mapped.
void begin_key(CloudPass& c, const gpu::PipelineSet& pipelines, wgpu::ComputePassEncoder& pass,
               const CloudKey& now) {
  c.keys.making = now;
  c.keys.made = 0;
  c.keys.slot = (c.keys.newer_slot + 1) % kCloudKeys;
  if (c.keys.slot == c.keys.older_slot) c.keys.slot = (c.keys.slot + 1) % kCloudKeys;
  pass.SetPipeline(pipelines.compute(c.p_map));
  for (uint32_t i = 0; i < c.layers; ++i) {
    const MarchBlock b = block_of(now, static_cast<int>(i), c.size);
    c.device->queue.WriteBuffer(c.march_block[i], 0, &b, sizeof b);
    pass.SetBindGroup(1, c.map_group[i]);
    pass.DispatchWorkgroups(kMapSize / 8, kMapSize / 8);
  }
}

// `groups` more groups of rows of every layer of the key being made.
void march_key(CloudPass& c, const gpu::PipelineSet& pipelines, wgpu::ComputePassEncoder& pass,
               uint32_t groups) {
  const uint32_t rows = c.size / 8;
  const uint32_t n = std::min(groups, rows - c.keys.made);
  if (n == 0) return;
  // A step coprime with a power of two, a golden share of the rows: each frame's groups of rows
  // stand spread over the dome.
  const uint32_t step = (rows * 618 / 1000) | 1u;
  pass.SetPipeline(pipelines.compute(c.p_march));
  for (uint32_t i = 0; i < c.layers; ++i) {
    const uint32_t tile[4] = {static_cast<uint32_t>(c.keys.slot) * c.layers + i, c.keys.made, rows,
                              step};
    c.device->queue.WriteBuffer(c.march_block[i], offsetof(MarchBlock, tile), tile, sizeof tile);
    pass.SetBindGroup(1, c.march_group[i]);
    pass.DispatchWorkgroups(rows, n);
  }
  c.keys.made += n;
}

// The key being made stands: the newer becomes the older, and it the newer.
void end_key(CloudPass& c, double time_s, bool alone) {
  CloudKeys& k = c.keys;
  if (alone) {
    k.older = k.newer = k.making;
    k.older_slot = k.newer_slot = k.slot;
  } else {
    k.older = k.newer;
    k.older_slot = k.newer_slot;
    k.newer = k.making;
    k.newer_slot = k.slot;
  }
  k.shown_s = time_s;
  k.making = {};
  k.made = 0;
}

// One full-screen triangle into `target`.
void draw_over(FrameRecorder& rec, wgpu::CommandEncoder& encoder, std::string_view name,
               const wgpu::TextureView& target, wgpu::LoadOp load,
               const wgpu::RenderPipeline& pipeline, const wgpu::BindGroup& frame,
               const wgpu::BindGroup& group) {
  wgpu::RenderPassColorAttachment colour{};
  colour.view = target;
  colour.loadOp = load;
  colour.storeOp = wgpu::StoreOp::Store;
  wgpu::RenderPassDescriptor desc{};
  desc.colorAttachmentCount = 1;
  desc.colorAttachments = &colour;
  wgpu::RenderPassEncoder pass = rec.render(encoder, desc, name);
  pass.SetPipeline(pipeline);
  pass.SetBindGroup(0, frame);
  pass.SetBindGroup(1, group);
  pass.Draw(3);
  ++rec.current().draws;
  pass.End();
}

}  // namespace

uint32_t dome_size(uint32_t height, double steps) {
  const double want = 1.15 * height * std::clamp(steps, 0.25, 1.0);
  // A multiple of 128: the rows' groups are then a multiple of 16, coprime with an odd step.
  uint32_t n = 256;
  while (n < 1536 && n < want) n *= 2;
  return std::min(n, 1536u);
}

void create_clouds(gpu::Device& device, gpu::PipelineSet& pipelines, CloudPass& c,
                   const wgpu::BindGroupLayout& frame) {
  const auto cs = wgpu::ShaderStage::Compute;
  const auto fs = wgpu::ShaderStage::Fragment;
  c.device = &device;
  c.shapes_layout = make_layout(device, "clouds.shapes", {Slot::store_3d_8}, cs);
  c.shapes_mip_layout =
      make_layout(device, "clouds.shapes_mip", {Slot::store_3d_8, Slot::texture_3d}, cs);
  c.map_layout = make_layout(device, "clouds.map", {Slot::uniform, Slot::store_layers}, cs);
  c.march_layout =
      make_layout(device, "clouds.march",
                  {Slot::uniform, Slot::store_layers, Slot::texture_3d, Slot::texture_array}, cs);
  const auto reads = {Slot::uniform,       Slot::depth,         Slot::texture_3d,
                      Slot::texture_array, Slot::texture_array, Slot::texture};
  c.lit_layout = make_layout(device, "clouds.lit", reads, fs, 0b011111u);
  c.draw_layout = make_layout(device, "clouds.draw", reads, fs);
  c.p_shapes = add_compute(device, pipelines, wgsl::cloud_shapes, "clouds.shapes", "shapes_main",
                           {c.shapes_layout});
  c.p_shapes_mip = add_compute(device, pipelines, wgsl::cloud_shapes, "clouds.shapes_mip",
                               "shapes_mip", {c.shapes_mip_layout});
  c.p_map = add_compute(device, pipelines, wgsl::cloud_map, "clouds.map", "map_main",
                        {frame, c.map_layout});
  c.p_march = add_compute(device, pipelines, wgsl::cloud_dome, "clouds.march", "dome_main",
                          {frame, c.march_layout});
  c.draw_block = uniform_of(device, "clouds.draw", sizeof(DrawBlock));

  const wgpu::ShaderModule draw = gpu::create_shader(device, wgsl::clouds, "clouds");
  // Premultiplied over what is there: the cloud's light added, the rest kept by its transmittance.
  wgpu::BlendState blend{};
  blend.color = {wgpu::BlendOperation::Add, wgpu::BlendFactor::One,
                 wgpu::BlendFactor::OneMinusSrcAlpha};
  blend.alpha = blend.color;
  wgpu::ColorTargetState colour{};
  colour.format = kHdrFormat;
  colour.blend = &blend;
  wgpu::FragmentState fragment{};
  fragment.module = draw;
  fragment.targetCount = 1;
  fragment.targets = &colour;
  wgpu::RenderPipelineDescriptor desc{};
  desc.layout = make_pipeline_layout(device, "clouds.draw", {frame, c.draw_layout});
  desc.vertex.module = draw;
  desc.vertex.entryPoint = "vs_main";
  desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
  desc.fragment = &fragment;
  desc.label = "clouds.draw";
  fragment.entryPoint = "fs_main";
  c.p_draw = pipelines.add_render(device, desc);
  desc.label = "clouds.inside";
  fragment.entryPoint = "fs_inside";
  c.p_inside = pipelines.add_render(device, desc);
  desc.label = "clouds.lit";
  desc.layout = make_pipeline_layout(device, "clouds.lit", {frame, c.lit_layout});
  fragment.entryPoint = "fs_lit";
  colour.blend = nullptr;
  c.p_lit = pipelines.add_render(device, desc);
  desc.label = "clouds.seen";
  fragment.entryPoint = "fs_seen";
  c.p_seen = pipelines.add_render(device, desc);
}

void bind_cloud_targets(gpu::Device& device, CloudPass& c, const FrameTargets& targets) {
  c.depth = targets.depth_view;
  c.lit = make_texture(device, "clouds.lit", (targets.width + 1) / 2, (targets.height + 1) / 2, 1,
                       kHdrFormat,
                       wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding);
  c.lit_view = c.lit.CreateView();
  c.height = targets.height;
  c.draw_group = nullptr;
}

// The layers drawn: none under a painted sky, whose cloud is its own (render/sky_paint.hpp).
static int layers_of(const FrameView& view) {
  return view.style.paint.on > 0 ? 0 : std::clamp(view.clouds.count, 0, kCloudLayers);
}

// The march and the light of `count` layers, over 0: all but laying them over the frame.
static void encode_lit(CloudPass& c, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                       wgpu::CommandEncoder& encoder, const wgpu::BindGroup& frame,
                       const FrameView& view, const FrameUniforms& block, int count) {
  make_domes(c, dome_size(c.height, view.clouds.steps), static_cast<uint32_t>(count));

  const CloudKey now = key_of(view, block);
  CloudKeys& k = c.keys;
  const double gap = std::max(now.time_s - k.last_s, 0.0);
  const double dt = std::min(gap, kFrameMost);
  const uint32_t rows = c.size / 8;
  // Another sky, or a gap the last key does not serve after: the whole of it now.
  const bool whole = another_sky(k.newer, now) || now.time_s < k.newer.time_s ||
                     (gap >= kKeySeconds && spent(k.newer, now, kKeyLasts));
  k.last_s = now.time_s;
  k.owed = whole ? 0 : std::min(k.owed + dt / kKeySeconds * rows, static_cast<double>(rows));
  const auto due = static_cast<uint32_t>(k.owed);
  if (!whole && due == 0 && c.shapes_made) {
    rec.idle(encoder, "clouds.march");
  } else {
    wgpu::ComputePassEncoder pass = rec.compute(encoder, "clouds.march");
    if (!c.shapes_made) bake_shapes(c, pipelines, pass);
    pass.SetBindGroup(0, frame);
    if (whole) {
      begin_key(c, pipelines, pass, now);
      march_key(c, pipelines, pass, rows);
      end_key(c, now.time_s, true);
    } else {
      if (!k.making.set || another_sky(k.making, now) || now.time_s - k.making.time_s > kKeyLasts) {
        begin_key(c, pipelines, pass, now);
      }
      march_key(c, pipelines, pass, due);
      k.owed -= due;
      if (k.made >= rows) end_key(c, now.time_s, false);
    }
    ++rec.current().dispatches;
    pass.End();
  }

  // What the picture reads: each layer's two keys, moved to now.
  DrawBlock b{};
  b.info[0] = static_cast<float>(count);
  b.info[1] = static_cast<float>(c.size);
  b.info[2] = -1;
  const double between = std::clamp((now.time_s - k.shown_s) / kKeySeconds, 0.0, 1.0);
  std::array<std::pair<double, int>, kCloudLayers> near;
  near.fill({std::numeric_limits<double>::infinity(), 0});  // a layer there is not, sorted last
  int inside = -1;
  for (int i = 0; i < count; ++i) {
    const CloudLayer& l = view.clouds.layers[i];
    DrawBlock::Layer& d = b.layers[i];
    shift_of(k.older, i, now, d.older);
    shift_of(k.newer, i, now, d.newer);
    d.older[3] = static_cast<float>(k.older_slot * count + i);
    d.newer[3] = static_cast<float>(k.newer_slot * count + i);
    d.mix[0] = static_cast<float>(between * between * (3 - 2 * between));
    d.mix[1] = k.older.moon ? 1.0f : 0.0f;
    d.mix[2] = k.newer.moon ? 1.0f : 0.0f;
    d.mix[3] = view.eye[1] > l.top_m ? -1.0f : 1.0f;
    std::ranges::copy(block_of(now, i, c.size).carry, d.carry);
    const double margin = kInsideMargin;
    const bool in = view.eye[1] > l.base_m - margin && view.eye[1] < l.top_m + margin;
    if (in && inside < 0) inside = i;
    near[static_cast<size_t>(i)] = {
        in ? 0.0 : std::min(std::abs(l.base_m - view.eye[1]), std::abs(l.top_m - view.eye[1])), i};
  }
  std::ranges::sort(near);
  for (size_t i = 0; i < static_cast<size_t>(count); ++i)
    b.order[i] = static_cast<float>(near[i].second);
  b.info[3] = count > 0 ? static_cast<float>(near[0].first) : 0.0f;
  if (inside >= 0) {
    b.info[2] = static_cast<float>(inside);
    b.inside = block_of(now, inside, c.size);
  }
  c.device->queue.WriteBuffer(c.draw_block, 0, &b, sizeof b);
  if (!c.draw_group) {
    c.lit_group =
        make_group(*c.device, "clouds.lit", c.lit_layout,
                   {c.draw_block, c.depth, c.shapes_view, c.columns_view, c.domes_view, c.lit_view},
                   0b011111u);
    c.draw_group = make_group(
        *c.device, "clouds.draw", c.draw_layout,
        {c.draw_block, c.depth, c.shapes_view, c.columns_view, c.domes_view, c.lit_view});
  }
  c.inside = inside;
  if (inside >= 0) {
    rec.idle(encoder, "clouds.lit");
  } else {
    draw_over(rec, encoder, "clouds.lit", c.lit_view, wgpu::LoadOp::Clear,
              pipelines.render(c.p_lit), frame, c.lit_group);
  }
}

void encode_clouds_before_sky(CloudPass& c, Sky& sky, const gpu::PipelineSet& pipelines,
                              FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                              const wgpu::BindGroup& frame, const FrameView& view,
                              const FrameUniforms& block) {
  const int count = layers_of(view);
  if (count <= 0) return;
  encode_lit(c, pipelines, rec, encoder, frame, view, block, count);
  c.before = true;
  if (c.inside < 0) set_sky_behind(*c.device, sky, c.lit_view);
}

void encode_clouds(CloudPass& c, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                   wgpu::CommandEncoder& encoder, const FrameTargets& targets,
                   const wgpu::BindGroup& frame, const FrameView& view,
                   const FrameUniforms& block) {
  const int count = layers_of(view);
  if (count <= 0) {
    rec.idle(encoder, "clouds.march");
    rec.idle(encoder, "clouds.lit");
    rec.idle(encoder, "clouds");
    c.keys = {};
    c.before = false;
    return;
  }
  if (!c.before) encode_lit(c, pipelines, rec, encoder, frame, view, block, count);
  c.before = false;
  draw_over(rec, encoder, "clouds", targets.hdr_view, wgpu::LoadOp::Load,
            pipelines.render(c.inside >= 0 ? c.p_inside : c.p_draw), frame, c.draw_group);
}

void encode_clouds_ahead(CloudPass& c, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                         wgpu::CommandEncoder& encoder, const wgpu::BindGroup& frame,
                         const FrameView& view, const FrameUniforms& block) {
  const int count = layers_of(view);
  CloudKeys& k = c.keys;
  if (count <= 0) {
    k = {};
    return;
  }
  make_domes(c, dome_size(c.height, view.clouds.steps), static_cast<uint32_t>(count));
  const CloudKey now = key_of(view, block);
  k.last_s = now.time_s;
  k.owed = 0;
  if (k.making.set && spent(k.making, now, kKeyRenew)) k.making = {};
  if (!k.making.set && c.shapes_made && !spent(k.newer, now, kKeyRenew)) return;
  wgpu::ComputePassEncoder pass = rec.compute(encoder, "clouds.ahead");
  if (!c.shapes_made) {
    bake_shapes(c, pipelines, pass);  // a frame's work of its own
  } else {
    pass.SetBindGroup(0, frame);
    if (!k.making.set) begin_key(c, pipelines, pass, now);
    const uint32_t rows = c.size / 8;
    march_key(c, pipelines, pass, (rows + kAheadFrames - 1) / kAheadFrames);
    if (k.made >= rows) end_key(c, now.time_s, true);  // nobody sees the last one: no fade
  }
  ++rec.current().dispatches;
  pass.End();
}

void encode_clouds_seen(CloudPass& c, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                        wgpu::CommandEncoder& encoder, const wgpu::BindGroup& frame,
                        const FrameView& view, const wgpu::Buffer& sky_light) {
  // A painted sky (render/sky_paint.hpp) keeps the square itself.
  if (view.style.paint.on > 0) {
    rec.idle(encoder, "clouds.seen");
    return;
  }
  const bool some = view.clouds.count > 0 && c.lit_group;
  const float side[4] = {some ? static_cast<float>(kCloudSeenSide) : 0.0f, 0, 0, 0};
  c.device->queue.WriteBuffer(sky_light, kSkyLightBytes, side, sizeof side);
  if (!some) {
    rec.idle(encoder, "clouds.seen");
    return;
  }
  if (!c.seen) {
    c.seen = make_texture(*c.device, "clouds.seen", kCloudSeenSide, kCloudSeenSide, 1, kHdrFormat,
                          wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::CopySrc);
    c.seen_view = c.seen.CreateView();
  }
  draw_over(rec, encoder, "clouds.seen", c.seen_view, wgpu::LoadOp::Clear,
            pipelines.render(c.p_seen), frame, c.lit_group);
  wgpu::TexelCopyTextureInfo from{};
  from.texture = c.seen;
  wgpu::TexelCopyBufferInfo to{};
  to.buffer = sky_light;
  to.layout.offset = kCloudSeenAt;
  to.layout.bytesPerRow = kCloudSeenSide * 8;
  to.layout.rowsPerImage = kCloudSeenSide;
  const wgpu::Extent3D extent{kCloudSeenSide, kCloudSeenSide, 1};
  encoder.CopyTextureToBuffer(&from, &to, &extent);
}

}  // namespace ge::render
